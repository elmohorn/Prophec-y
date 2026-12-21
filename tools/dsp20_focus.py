import csv
import sys
from pathlib import Path
import numpy as np
from dsp20_analysis import root, out, db, edges, tp

with (out/'focus.csv').open('w') as f:
    w = csv.writer(f, lineterminator='\n')
    w.writerow('key mode rms mono edges max_curvature first_sound_ms'.split())
    for mode, key in (line.split() for line in (root/'jobs').read_text().splitlines()):
        for g in ('0', '1'):
            k = key+'_'+g
            x = np.fromfile(root/mode/(k+'.raw'), '<f4').reshape(-1, 2)
            assert len(x) == (576000 if mode=='held' else 144000) and np.isfinite(x).all()
            e = edges(x)
            rms = db(np.mean(x**2))
            audible = np.flatnonzero(abs(x).max(axis=1) > 1.e-5)
            w.writerow([k, mode, rms, round(db(np.mean(x.mean(axis=1)**2))-rms, 4),
                        len(e), max((t[1] for t in e), default=0),
                        round(audible[0]/48, 2) if audible.size else ''])

tri = Path(sys.argv[3])
x = np.fromfile(tri/'14_triad36_0.raw','<f4').reshape(-1, 2)
y = np.fromfile(tri/'guard.raw','<f4').reshape(-1, 5, 2)
assert len(x)==len(y)==144000 and np.isfinite(y).all()
with (out/'church.csv').open('w') as f:
    w = csv.writer(f, lineterminator='\n')
    w.writerow('master unprotected_tp protected_tp protected_sample rms_delta'.split())
    for i, level in enumerate((-29, -18, -12, -6, 0)):
        a, b = x*10**(level/20), y[:, i]
        w.writerow([level, tp(a), tp(b), db(float(abs(b).max())**2),
                    round(db(np.mean(b*b))-db(np.mean(a*a)), 4)])
