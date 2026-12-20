"""Compare both DSP-08 gestures and the repeated-note probe using identical C++ flags."""
import csv
from collections import Counter
from pathlib import Path
import sys
import numpy as np
from scipy.signal import resample_poly

root=Path(sys.argv[1])
dest=Path('calibration/dsp11')
dest.mkdir(exist_ok=True)
def logs(folder):
    result={}
    for path in (root/folder).glob('*.csv'):
        for key,*data in csv.reader(path.open(),escapechar=chr(92)):
            assert key not in result
            result[key]=data
    return result

def metrics(raw):
    x=np.frombuffer(raw,'<f4').reshape(144000,2).astype(float)
    assert np.isfinite(x).all()
    l,r=np.mean(x*x,axis=0)
    mono=np.mean(x.mean(axis=1)**2)
    power=(l+r)*.5
    up=resample_poly(np.pad(x,((0,32),(0,0)),mode='edge'),4,1,axis=0,window=('kaiser',8.6))
    peak=max(abs(x).max(),abs(up[:4*len(x)]).max())
    def db(v): return 10*np.log10(max(v,1.e-18))
    return np.round([db(l)-db(r),db(power),db(mono)-db(power),db(peak**2)],3)

counts=Counter()
def audit(raw,test,version):
    a=np.frombuffer(raw,'<f4').reshape(144000,2)
    l,r=np.mean(a.astype(float)**2,axis=0)
    counts[test,version,'imbalance']+=int(max(l,r)>10**.6*min(l,r))
    mono=np.mean(((a[:,0]+a[:,1])*.5)**2,dtype=float)
    counts[test,version,'mono_loss']+=int(mono<10**(-.6)*(l+r)/2)
    counts[test,version,'clip']+=int(np.max(np.abs(a))>=1)
    counts[test,version,'silent']+=int(l+r==0)

info=logs('ref-repeat')
candidate=logs('new11-repeat')
old,new=logs('before11'),logs('after11')
assert len(old)==len(new)==1540 and len(info)==len(candidate)==770
assert all(int(d[3])==0 for d in [*old.values(),*new.values()])
out=csv.writer(sys.stdout,lineterminator='\n')
out.writerow('id name unison spread glide wheel0 wheel1 repeat'.split())
with (dest/'changes.csv').open('w') as f:
    details=csv.writer(f,lineterminator='\n')
    details.writerow('id name test lr_a lr_b rms_a rms_b fold_a fold_b tp_a tp_b'.split())
    for key,(unison,spread,glide,active) in sorted(info.items()):
        assert candidate[key][:3]==info[key][:3]
        eligible=unison=='0' and glide=='0' and float(spread)>0
        name=old[key+'_0'][0]
        flags=[]
        for test,folder_a,folder_b in [('0','before11','after11'),('1','before11','after11'),
                                       ('repeat','ref-repeat','new11-repeat')]:
            path=key+('' if test=='repeat' else '_'+test)+'.raw'
            a,b=[(root/folder/path).read_bytes() for folder in [folder_a,folder_b]]
            assert len(a)==len(b)==1152000
            assert np.isfinite(np.frombuffer(b,'<f4')).all()
            audit(a,test,"before")
            audit(b,test,"after")
            flags.append(int(a!=b))
            if a==b: continue
            assert eligible,key
            assert a[:12000*8]==b[:12000*8]
            details.writerow([key,name,test,*np.column_stack([metrics(a),metrics(b)]).ravel()])
        out.writerow([key,name,unison,spread,glide,*flags])

with (dest/'totals.csv').open('w') as f:
    w=csv.writer(f,lineterminator='\n')
    w.writerow('test version imbalance mono_loss clip silent'.split())
    for test in ('0','1','repeat'):
        for version in ('before','after'):
            w.writerow([test,version,*[counts[test,version,k] for k in ('imbalance','mono_loss','clip','silent')]])
