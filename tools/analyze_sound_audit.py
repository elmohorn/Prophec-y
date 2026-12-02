"""Analyze sound_audit.cpp renders. Residual is NOT an alias-only metric."""
import csv, sys
from pathlib import Path
import numpy as np
from scipy.signal import resample_poly
root=Path(sys.argv[1]); dest=Path(sys.argv[2]);dest.mkdir(parents=True,exist_ok=True)
def db(x):return float(20*np.log10(max(float(x),1e-15)))
rows=[]
for r in csv.DictReader((root/'runs.csv').open()):
 x=np.fromfile(root/r['file'],dtype='<f4').reshape(-1,2).astype(float);sr=int(r['sr']);f=float(r['freq'])
 assert len(x)==2*sr
 y=x[sr:]; power=np.mean(y*y);z=np.fft.rfft(y[:,0]*np.hanning(len(y)));p=abs(z)**2;hz=np.fft.rfftfreq(len(y),1/sr)
 harmonic=np.zeros(len(p),bool)
 for h in range(1,int(sr/2/f)+1):harmonic|=abs(hz-h*f)<=3
 band=(hz>=40)&(hz<=min(20000,sr/2-1))
 residual=db(np.sqrt(p[band&~harmonic].sum()/max(p[band].sum(),1e-30)))
 up=resample_poly(x,4,1,axis=0)
 r.update(finite=bool(np.isfinite(x).all()),rms_dbfs=db(np.sqrt(power)),peak_dbfs=db(abs(x).max()),true_peak_est_dbfs=db(abs(up).max()),dc=float(y.mean()),residual_db=residual,
          mono_loss_db=db(np.sqrt(np.mean(y.mean(axis=1)**2)/max(power,1e-30))),centroid_hz=float((p*hz).sum()/max(p.sum(),1e-30)),first_edit_difference=float(abs(x[sr]).max()) if r['group'] in ['automation','engine_edit'] else '',max_step=db(abs(np.diff(x,axis=0)).max()))
 rows.append(r)
with (dest/'sound_metrics.csv').open('w') as out:
 w=csv.DictWriter(out,fieldnames=list(rows[0]));w.writeheader();w.writerows(rows)
print('renders',len(rows),'nonfinite',sum(not r['finite'] for r in rows))
for r in rows:
 if int(r['sr'])==48000 and ((r['group']=='character' and r['mode'] in ['default','hot']) or (r['group']=='distortion' and r['os']=='2') or r['group']=='automation' or (r['group']=='engine' and r['mode']=='93')):
  print(r['group'],r['type'],r['mode'],r['freq'],r['os'],'RMS',round(r['rms_dbfs'],2),'residual',round(r['residual_db'],2),'TP',round(r['true_peak_est_dbfs'],2),'mono',round(r['mono_loss_db'],2),'edit',r['first_edit_difference'])
