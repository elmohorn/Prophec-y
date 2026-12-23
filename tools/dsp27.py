"""Analyze paired Windows-editor-load captures. Validate the visual interventions."""
import csv
from itertools import product
from pathlib import Path
import sys
import zipfile
import numpy as np
from dsp26 import budget, count, devices, read, timing

modes = ('closed','synth','still','static','live','half','noScope')


def valid(row):
    mode = row['mode']
    updates, meter, trace, fx, skip, hidden = (int(row[k]) for k in
        ('updates','meter','trace','fx_checks','skipped','hidden'))
    if mode == 'closed':
        return not (updates or meter or trace or fx or skip)
    if hidden or updates < 400 or not np.isfinite(float(row['renderer_pct'])):
        return False
    if mode == 'half':
        if not (0.4 < meter/updates < 0.6 and fx>0 and skip>0):
            return False
    elif mode == 'still':
        if meter:
            return False
    elif meter < updates*.9:
        return False
    if mode in ('static','still') and (fx or skip<updates*.9):
        return False
    if mode=='synth' and (fx or skip):
        return False
    if mode in ('live','noScope') and (fx<updates*.9 or skip):
        return False
    if row['device']=='Neon':
        if mode in ('live','half'):
            return trace>=meter*.9
        return trace==0
    return True


def report(source, out):
    out.mkdir(exist_ok=True, parents=True)
    keys=[(d,m) for d,m in product(devices,modes) if d=='Neon' or m!='noScope']
    takes={}
    with zipfile.ZipFile(source) as z, (out/'takes.csv').open('w') as f:
        w=csv.writer(f,lineterminator='\n')
        w.writerow('device mode pass renderer_pct updates meter trace fx_checks skipped hidden valid p50_us p95_us p99_us p999_us max_us late longest lag_p99_us sha256'.split())
        for row in read(z,'dsp27-summary.csv'):
            d,m,r=row['device'],row['mode'],int(row['pass'])
            data=read(z,f'dsp27/{d}_{m}_{r}.csv')
            us,lag,midi=np.array([[float(x[k]) for k in ('us','start_lag_us','midi')] for x in data]).T
            assert len(us)==count and np.isfinite([us,lag]).all() and us.min()>0
            assert float(row['elapsed_ms'])>29000 and (d,m,r) not in takes
            takes[d,m,r]=(row,us,midi)
            w.writerow([d,m,r,*[row[k] for k in 'renderer_pct updates meter trace fx_checks skipped hidden'.split()],
                        int(valid(row)),*timing(us),round(np.percentile(lag,99),2),row['sha256']])
    assert set(takes)=={(*k,r) for k in keys for r in (1,2)}
    assert all(np.array_equal(midi,t[2]) for t in takes.values())
    with (out/'summary.csv').open('w') as f:
        w=csv.writer(f,lineterminator='\n')
        w.writerow('device mode valid same_audio renderer_pct mean_budget_pct p50_us p95_us p99_us p999_us max_us late late1 late2 late_seconds repeat_late'.split())
        for d,m in keys:
            rows,parts,_=zip(*(takes[d,m,r] for r in (1,2)))
            u=np.concatenate(parts)
            a,b=(p>budget for p in parts)
            match=all(row['sha256']==takes[d,'closed',1][0]['sha256'] for row in rows)
            pct=round(np.mean([float(row['renderer_pct']) for row in rows]),2) if m!='closed' else 'NA'
            w.writerow([d,m,int(all(map(valid,rows))),int(match),pct,round(100*u.mean()/budget,2),
                        *timing(u)[:-1],a.sum(),b.sum(),np.any((u>budget).reshape(-1,375),axis=1).sum(),(a&b).sum()])


if __name__=='__main__':
    report(sys.argv[1],Path(sys.argv[2]))
