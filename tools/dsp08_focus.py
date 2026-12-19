"""Select flagged presets or summarize their independent eight-second renders."""
import csv
from pathlib import Path
import sys
import numpy as np

base = Path('calibration/dsp08')
targets = {}
for bank in ('factory','omom'):
    for r in csv.DictReader((base/(bank+'.csv')).open()):
        key = bank+'_'+r['program']
        for flag,condition in [('low',float(r['rms_db'])<-60),('lr',abs(float(r['lr_db']))>6),
                               ('mono',float(r['mono_delta_db'])<-6),('start',float(r['n1'])<=-90),
                               ('wheel',key=='omom_31')]:
            if condition:
                targets.setdefault(key,set()).add(flag)
if len(sys.argv)==1:
    print(*targets,sep='\n')
    sys.exit()

def db(v):
    return round(20*np.log10(max(v,1e-9)),3)

out = csv.writer(sys.stdout,lineterminator='\n')
out.writerow('preset name flags key wheel rms_db lr_db mono_delta_db onset_ms peak_dbfs changed'.split())
root = Path(sys.argv[1])
for key,flags in targets.items():
    for note in ([1,36,48,60,72,84] if key=='omom_31' else [1]):
        path = root/('focus08/'+key if note==1 else 'mw'+str(note))
        rows = list(csv.reader(path.with_suffix('.csv').open(),escapechar=chr(92)))
        assert len(rows)==2
        for source,name,_,_,invalid,changed,_ in rows:
            assert source[:-2]==key and int(invalid)==0
            raw = (path.parent if note==1 else path)/(source+'.raw')
            x = np.fromfile(raw,'<f4').reshape(-1,2).astype(float)
            assert len(x)==8*48000 and np.isfinite(x).all()
            hits = np.flatnonzero(np.max(np.abs(x),axis=1)>1e-4)
            rms = np.sqrt(np.mean(x*x))
            l,r = np.sqrt(np.mean(x*x,axis=0))
            mono = np.sqrt(np.mean(x.mean(axis=1)**2))
            out.writerow([key,name,'+'.join(sorted(flags)),note if note!=1 else 'chord',source[-1],
                          db(rms),round(db(l)-db(r),3),round(db(mono)-db(rms),3),
                          round(hits[0]/48,2) if len(hits) else '',db(np.abs(x).max()),changed])
