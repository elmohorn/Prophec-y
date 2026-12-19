"""DSP-01. Offline P6 engine regression bench, optionally with the private RA000 clip."""
import argparse
import csv
import hashlib
import json
import re
import subprocess
import tempfile
from pathlib import Path
import numpy as np
from scipy.io import wavfile
from compare_online_suite import compare, decode, rms, spectrum, SR

METRICS = ('rms_db','peak_db','centroid_hz','upper_db','side_mid','mono_db')
PROFILES = {'default': [], 'alpha': ['--sonic-alpha'], 'mixer': ['--sonic-mixer'],
            'both': ['--sonic-alpha', '--sonic-mixer']}
PROGRAMS = [0, 16, 67, 78, 82, 88, 133, 232, 300, 458]
PHRASES = {'short': [(i*.4, n, .8, .15) for i,n in enumerate([48,55,60,72])],
           'chord': [(0,n,.8,1.5) for n in [48,55,63]]}
PROBES = {'mono_pan':['--pan-scale','0'], 'dry':['--fx-off'], 'poly':['--unison-off']}
REF_PROBES = {'pan65':['--pan-scale','.65'], 'cut3':['--lpf-offset','-3'],
              'pan65_cut3':['--pan-scale','.65','--lpf-offset','-3']}

def write_csv(path, rows):
    with path.open('w', newline='') as f:
        writer=csv.DictWriter(f,fieldnames=list(rows[0]),lineterminator='\n')
        writer.writeheader()
        writer.writerows(rows)

def balance(x):
    return 20*np.log10(max(rms(x[:,1]),1e-12)/max(rms(x[:,0]),1e-12))

def sha(data):
    return hashlib.sha256(data).hexdigest()

def metrics(x):
    if not np.isfinite(x).all() or rms(x)<1e-9:
        raise ValueError('silent or non-finite render')
    f,p=spectrum(x,8192)
    p=p.mean(axis=1)
    use=(f>=40)&(f<=12000)
    power=p[use].sum()
    mid,side=x.mean(axis=1),(x[:,0]-x[:,1])/2
    return dict(rms_db=20*np.log10(rms(x)),peak_db=20*np.log10(abs(x).max()),
                centroid_hz=(p[use]*f[use]).sum()/power,
                upper_db=10*np.log10(max(p[(f>=2000)&use].sum()/power,1e-16)),
                mono_db=20*np.log10(max(rms(mid),1e-12)/rms(x)),side_mid=rms(side)/max(rms(mid),1e-12))

