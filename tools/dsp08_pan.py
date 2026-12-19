"""Pair original and centered three-second gestures. No changes to stored patches."""
from pathlib import Path
import sys
import numpy as np
import csv

root = Path(sys.argv[1])
rows = {}
for bank in ('factory','omom'):
    for row in csv.DictReader(open('calibration/dsp08/'+bank+'.csv')):
        rows[bank+'_'+row['program']+'_'+row['wheel']] = row
out = csv.writer(sys.stdout,lineterminator='\n')
out.writerow('id spread unison_stack volume amp_amount attack_s lp hp lr_db centered_lr_db mono_db centered_mono_db'.split())
for path in sorted(root.glob('*.txt')):
    for fields in csv.reader(path.open()):
        key=fields[0]
        r=rows[key]
        x=np.fromfile(root/(key+'.raw'),'<f4').reshape(-1,2).astype(float)
        assert len(x)==144000 and np.isfinite(x).all()
        l,right=np.mean(x*x,axis=0)
        assert min(l,right)>0
        lr=10*np.log10(l/right)
        fold=10*np.log10(np.mean(x.mean(axis=1)**2)/np.mean(x*x))
        out.writerow(fields+[r['lr_db'],round(lr,3),r['mono_delta_db'],round(fold,3)])
