"""Validate the base against DSP-11, then summarize one-at-a-time changes."""
import csv
from pathlib import Path
import sys
import wave
import numpy as np

root=Path(sys.argv[1])
dest=Path('calibration/dsp12')
dest.mkdir(exist_ok=True)

def read(path):
    with path.open() as f:
        return list(csv.DictReader(f))

def write(path,header,rows):
    with path.open('w') as f:
        out=csv.writer(f,lineterminator='\n')
        out.writerow(header.split())
        out.writerows(rows)

ref={}
names={}
targets={'factory_0','omom_14','omom_31'}
for bank in ['factory','omom']:
    for r in read(Path('calibration/dsp08')/(bank+'.csv')):
        key=bank+'_'+r['program']
        ref[key,r['wheel']]=float(r['rms_db'])
        names[key]=r['name']
        if float(r['rms_db']) < -60:
            targets.add(key)
for r in read(Path('calibration/dsp11/changes.csv')):
    if r['test']!='repeat':
        ref[r['id'],r['test']]=float(r['rms_b'])
mapping=read(root/'parameters.csv')
assert len(mapping)==len(names)==770 and len(targets)==18
selected=[r for r in mapping if r['id'] in targets]
assert len(selected)==18
write(dest/'parameters.csv',' '.join(selected[0]),[r.values() for r in selected])

rows=[]
summary=[]
tests='stock no_hp no_lp no_filters no_filter_env no_lfo no_poly open_vca full_volume held hp_curve'.split()
for key in sorted(targets):
    with (root/(key+'.csv')).open() as f:
        data=list(csv.reader(f))
    assert len(data)==22
    for wheel in '01':
        cases={}
        for row in data:
            if row[1]!=wheel:
                continue
            assert row[0]==key and len(row)==14
            assert np.isfinite(np.asarray(row[3:],float)).all()
            cases[row[2]]=float(row[12])
            rows.append(row)
        assert list(cases)==tests
        base=cases['stock']
        assert abs(base-ref[key,wheel])<.002,(key,wheel,base,ref[key,wheel])
        summary.append([key,names[key],wheel,base,*[round(cases[t]-base,3) for t in tests[1:]]])
write(dest/'stages.csv','id wheel test mixer_db hp_db lp_db vca_db gain_db hp_hz lp_hz crossed_pct before_fx_db rms_db peak_db',rows)
write(dest/'comparison.csv','id name wheel rms_db '+' '.join('delta_'+t for t in tests[1:]),summary)

# Separate normalization for audition only. Preserve the stereo ratio of each clip.
parts=[]
for key in ['factory_482','omom_214','omom_31']:
    for test in ['0_stock','1_stock' if key=='omom_31' else '0_hp_curve']:
        x=np.fromfile(root/f'{key}_{test}.raw','<f4').reshape(144000,2).astype(float)
        x[-960:]*=np.linspace(1,0,960)[:,None]
        parts.extend([x/np.sqrt(np.mean(x*x)),np.zeros((24000,2))])
audio=np.concatenate(parts[:-1])
audio*=.8/np.max(np.abs(audio))
assert np.isfinite(audio).all()
with wave.open(sys.argv[2],'wb') as f:
    f.setparams((2,2,48000,0,'NONE','NONE'))
    f.writeframes(np.rint(audio*32767).astype('<i2').tobytes())
