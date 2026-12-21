"""Compare matching time windows and matching complete LFO cycles separately."""
import csv
import sys
from pathlib import Path
import numpy as np
from scipy.io import wavfile

old, new, out = map(Path, sys.argv[1:])
out.mkdir(exist_ok=True, parents=True)


def db(x):
    return 10*np.log10(np.mean(x*x))


def load(folder, key):
    x = np.fromfile(folder/(key+'.raw'), '<f4').astype(float).reshape(-1, 2)
    ends = np.loadtxt(folder/(key+'.txt'), dtype=int)
    assert x.shape == (12*48000, 2) and np.isfinite(x).all()
    assert np.all(np.diff(ends) > 0) and ends[-1] <= len(x)
    return x, np.r_[0, ends]


with (out/'labyrinth.csv').open('w') as f:
    writer = csv.writer(f, lineterminator='\n')
    writer.writerow('wheel repeated window seconds_a seconds_b rms_a rms_b delta_db'.split())
    for wheel in (0, 1):
        for repeated in (0, 1):
            key = f'{wheel}_{repeated}'
            a, ea = load(old, key)
            b, eb = load(new, key)

            def compare(label, x, y):
                writer.writerow([wheel, repeated, label, *np.round(
                    [len(x)/48000, len(y)/48000, db(x), db(y), db(y)-db(x)], 5)])

            compare('first_second', a[:48000], b[:48000])
            compare('12_seconds', a, b)
            compare('after_first_second', a[48000:], b[48000:])
            if not repeated:
                assert min(len(ea), len(eb)) >= 33
                compare('cycles_1_32', a[:ea[32]], b[:eb[32]])
                compare('cycles_9_32', a[ea[8]:ea[32]], b[eb[8]:eb[32]])
                if wheel:
                    assert abs(db(b[:48000])-db(a[:48000])-3.4578) < .0001
                    # Same gain throughout. Leave the initial transient intact.
                    for clip in (a, b):
                        clip[-960:] *= np.linspace(1, 0, 960)[:, None]
                    demo = np.concatenate([a, np.zeros((48000, 2)), b])
                    wavfile.write(out/'Prophec-Y-DSP19-Labyrinth-AB.wav', 48000,
                                  np.rint(demo*28000/abs(demo).max()).astype('<i2'))