def run(args,work):
    root=Path('calibration')
    bank=Path('plugin/assets/presets/sequential_factory.syx').read_bytes()
    if len(bank)!=500*1178: raise ValueError('factory bank size')
    out=args.output
    out.mkdir(parents=True,exist_ok=True)
    renderer=args.renderer.resolve()
    meta=dict(renderer=sha(renderer.read_bytes()),bank=sha(bank),profiles=PROFILES,
              programs=PROGRAMS,phrases=PHRASES,rate=SR,oversampling=2,probes=PROBES)
    syx,events,wav=[work/f for f in ('program.syx','events.csv','render.wav')]
    def render(flags,pre=0,tail=.5):
        cmd=[renderer,syx,events,wav,'--oversampling','2','--pre-roll-seconds',str(pre),
             '--tail-seconds',str(tail),*flags]
        log=subprocess.check_output(cmd,text=True)
        cpu=float(re.search(r'cpu_ms_per_second=([0-9.e+-]+)',log)[1])
        rate,x=wavfile.read(wav)
        if rate!=SR or x.ndim!=2 or x.shape[1]!=2: raise ValueError('format')
        return x.astype(float),cpu

    def program(n):
        data=bank[n*1178:(n+1)*1178]
        if data[4]*100+data[5]!=n: raise ValueError('program address')
        syx.write_bytes(data)
        p=data[6:-1]
        return bytes(v|(((p[i]>>j)&1)<<7) for i in range(0,len(p),8)
                     for j,v in enumerate(p[i+1:i+8]))

    if args.reference:
        program(0)
        clip=Path('reference_private/online/000_reference.wav')
        events.write_bytes((root/'recovered_events/RA000_events.csv').read_bytes())
        hashes=dict(reference=sha(clip.read_bytes()),sysex=sha(syx.read_bytes()),events=sha(events.read_bytes()))
        expected=json.loads((root/'son01/contours/provenance.json').read_text())['assets']['RA000']
        if hashes!=expected: raise ValueError('unverified RA000 assets')
        meta.update(reference=hashes,reference_probes=REF_PROBES)
        ref=decode(clip)
        rows=[]
        windows=[]
        for pre in [0,.5,1.5,3]:
            for profile,flags in {**PROFILES,**REF_PROBES}.items():
                y,_=render(flags,pre,2)
                if len(y)<len(ref): raise ValueError('short render')
                rows.append(dict(profile=profile,pre=pre,**compare(ref,y[:len(ref)],'performance',None)))
                lag=round(SR*rows[-1]['alignment_lag_s'])
                for note,start,end in [(60,.35,1.65),(63,2.25,2.95),(65,3.45,4.35)]:
                    lo,hi=round(start*SR),round(end*SR)
                    windows.append(dict(profile=profile,pre=pre,note=note,start=start,end=end,
                                        reference_rl_db=balance(ref[lo:hi]),
                                        render_rl_db=balance(y[lo+lag:hi+lag])))
        write_csv(out/'ra000.csv',rows)
        write_csv(out/'balance.csv',windows)
    elif (out/'ra000.csv').exists():
        raise ValueError('use fresh output directory to avoid stale references')

    rows=[]
    checks=[]
    for i,n in enumerate(PROGRAMS):
        raw=program(n)
        for j,(phrase,notes) in enumerate(PHRASES.items()):
            with events.open('w') as f:
                csv.writer(f).writerows(notes)
            names=list(PROFILES)
            shift=(i*2+j)%4
            results={}
            for name in names[shift:]+names[:shift]:
                y,cpu=render(PROFILES[name])
                results[name]=dict(**metrics(y),cpu_ms_per_s=cpu,pcm_sha256=sha(y.astype('<f4').tobytes()))
            if phrase=='chord':
                for name,flags in PROBES.items():
                    y,cpu=render(flags)
                    results[name]=dict(**metrics(y),cpu_ms_per_s=cpu,pcm_sha256=sha(y.astype('<f4').tobytes()))
                    if (name=='dry' and not raw[46]) or (name=='poly' and not raw[84]) or (name=='mono_pan' and not raw[28]):
                        if results[name]['pcm_sha256']!=results['default']['pcm_sha256']:
                            raise ValueError(f'null control failed {n} {name}')
            if n==88 and phrase=='chord':
                for pre in [.5,1.5,3]:
                    for name,flags in {**PROFILES,**PROBES}.items():
                        y,_=render(flags,pre)
                        checks.append(dict(program=n,profile=name,pre=pre,**metrics(y)))
            for name,r in results.items():
                rows.append(dict(program=n,name=raw[107:127].decode().strip(),phrase=phrase,
                                 profile=name,pan=raw[28],fx=raw[46],unison=raw[84],**r,
                                 **{'delta_'+k:r[k]-results['default'][k] for k in METRICS}))
    if args.baseline:
        with args.baseline.open() as f:
            previous={(r['program'],r['phrase'],r['profile']):r for r in csv.DictReader(f)}
        delta=[]
        for r in rows:
            key=(str(r['program']),r['phrase'],r['profile'])
            old=previous.pop(key)
            delta.append(dict(program=r['program'],phrase=r['phrase'],profile=r['profile'],
                              cpu_delta_ms_per_s=r['cpu_ms_per_s']-float(old['cpu_ms_per_s']),
                              pcm_changed=r['pcm_sha256']!=old['pcm_sha256'],
                              **{k:r[k]-float(old[k]) for k in METRICS}))
        if previous: raise ValueError('unmatched baseline')
        write_csv(out/'changes.csv',delta)
    write_csv(out/'bank.csv',rows)
    write_csv(out/'phase88.csv',checks)
    (out/'run.json').write_text(json.dumps(meta,indent=2)+'\n')
    for name in PROFILES:
        subset=[r for r in rows if r['profile']==name]
        print(name, {k:round(float(np.median([r[k] for r in subset])),5)
                     for k in ['delta_rms_db','delta_centroid_hz','delta_side_mid','cpu_ms_per_s']})

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('renderer',type=Path)
    parser.add_argument('output',type=Path)
    parser.add_argument('--baseline',type=Path,help='Previous bank.csv from the same protocol')
    parser.add_argument('--reference',action='store_true')
    with tempfile.TemporaryDirectory() as tmp:
        run(parser.parse_args(),Path(tmp))
