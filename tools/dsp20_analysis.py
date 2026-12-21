"""Run after dsp20_run.sh. Each row is a continuous three-second performance."""
import csv
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import numpy as np
from scipy.signal import resample_poly

root, out = map(Path, sys.argv[1:3])
out.mkdir(parents=True, exist_ok=True)
with open('calibration/dsp18/bank.csv') as f:
    ref = {r['id']: float(r['after_db']) for r in csv.DictReader(f)}


def raw(f):
    x = np.fromfile(f, '<f4').reshape(-1, 2)
    assert len(x) == 144000 and np.isfinite(x).all()
    return x


def db(x):
    return round(float(10*np.log10(max(x, 1e-20))), 4)


def tp(x):
    padded = np.pad(x, ((32, 32), (0, 0)), mode='edge')
    up = resample_poly(padded, 4, 1, axis=0, window=('kaiser', 8.6))
    return db(float(abs(up[128:-128]).max())**2)


def edges(x):
    # One candidate per 10 ms cell. Reject sustained high-frequency content
    # using both the largest neighbouring curvature and its RMS.
    d = abs(np.diff(x, n=2, axis=0)).max(axis=1)
    cells = np.pad(d, (1, 1)).reshape(-1, 480)
    events = []
    for j in np.flatnonzero(cells.max(axis=1) >= .005):
        i = int(j*480+cells[j].argmax())-1
        if i < 240 or i+240 >= len(d):
            continue
        near = np.r_[d[i-240:i-6], d[i+7:i+241]]
        ratio = d[i]/max(float(near.max()), 1e-8)
        if ratio >= 4 and d[i] >= 12*np.sqrt(np.mean(near**2)):
            events.append((i+1, round(float(d[i]), 6), round(float(ratio), 3)))
    return events


def measure(row):
    key, name, arp, drive, invalid, pre, med, p95, p99, over = row
    patch, g = key.rsplit('_', 1)
    assert int(invalid) == 0
    x = raw(root/(key+'.raw'))
    peak = float(abs(x).max())
    y = x.astype(float)
    power = np.mean(y*y)
    if g == '1':
        assert abs(db(np.mean(y[:48000]**2))-ref[patch]) < .0002, key
    left, right = (np.mean(ch*ch) for ch in y.T)
    mid = np.mean(y, axis=1)
    fold = db(np.mean(mid**2))-db(power)
    residual = ''
    if float(drive):
        z = raw(root/'dry'/(key+'.raw')).astype(float)
        # Best constant-gain match after removing only program distortion.
        scale = np.sum(y*z)/max(1e-20, np.sum(z*z))
        residual = db(np.mean((y-scale*z)**2)/max(1e-20, power))
    events = edges(x)
    trim = {'factory_481': 1.5, 'omom_269': 3.5}.get(patch, 0.)
    rec = dict(id=patch, gesture=g, name=name, arp=arp, distortion=drive, rms=db(power),
               peak=db(peak**2), tp4=tp(x), guard=int(float(pre)*10**((-29-trim)/20) > .841396),
               clip=int(peak >= 1), residual=residual, lr=round(db(left)-db(right), 4),
               mono=round(fold, 4), dc=db(abs(y.mean(axis=0)).max()**2),
               edges=len(events), cpu50=med, cpu95=p95, cpu99=p99, late=over)
    return rec, [(key, *e) for e in events]


def run():
    inputs = []
    for i in range(8):
        with (root/f'{i}.csv').open() as f:
            inputs.extend(csv.reader(f, escapechar='\\'))
    assert len(inputs) == 1540 and {r[0] for r in inputs} == {k+'_'+g for k in ref for g in '01'}
    with ThreadPoolExecutor(5) as pool:
        results = list(pool.map(measure, sorted(inputs)))
    for bank in ('factory', 'omom'):
        for g in '01':
            with (out/f'{bank}_{g}.csv').open('w') as f:
                w = csv.DictWriter(f, list(results[0][0]), lineterminator='\n')
                w.writeheader()
                w.writerows(r for r, _ in results if r['id'].startswith(bank+'_') and r['gesture']==g)
    with (out/'edges.csv').open('w') as f:
        w = csv.writer(f, lineterminator='\n')
        w.writerow(['key', 'frame', 'curvature', 'ratio'])
        for _, events in results:
            w.writerows(events)


if __name__ == '__main__':
    run()
