"""Run from repository root with a local sonic01_osc binary and private references."""
import csv
import hashlib
from pathlib import Path
import subprocess as sp
import sys
import numpy as np

out=Path('calibration/sonic01')
out.mkdir(exist_ok=True, parents=True)
proc=sp.Popen([sys.argv[1]],stdin=sp.PIPE,stdout=sp.PIPE)

def render(factor,hz,shape,width=.5,ratio=1,mode=0,pwm=0):
    proc.stdin.write(f'{factor} {hz} {shape} {width} {ratio} {mode} {pwm}\n'.encode())
    proc.stdin.flush()
    x=np.frombuffer(proc.stdout.read(48000*4),np.float32).astype(float)
    if len(x)!=48000 or not np.isfinite(x).all() or np.std(x)<1e-6:
        raise ValueError('invalid voice')
    return x

def db(x):
    return 20*np.log10(np.maximum(x,1e-8))

def spectrum(x,pad=1):
    return abs(np.fft.rfft(x*np.hanning(len(x)),n=len(x)*pad))

def harmonics(spec,f0):
    pad=(len(spec)-1)//24000
    peaks=[max(spec[round(f0*h*pad)-3*pad:round(f0*h*pad)+3*pad+1]) for h in range(1,9)]
    return db(np.array(peaks)/peaks[0])[1:]

with open(out/'voice.csv','w') as f:
    w=csv.writer(f,lineterminator='\n')
    w.writerow(['factor','hz','shape','width','sync_ratio','slope','pwm_depth','rms_db','dc','off_harmonic_db']+[f'h{i}_db' for i in range(2,9)])
    def measure(factor,hz,shape,width=.5,ratio=1,mode=0,pwm=0):
        x=render(factor,hz,shape,width,ratio,mode,pwm)
        a=spectrum(x)
        bins=np.arange(1,20001)
        dist=np.abs(bins-np.rint(bins/hz)*hz)
        energy=a[bins]**2
        residual=db(np.sqrt(energy[dist>2].sum()/energy.sum()))
        w.writerow([factor,hz,shape,width,ratio,mode,pwm,round(db(np.std(x)),4),round(x.mean(),8),
                    '' if pwm else round(residual,3)]+(list(harmonics(a,hz).round(3)) if hz*8<20000 else ['']*7))
    for factor in [1,2,4,8]:
        for hz in [157,2093,4187]:
            for shape in [0,.5,1]:
                measure(factor,hz,shape)
            for mode in [0,1]:
                for sync_shape in [0,.5,.75]:
                    for ratio in [2.37,2.73]: measure(factor,hz,sync_shape,.5,ratio,mode)
    for i in range(1,32):
        if i!=16: measure(2,157,i/32)
    for width in [.04,.1,.25,.4,.6,.75,.9,.96]:
        measure(2,157,1,width)
    measure(2,157,1,pwm=.4)

manifest={r['file']:r for r in csv.DictReader(open('calibration/son01/elements/manifest.csv'))}
with open(out/'chords.csv','w') as f:
    w=csv.writer(f,lineterminator='\n')
    w.writerow(['recording','second','midi','f0_hz','source']+[f'h{i}_db' for i in range(2,9)])
    for form,shape in [('Saw',.5),('Pulse',1)]:
        path=Path('reference_private/elements')/f'OB6-P6-Vergleich-Waveform-{form}.mp3'
        if hashlib.sha256(path.read_bytes()).hexdigest()!=manifest[path.name]['sha256']:
            raise ValueError(path)
        audio=np.frombuffer(sp.check_output(['ffmpeg','-v','error','-i',path,'-ar','48000','-f','f32le','-']),'<f4').reshape(-1,2)[:,1]
        for t in range(len(audio)//48000):
            a=spectrum(audio[t*48000:(t+1)*48000],4)
            # Stable diminished triads only. Reject transitions and other textures.
            for root in [48,50]:
                notes=[root,root+3,root+6]
                freqs=440*2**((np.array(notes)-69)/12)
                band=a[440:881]
                peaks=np.where((band[1:-1]>band[:-2])&(band[1:-1]>band[2:]))[0]+441
                if len(peaks)<3: continue
                top=np.sort(peaks[np.argsort(a[peaks])[-3:]])
                if np.max(abs(freqs-top/4))>2: continue
                for note,k in zip(notes,top):
                    left,center,right=np.log(a[k-1:k+2])
                    hz=(k+.5*(left-right)/(left-2*center+right))/4
                    variants=[('right',a),('voice',spectrum(render(2,hz,shape),4))]
                    if form=='Pulse':
                        variants.append(("fit484",spectrum(render(2,hz,shape,.484),4)))
                        for raw in [127,123,132]:
                            variants.append((f'pw{raw}',spectrum(render(2,hz,shape,raw/255),4)))
                    for source,spec in variants:
                        w.writerow([form,t,note,round(hz,4),source,*harmonics(spec,hz).round(3)])
proc.stdin.close()
if proc.wait(): raise RuntimeError('voice renderer failed')

with open(out/'chords.csv') as f:
    rows=list(csv.reader(f))[1:]
for form in ['Saw','Pulse']:
    for source in ['right','voice','pw127','pw123','pw132','fit484']:
        sel=[r for r in rows if r[0]==form and r[4]==source]
        if not sel: continue
        keys=[r[:4] for r in sel]
        levels=np.array([r[5:] for r in sel],float)
        if source=='right':
            refkeys,reference=keys,levels
            continue
        if keys!=refkeys: raise ValueError('unpaired recordings')
        errors=abs(levels-reference)
        print(form,source,len(sel),'H2-H8',np.median(errors),'even',np.median(errors[:,::2]))
