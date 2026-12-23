"""Check the Windows Glass comparison against its own control and DSP-27 audio."""
from pathlib import Path
import csv
import sys
import zipfile
import numpy as np
from dsp26 import budget, count, devices, timing, read
from dsp27 import valid

live = ['baseline', 'optimized']
probes = ['reference','skipLeds','skipDb','skipNeedles','skipMidi','noLayer','isolated']


def report(source, output):
    output.mkdir(exist_ok=True, parents=True)
    ref = Path(__file__).resolve().parents[1]/'calibration/dsp27/takes.csv'
    with ref.open() as f:
        prior = {row['device']:row['sha256'] for row in csv.DictReader(f) if row['mode']=='closed'}
    keys = [(d,m) for d in devices for m in (live+probes if d=='Neon' else live)]
    records = {}
    with zipfile.ZipFile(source) as z, (output/'takes.csv').open('w') as f:
        w=csv.writer(f,lineterminator='\n')
        w.writerow('device mode pass renderer_pct updates meter trace fx_checks skipped hidden valid p50_us p95_us p99_us p999_us max_us late longest lag_p99_us sha256'.split())
        for row in read(z,'dsp28-summary.csv'):
            d,m,r=row['device'],row['mode'],int(row['pass'])
            data=read(z,f'dsp28/{d}_{m}_{r}.csv')
            us,lag,midi=np.array([[float(x[k]) for k in ('us','start_lag_us','midi')] for x in data]).T
            assert len(us)==count and np.isfinite([us,lag]).all() and us.min()>0
            assert float(row['elapsed_ms'])>29000 and (d,m,r) not in records
            ok=valid(dict(row,mode='live' if m in live else 'static'))
            records[d,m,r]=(row,us,midi,ok)
            w.writerow([d,m,r,*[row[k] for k in 'renderer_pct updates meter trace fx_checks skipped hidden'.split()],
                        int(ok),*timing(us),round(np.percentile(lag,99),2),row['sha256']])
    assert set(records)=={(*k,r) for k in keys for r in (1,2)}
    assert all(np.array_equal(midi,t[2]) for t in records.values())
    with (output/'summary.csv').open('w') as f:
        w=csv.writer(f,lineterminator='\n')
        w.writerow('device mode valid same_audio match_dsp27 renderer_pct mean_budget_pct p50_us p95_us p99_us p999_us max_us late late1 late2 late_seconds'.split())
        for d,m in keys:
            rows,parts,_,ok=zip(*(records[d,m,r] for r in (1,2)))
            u=np.concatenate(parts)
            same=all(row['sha256']==records[d,'baseline',1][0]['sha256'] for row in rows)
            prior_match=all(row['sha256']==prior[d] for row in rows)
            pct=round(np.mean([float(row['renderer_pct']) for row in rows]),2)
            w.writerow([d,m,int(all(ok)),int(same),int(prior_match),pct,round(100*u.mean()/budget,2),
                        *timing(u)[:-1],*[int((x>budget).sum()) for x in parts],
                        np.any((u>budget).reshape(-1,375),axis=1).sum()])


if __name__=='__main__':
    report(sys.argv[1],Path(sys.argv[2]))
