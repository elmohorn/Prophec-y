"""Summarize the complete DSP-08 bank or the long Rotary checks."""
import csv
import sys
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import numpy as np
from scipy.signal import resample_poly

root, dest = map(Path,sys.argv[1:3])
dest.mkdir(parents=True, exist_ok=True)

def db(value):
    return round(20*np.log10(max(value,1e-9)),3)

def measure(file, rate):
    x = np.fromfile(file, '<f4').reshape(-1,2)
    if not np.isfinite(x).all():
        raise ValueError(file)
    tp = np.max(np.abs(x))
    # Include adjacent samples across chunk boundaries and extend the last frame.
    for i in range(0,len(x),rate*3):
        end = min(i+3*rate,len(x))
        start = max(0,i-32)
        a = x[start:end+32]
        if end==len(x):
            a = np.pad(a,((0,32),(0,0)),mode='edge')
        up = resample_poly(a,4,1,axis=0,window=('kaiser',8.6))
        tp = max(tp,np.max(np.abs(up[4*(i-start):4*(end-start)])))
    return x,db(tp)

def analyze(row):
    key,name,trim,unison,invalid,changed,linear = row
    bank,program,wheel = key.split('_')
    x,tp = measure(root/(key+'.raw'),48000)
    assert len(x)==144000
    x = x.astype(float)
    l,r = np.mean(x*x,axis=0)
    rms = np.sqrt((l+r)/2)
    mono = np.sqrt(np.mean((x.mean(axis=1))**2))
    segment = np.sqrt(np.mean(x.reshape(12,12000,2)**2,axis=(1,2)))
    return [bank,int(program),name,wheel,unison,trim,invalid,changed,db(float(linear)),tp,
            db(rms),round(db(np.sqrt(l))-db(np.sqrt(r)),3),round(db(mono)-db(rms),3),
            db(np.max(np.abs(x.mean(axis=0)))),*[db(v) for v in segment[:6]],
            db(np.sqrt(np.mean(segment[7:9]**2))),db(segment[-1])]

if sys.argv[3:] == ['long']:
    with (dest/'rotary.csv').open('w') as f:
        out = csv.writer(f,lineterminator='\n')
        out.writerow(['bank','program','rate','mode','sample_dbfs','estimated_dbtp','hot_frames','peak_s'])
        for bank,program,rate in [('factory',481,96000),('omom',269,48000)]:
            for mode in ['raw','trim','guard']:
                x,tp = measure(root/f'{bank}_{mode}.raw',rate)
                assert len(x)==rate*60
                peak = np.max(np.abs(x),axis=1)
                out.writerow([bank,program,rate,mode,db(peak.max()),tp,int((peak>=1).sum()),
                              round(peak.argmax()/rate,5)])
    sys.exit()

rows = []
for path in root.glob('*.csv'):
    with path.open() as f:
        rows.extend(csv.reader(f,escapechar=chr(92)))
assert len(rows)==1540 and len({r[0] for r in rows})==1540
with ThreadPoolExecutor(4) as workers:
    results = sorted(workers.map(analyze,rows))
for bank,count in [('factory',500),('omom',270)]:
    data = [r for r in results if r[0]==bank]
    assert [(r[1],r[3]) for r in data]==[(p,w) for p in range(count) for w in '01']
    with (dest/(bank+'.csv')).open('w') as f:
        out = csv.writer(f,lineterminator='\n')
        out.writerow('bank program name wheel unison trim_tenths invalid changed linear_dbfs estimated_dbtp rms_db lr_db mono_delta_db dc_dbfs n1 n2 n3 n4 n5 n6 sustain end'.split())
        out.writerows(data)
