"""Read Windows-editor-load artifact without extracting files."""
import csv
from collections import defaultdict
from itertools import groupby, product
from pathlib import Path
import sys
import zipfile
import numpy as np

budget = 1e6 * 128 / 48000
count = 11250
devices = ('Neon','Tube','Rotary')


def read(z, name):
    return list(csv.DictReader(z.read(name).decode('utf-8-sig').splitlines()))


def timing(us):
    late = us > budget
    return [*np.round(np.percentile(us,[50,95,99,99.9,100]),2), int(late.sum()),
            max((len(list(g)) for k,g in groupby(late) if k),default=0)]


def report(archive, out):
    out.mkdir(exist_ok=True, parents=True)
    by_case = defaultdict(list)
    hashes = defaultdict(set)
    flags = {}
    with zipfile.ZipFile(archive) as z, (out/'takes.csv').open('w') as f:
        w = csv.writer(f,lineterminator='\n')
        w.writerow('device instances editor pass cpu_ms_raw elapsed_ms block_time_pct renderer_pct updates p50_us p95_us p99_us p999_us max_us late longest start_lag_p99_us midi_late no_midi_late sha256'.split())
        for row in read(z,'dsp26-summary.csv'):
            d = row['device']
            n, visible, run = (int(row[k]) for k in ('instances','editor','pass'))
            data = read(z,f'dsp26/{d}_{n}_{visible}_{run}.csv')
            us,lag,midi = np.array([[float(r[k]) for k in ('us','start_lag_us','midi')] for r in data]).T
            assert len(us)==count and np.isfinite(us).all() and (us>0).all()
            assert np.isfinite(lag).all() and np.isin(midi,[0,1]).all()
            cpu, elapsed = float(row['cpu_ms']),float(row['elapsed_ms'])
            assert cpu>=0 and elapsed>29000
            if visible:
                assert int(row['updates'])>=10 and np.isfinite(float(row['renderer_pct']))
            key = (d,n,visible)
            assert key+(run,) not in flags
            flags[key+(run,)] = us>budget
            hashes[d,n].add(row['sha256'])
            by_case[key].append((us,cpu,elapsed,midi))
            w.writerow([*key,run,cpu,elapsed,round(100*us.mean()/budget,3),row['renderer_pct'],
                        row['updates'],*timing(us),round(np.percentile(lag,99),2),
                        *(int(((us>budget)&(midi==v)).sum()) for v in (1,0)),row['sha256']])
    assert set(flags)==set(product(devices,(1,4),(0,1),(1,2)))
    with (out/'summary.csv').open('w') as f:
        w = csv.writer(f,lineterminator='\n')
        w.writerow('device instances editor blocks block_time_pct p50_us p95_us p99_us p999_us max_us late late_pass1 late_pass2 repeat_late affected_seconds midi_blocks midi_late unique_audio'.split())
        for key in product(devices,(1,4),(0,1)):
            measurements,cpu,elapsed,midi=zip(*by_case[key])
            us=np.concatenate(measurements)
            a,b=(flags[key+(i,)] for i in (1,2))
            mask=np.concatenate(midi)==1
            w.writerow([*key,len(us),round(100*us.mean()/budget,3),*timing(us)[:-1],
                        a.sum(),b.sum(),(a&b).sum(),np.any((us>budget).reshape(-1,375),axis=1).sum(),
                        mask.sum(),(mask&(us>budget)).sum(),len(hashes[key[:2]])])


if __name__ == '__main__':
    report(sys.argv[1],Path(sys.argv[2]))
