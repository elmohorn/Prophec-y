"""Run from repo root with DSP-08 replay, DSP-20 raw directory, report directory."""
import csv
import sys
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
from dsp20_analysis import raw, edges, db, tp
import numpy as np

old, new, dest = map(Path, sys.argv[1:])
dest.mkdir(exist_ok=True, parents=True)
recorded = {}
for path in Path('calibration/dsp20').glob('*_[01].csv'):
    with path.open() as f:
        for r in csv.DictReader(f):
            recorded[r['id']+'_'+r['gesture']] = r
assert len(recorded) == 1540


def metrics(x):
    y = x.astype(float)
    rms = db(np.mean(y*y))
    return [rms, tp(x), round(db(np.mean(y[:, 0]**2))-db(np.mean(y[:, 1]**2)), 4),
            round(db(np.mean(y.mean(axis=1)**2))-rms, 4), len(edges(x))]


def compare(k):
    a, b = (raw(root/(k+'.raw')) for root in (old, new))
    same = a.tobytes() == b.tobytes()
    before = metrics(a)
    after = before if same else metrics(b)
    assert after == [float(recorded[k][c]) for c in ('rms','tp4','lr','mono','edges')], k
    return [k, int(same), *before, *after]


def save(name, header, rows):
    with (dest/(name+'.csv')).open('w') as f:
        w = csv.writer(f, lineterminator='\n')
        w.writerow(header.split())
        w.writerows(rows)


def bank():
    with ThreadPoolExecutor(5) as pool:
        rows = list(pool.map(compare, sorted(recorded)))
    for bank in ('factory', 'omom'):
        save(bank, 'key identical rms08 tp08 lr08 mono08 edges08 rms20 tp20 lr20 mono20 edges20',
             [r for r in rows if r[0].startswith(bank+'_')])
    print('Changed takes/programs', sum(not r[1] for r in rows),
          len({r[0][:-2] for r in rows if not r[1]}))
    for c in [2, 7]:
        print('median/peak/events',np.median([r[c] for r in rows]),
              max(r[c+1] for r in rows),sum(r[c+4] for r in rows))
        for i, pred in enumerate([lambda v:v < -60, lambda v:v>=0,lambda v:abs(v)>6,
                                  lambda v:v < -6,lambda v:v>0]):
            selected=[r for r in rows if pred(r[c+i])]
            print(i,len(selected),len({r[0][:-2] for r in selected}))


def isolate():
    results=[]
    for file in sorted((old/'0').glob('*.raw')):
        key=file.stem
        base=raw(file)
        assert base.tobytes() == raw(new/file.name).tobytes()
        events=edges(base)
        center=max(events,key=lambda e:e[1])[0]
        for m in range(12):
            x = raw(old/str(m)/file.name)
            if m >= 9:
                assert np.array_equal(x[:24000*(m-7)],base[:24000*(m-7)])
            local=x[center-49:center+50]
            results.append([key, m, center, len(edges(x)),
                            round(float(abs(np.diff(local,n=2,axis=0)).max()),6),
                            db(np.mean(local.astype(float)**2))])
    assert len(results)==72
    save('isolation','key mask frame events curvature local_rms', results)


if __name__=='__main__':
    if (old/'0').is_dir():
        isolate()
    else:
        bank()
