"""Compare LPF modulation time constants at fixed gain across the entire file."""
import sys
from pathlib import Path
import numpy as np
from scipy.io import wavfile
from dsp21_compare import raw, db, edges, save

root, current, out = map(Path, sys.argv[1:])
clips, rows = [], []
for key in ['omom_267','factory_252','factory_154','factory_465','factory_93','omom_84']:
    file = key+'_1.raw'
    base = raw(current/file)
    center = max(edges(base),key=lambda e:e[1])[0]
    for us in [0,50,100,250]:
        x = raw(root/str(us)/file)
        if not us or key in ('factory_465','factory_93','omom_84'):
            assert base.tobytes()==x.tobytes()
        local = x[center-49:center+50]
        marks = edges(x)
        rows.append([key,us,len(marks),round(max([m[1] for m in marks],default=0),5),
                     round(float(abs(np.diff(local,n=2,axis=0)).max()),6),
                     db(np.mean(x.astype(float)**2)),db(float(abs(x).max())**2)])
        if key in ('omom_267','factory_252','factory_154') and us in (0,100):
            y=x.astype(float)
            y[-480:]*=np.linspace(1,0,480)[:,None]
            clips.extend([y,np.zeros((24000,2))])
save('slew','id us events max_event local_curvature rms peak',rows)
y=np.concatenate(clips[:-1])
wavfile.write(root/'Prophec-Y-DSP21-LPF-AB.wav',48000,np.rint(28000*y/abs(y).max()).astype('<i2'))
