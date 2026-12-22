"""Check DSP-21 baselines and compare actual mono level with relative loss."""
import csv
from pathlib import Path
import sys
import wave

import numpy as np

root = Path(sys.argv[1])
ref = {}
for bank in ('factory', 'omom'):
    with Path(f'calibration/dsp21/{bank}.csv').open() as f:
        for row in csv.DictReader(f):
            ref[row['key']] = float(row['mono20']), float(row['rms20'])
assert len(ref) == 1540
flagged = {k for k, (loss, _) in ref.items() if loss < -6}
assert len(flagged) == 7
modes = 'base no_fx nodist clean center wide half one lower fifth upper'.split()
modes += [f"{width}_{pitch}" for width in ("wide", "half") for pitch in ("lower", "upper", "fifth")]
keys = [f'{k}_{g}' for k in sorted({k[:-2] for k in flagged}) for g in range(2)]


def read(key, mode):
    x = np.fromfile(root/mode/(key+'.raw'), np.float32).reshape(144000, 2).astype(float)
    assert np.isfinite(x).all()
    return x


def measure(x):
    mid = x.mean(axis=1)
    stereo = 10*np.log10(np.mean(x*x))
    mono = 10*np.log10(np.mean(mid*mid))
    rho = np.corrcoef(x.T)[0, 1]
    return np.array([stereo, mono, mono-stereo, rho])


with (root/'mono.csv').open('w') as f:
    writer = csv.writer(f, lineterminator='\n')
    writer.writerow(['key', 'mode', 'stereo_dbfs', 'mono_dbfs', 'loss_db', 'correlation',
                     'delta_stereo_db', 'delta_mono_db'])
    for key in keys:
        original = measure(read(key, "base"))
        assert np.allclose(original[[2, 0]], ref[key], atol=.001, rtol=0), (key, original, ref[key])
        for mode in modes:
            pitch = mode.split("_")[-1]
            base = measure(read(key, pitch)) if pitch in ("lower", "fifth", "upper") else original
            v = measure(read(key, mode))
            writer.writerow([key, mode, *np.round(v, 4), *np.round((v-base)[:2], 4)])

# Same gain within each quartet. No makeup gain for mono.
clips = []
for key, variant in [('factory_215_0', 'wide'), ('factory_88_1', 'half'),
                     ('factory_348_0', 'wide'), ('factory_354_0', 'wide'),
                     ('omom_98_0', 'wide')]:
    pair = [read(key, m) for m in ('base', variant)]
    gain = 26000 / np.max(np.abs(pair))
    for x in pair:
        x *= gain
        x[-480:] *= np.linspace(1, 0, 480)[:, None]
        clips.extend([x, np.repeat(x.mean(axis=1, keepdims=True), 2, axis=1)])
with wave.open(str(root/'Prophec-Y-DSP23-Mono.wav'), 'wb') as f:
    f.setparams((2, 2, 48000, 0, 'NONE', ''))
    f.writeframes(np.rint(np.concatenate(clips)).astype('<i2').tobytes())
