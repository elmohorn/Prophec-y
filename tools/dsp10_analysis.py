"""Measure absolute mono level separately from mono/stereo ratio."""
import csv
from pathlib import Path
import sys
import numpy as np

root=Path(sys.argv[1])
dest=Path('calibration/dsp10')
dest.mkdir(exist_ok=True)
pan={r['id']:r for r in csv.DictReader(open('calibration/dsp08/pan.csv'))}
ref={}
for bank in ['factory','omom']:
    for r in csv.DictReader(open('calibration/dsp08/'+bank+'.csv')):
        ref[f"{bank}_{r['program']}_{r['wheel']}"]=r
targets={k[:-2] for k,r in pan.items() if r['unison_stack']!='1' and
         (abs(float(r['lr_db']))>6 or float(r['mono_db'])<-6)}
assert len(targets)==12

def db(power):
    return 10*np.log10(np.maximum(power,1.e-18))

def metrics(x):
    l,r=np.mean(x*x,axis=0)
    stereo=db((l+r)*.5)
    mono=db(np.mean(((x[:,0]+x[:,1])*.5)**2))
    side=db(np.mean(((x[:,0]-x[:,1])*.5)**2))
    return np.array([db(l)-db(r),stereo,mono,mono-stereo,side])

def audio(key,test):
    a=np.fromfile(root/f'{key}_{test}.raw','<f4').reshape(144000,10 if test=='dry' else 4)
    assert np.isfinite(a).all()
    return a.astype(float)

with (dest/'gestures.csv').open('w') as f, (dest/'sources.csv').open('w') as g:
    out=csv.writer(f,lineterminator='\n')
    detail=csv.writer(g,lineterminator='\n')
    out.writerow('id name wheel test lr_db rms_db mono_db fold_db side_db pre_fx_lr pre_fx_fold'.split())
    detail.writerow('id wheel stack spread top_slot top_pct independent_lr summed_lr dry_lr pre_fx_lr final_lr dry_fold pre_fx_fold final_fold mono_cross_db'.split())
    for program in sorted(targets):
        for wheel in (0,1):
            key=f'{program}_{wheel}'
            r=ref[key]
            for test in ['original','half','center','solo','chord','reverse','late','repeat']:
                a=audio(key,test)
                final=metrics(a[:,:2])
                pre=metrics(a[:,2:4])
                out.writerow([program,r['name'],wheel,test,*final.round(3),*pre[[0,3]].round(3)])
                if test!='original':
                    continue
                expected=[float(r[k]) for k in ('lr_db','rms_db','mono_delta_db')]
                np.testing.assert_allclose(final[[0,1,3]],expected,rtol=0,atol=.002)
                dry=audio(key,'dry')
                bare=metrics(dry[:,2:4])
                voices=dry[:,4:]
                spread=round(float(pan[key]['spread'])*127)/127
                angle=(1+spread*np.array([-1,.6,-.2,.2,-.6,1]))*np.pi/4
                gains=np.column_stack([np.cos(angle),np.sin(angle)])
                energy=np.mean(voices**2,axis=0)
                l,rgt=energy@(gains**2)
                mono_ind=energy@(gains.mean(axis=1)**2)
                summed=metrics(voices@gains)
                row=[100*energy.max()/energy.sum(),db(l)-db(rgt),summed[0],bare[0],pre[0],
                     final[0],bare[3],pre[3],final[3],summed[2]-db(mono_ind)]
                detail.writerow([program,wheel,pan[key]['unison_stack'],round(spread,4),
                                 energy.argmax()+1,*np.round(row,3)])

with (dest/'allocation.csv').open('w') as f:
    out=csv.writer(f,lineterminator='\n')
    out.writerow('id wheel test mode lr_db rms_db mono_db fold_db side_db pre_fx_lr'.split())
    for key in ('factory_27_0','factory_27_1','factory_323_0','factory_323_1'):
        for test in ['original','repeat','reverse','chord']:
            for prefix in ['','lru/']:
                x=audio(prefix+key,test)
                out.writerow([*key.rsplit('_',1),test,prefix.rstrip('/') or 'first',
                              *metrics(x[:,:2]).round(3),round(metrics(x[:,2:])[0],3)])
