"""Compare two DSP-18 bank directories, checking phase as well as output."""
import csv
import sys
from pathlib import Path
import numpy as np

old, new, out = map(Path, sys.argv[1:])
out.mkdir(parents=True, exist_ok=True)


def data(path):
    records = {}
    for i in range(8):
        with open(path/f'{i}.csv') as f:
            for key, *fields in csv.reader(f):
                assert key not in records
                records[key] = list(map(float, fields))
    assert len(records) == 770
    return records


def rms(x):
    return 10*np.log10(max(1.e-20, np.mean(x.astype(float)**2)))


a, b = data(old), data(new)
assert a.keys() == b.keys()
results = []
for key in sorted(a):
    sync, bpm, hz, phase = a[key]
    assert a[key][:3] == b[key][:3]
    target = hz*bpm/120 if sync else hz
    for measured, expected in ((phase, hz), (b[key][3], target)):
        assert abs((measured-expected+.5) % 1 - .5) < 1.e-7, key
    x, y = [np.fromfile(path/(key+'.raw'), '<f4') for path in (old, new)]
    assert x.size == y.size == 96000 and np.isfinite([x, y]).all()
    same = x.tobytes() == y.tobytes()
    if not sync or bpm == 120:
        assert same, key
    results.append([key, int(sync), int(bpm), round(hz, 7), round(target, 7), int(same),
                    round(rms(x), 4), round(rms(y), 4), round(rms(y)-rms(x), 4)])
with (out/'bank.csv').open('w') as f:
    w = csv.writer(f, lineterminator='\n')
    w.writerow('id sync bpm before_hz after_hz identical before_db after_db delta_db'.split())
    w.writerows(results)
print('identical', sum(r[5] for r in results), 'absolute change >=3 dB',
      sum(abs(r[-1]) >= 3 for r in results))
print(sorted(results, key=lambda r: -abs(r[-1]))[:4])
