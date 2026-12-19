"""Verify every stereo sample and report both wheel positions for single stacks."""
import csv
from pathlib import Path
import sys
import numpy as np
from scipy.signal import resample_poly

before, after, inventory = map(Path,sys.argv[1:])
with inventory.open() as f:
    stacks = {r['id']:float(r['spread']) for r in csv.DictReader(f)}
ref = {}
for bank in ('factory','omom'):
    with Path(f'calibration/dsp08/{bank}.csv').open() as f:
        for r in csv.DictReader(f):
            ref[f"{bank}_{r['program']}_{r['wheel']}"] = r
assert len(ref)==1540

def metrics(x):
    l,r = np.mean(x*x,axis=0)
    power = (l+r)*.5
    fold = np.mean(x.mean(axis=1)**2)
    up = resample_poly(np.pad(x,((0,32),(0,0)),mode='edge'),4,1,axis=0,window=('kaiser',8.6))
    return np.round([10*np.log10(l/r),10*np.log10(power),10*np.log10(fold/power),
                     20*np.log10(np.max(np.abs(up[:len(x)*4])))],3)

out = csv.writer(sys.stdout,lineterminator='\n')
out.writerow('id name wheel spread changed lr_before lr_after rms_before rms_after mono_before mono_after tp_before tp_after'.split())
identical=0
for key, row in ref.items():
    program,wheel = key.rsplit('_',1)
    a,b = [(root/(key+'.raw')).read_bytes() for root in (before,after)]
    assert len(a)==len(b)==144000*8
    assert np.isfinite(np.frombuffer(b,'<f4')).all()
    same = a==b
    identical += same
    if stacks.get(program,0)==0:
        assert same, key
    if program in stacks:
        old,new = [metrics(np.frombuffer(data,'<f4').reshape(-1,2).astype(float)) for data in (a,b)]
        assert abs(old[0]-float(row['lr_db']))<.002, key
        out.writerow([program,row['name'],wheel,stacks[program],int(not same),*np.column_stack((old,new)).ravel()])
print(f'{identical}/{len(ref)} identical',file=sys.stderr)
