"""RA024 sensitivity analysis. Temporary SysEx copies only, no DSP changes."""
import argparse
import csv
import hashlib
import json
import subprocess
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import numpy as np
from scipy.signal import welch
from compare_online_suite import SR, compare, decode

# Byte offsets in the unpacked program, see src/ProgramLayout.cpp.
CASES = {
    'default': {}, 'no_osc1': {7:0}, 'no_osc2': {8:0}, 'no_sub': {9:0},
    'no_noise': {10:0}, 'no_slop': {18:0}, 'no_unison': {84:0},
    'no_pan': {28:0}, 'no_res': {20:0}, 'no_hp_tracking': {25:0},
    'dry_filter_env': {29:127}, 'sustain_max': {39:127},
    'osc1_filtered': {8:0,9:0,10:0}, 'osc2_filtered': {7:0,9:0,10:0},
    'velocity_75': {}, 'gate_85': {}, 'octave_down': {}, 'depth12': {},
    'no_poly_mod': {}, 'bypass_filters': {}, 'osc1_direct': {}, 'osc2_direct': {},
    'drive_test': {58:50}, 'lp_plus_36': {19:45}, 'lp_plus_60': {19:69},
}
OPTIONS = {'depth12':['--filter-env-octaves','12'], 'no_poly_mod':['--poly-mod-bypass'],
           'bypass_filters':['--filter-bypass'], 'osc1_direct':['--osc1-only'],
           'osc2_direct':['--osc2-only']}
CONTROLS = {
    'earlier': {}, 'octave_up': {}, 'earlier_lp36': {19:45},
    'earlier_sustain_max': {39:127}, 'earlier_lp60': {19:69},
    'earlier_neighbor23': {}, 'earlier_neighbor25': {}, 'earlier_brass0': {},
    'earlier_lp48': {19:57}, 'earlier_lp42': {19:51},
}
# Exploratory local search, not an independent validation set.
NEIGHBORS = {f'{style}_{n:03}':{} for n in range(20,29) for style in ('edge','held')}
PRE = (0, .5, 1.5, 3)
WINDOWS = ((.04,.43,63),(.7,2.4,65),(2.9,4.3,67))

def patch(original, changes):
    out = bytearray(original)
    for offset, value in changes.items():
        block, bit = divmod(offset,7)
        pos = 6 + block*8
        out[pos] = (out[pos] & ~(1<<bit)) | ((value>>7)<<bit)
        out[pos+bit+1] = value & 127
    return out

def windows(x):
    for a,b,note in WINDOWS:
        part = x[round(a*SR):round(b*SR)]
        f,p = welch(part,SR,nperseg=14400,nfft=48000,axis=0)
        p = p.mean(axis=1)
        def power(lo,hi):
            return p[(f>=lo)&(f<hi)].sum()
        def db(ratio):
            return 10*np.log10(max(ratio,1e-16))
        base = 440*2**((note-69)/12)
        def band(center):
            return power(center-9,center+9)
        yield dict(start=a,end=b,midi=note,peak_hz=int(f[np.argmax(p)]),
                   upper_db=db(power(2000,8000)/power(40,12000)),
                   fundamental_sub_db=db(band(base)/max(band(base/2),1e-22)))

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('renderer',type=Path)
    ap.add_argument('work',type=Path)
    ap.add_argument('results',type=Path)
    ap.add_argument('--controls',action='store_true')
    ap.add_argument('--neighbors',action='store_true')
    args=ap.parse_args()
    cases=CONTROLS if args.controls else CASES
    prefix='controls' if args.controls else 'bass'
    args.work.mkdir(parents=True,exist_ok=True)
    args.results.mkdir(parents=True,exist_ok=True)
    if args.neighbors:
        cases,prefix=NEIGHBORS,'neighbors'
    source=Path('reference_private/online')
    syx=source/'024.syx'
    wav=source/'024_reference.wav'
    midi=Path('calibration/recovered_events/RA024_events.csv')
    hashes=json.loads(Path('calibration/recovered_asset_hashes_v019.json').read_text())
    for path in (syx,wav,midi):
        if hashlib.sha256(path.read_bytes()).hexdigest()!=hashes[path.name.removeprefix('RA')]:
            raise ValueError(path)

    ref=decode(wav)
    bank=Path('plugin/assets/presets/sequential_factory.syx').read_bytes()
    if hashlib.sha256(bank).hexdigest()!='b46ee1b907b77fdfa17a358e9541722b5a1e021b0a5512d53b0fe9d50c620f19':
        raise ValueError('Unexpected bank')
    for name,changes in cases.items():
        program={'earlier_neighbor23':23,'earlier_neighbor25':25,'earlier_brass0':0}.get(name,24)
        if args.neighbors: program=int(name[-3:])
        original=bank[1178*program:1178*(program+1)]
        (args.work/(name+'.syx')).write_bytes(patch(original,changes))
        events=midi.read_text().splitlines()
        with (args.work/(name+'.csv')).open('w') as output:
            print(events[0],file=output)
            if name.startswith('earlier'):
                events[1:]=['0,63,1,0.4','0.4,65,1,2.08','2.48,67,1,2.04']
            if args.neighbors:
                events[1:]=(['0,60,1,0.4','0,63,1,0.4','0.4,65,1,2.08','2.48,67,1,1.62','4.1,63,1,0.45']
                            if name.startswith('edge') else
                            ['0,60,1,0.65','0,63,1,0.95','0.4,65,1,2.5','2.48,67,1,2.07','4.1,63,1,0.45'])
            for time,note,vel,duration in csv.reader(events[1:]):
                if name=='gate_85': duration=float(duration)*.85
                if name=='velocity_75': vel=.75
                if name=='octave_up': note=int(note)+12
                if name=='octave_down': note=int(note)-12
                print(time,note,vel,duration,sep=',',file=output)

    def run(job):
        name,pre=job
        out=args.work/f'{name}_{pre}.wav'
        cmd=[args.renderer.resolve(),args.work/(name+'.syx'),args.work/(name+'.csv'),out,
             '--oversampling','2','--pre-roll-seconds',str(pre),'--tail-seconds','2',
             '--preserve-output-controls',*OPTIONS.get(name,[])]
        subprocess.run(cmd,check=True,stdout=subprocess.DEVNULL)
        x=decode(out)[:len(ref)]
        m=compare(ref,x)
        record=dict(case=name,pre=pre,**{k:m[k] for k in (
            'alignment_lag_s','mr_log_spectral_mae_db','log_band_shape_rmse_db',
            'envelope_mae','candidate_centroid_hz','candidate_side_mid_ratio')})
        return record,[dict(case=name,pre=pre,**w) for w in windows(x)]

    def write(name,rows):
        with (args.results/name).open('w') as f:
            writer=csv.DictWriter(f,fieldnames=list(rows[0]),lineterminator='\n')
            writer.writeheader()
            writer.writerows(rows)
    with ThreadPoolExecutor(4) as pool:
        results=list(pool.map(run,[(k,v) for k in cases for v in PRE]))
    write(prefix+'.csv',[r for r,_ in results])
    write(prefix+'_windows.csv',[dict(case='reference',pre='',**w) for w in windows(ref)]+
          [w for _,rows in results for w in rows])

if __name__=='__main__':
    main()
