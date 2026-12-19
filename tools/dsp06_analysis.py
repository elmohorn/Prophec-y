"""Compare the seventh note against the same history with only that note omitted."""
import csv
from pathlib import Path
import sys
import numpy as np
from scipy.signal import resample_poly

root = Path(sys.argv[1])
counts = {key: (int(a),int(b)) for key,a,b in csv.reader((root/'counts.csv').open())}
assert len(counts) == 44

def peak(x):
    return np.max(np.abs(x))

def load(key, omit):
    x = np.fromfile(root / f'{key}_{omit}.raw', '<f4').reshape(-1, 2)
    assert len(x) == 25*(5760 if '_triad' in key else 11353)
    assert np.isfinite(x).all()
    return x.astype(float)

out = csv.writer(sys.stdout, lineterminator='\n')
out.writerow(['case','sample_dbfs','estimated_dbtp','held_voices','tail_voices'] +
             [f'{event}_{metric}' for event in ('held','tail') for metric in
              ('prior_step','event_step','control_step','residual_step','step_ratio','solo_step_102')])
for key in sorted(counts):
    x = load(key, 0)
    tp = peak(resample_poly(x, 4, 1, axis=0, window=('kaiser', 8.6)))
    row = [key, round(20*np.log10(peak(x)),3), round(20*np.log10(tp),3)]
    if '_triad' in key:
        out.writerow(row + ['']*14)
        continue
    row.extend(counts[key])
    for omit, tick in enumerate((1561,7033),1):
        y = load(key, omit)
        n = tick*25
        np.testing.assert_array_equal(x[:n],y[:n])
        prior = peak(np.diff(x[n-481:n],axis=0))
        step = np.diff(x[n-1:n+96],axis=0)
        control = np.diff(y[n-1:n+96],axis=0)
        row.extend(round(a,7) for a in (prior,peak(step),peak(control),
                                         peak(step-control),peak(step)/prior,
                                         peak(np.diff(load(key.split('_')[0]+'_poly', 3)[n-1:n+96],axis=0))))
    out.writerow(row)
