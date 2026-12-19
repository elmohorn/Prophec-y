"""Use the DSP-06 unity renders to audit the actual protected output stage."""
import csv
from pathlib import Path
import subprocess
import sys
import numpy as np
from scipy.signal import resample_poly

root = Path(sys.argv[1])
binary = sys.argv[2]
levels = [-29,-18,-12,-6,0]

def peaks(x):
    up = resample_poly(x.astype(float),4,1,axis=0,window=('kaiser',8.6))
    return 20*np.log10(np.max(np.abs(up),axis=(0,2)))

out = csv.writer(sys.stdout, lineterminator='\n')
out.writerow(['case','master_db','before_dbtp','after_dbtp','rms_change_db','changed_frames'])
with open('calibration/dsp06/poly.csv') as data:
    for case in csv.DictReader(data):
        path = root / (case['case']+'_0.raw')
        x = np.fromfile(path,'<f4').reshape(-1,2)
        rendered = subprocess.check_output([binary,path])
        y = np.frombuffer(rendered,'<f4').reshape(len(x),5,2)
        tp = peaks(y)
        for i,db in enumerate(levels):
            before = float(case['estimated_dbtp'])+db
            ref = x*np.float32(10**(np.float32(db)/np.float32(20)))
            actual = y[:,i,:]
            changed = np.count_nonzero(np.any(actual!=ref,axis=1))
            if np.max(np.abs(ref)) < .841395:
                assert not changed, (path,db,changed)
            assert tp[i]<0
            delta = 10*np.log10(np.sum(actual.astype(float)**2)/np.sum(ref.astype(float)**2))
            out.writerow([case['case'],db,round(before,3),round(tp[i],3),round(delta,4),changed])
