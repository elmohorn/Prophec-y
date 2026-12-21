"""Aggregate DSP-16 fixed wheel positions and actual LFO periods."""
import csv
import sys
from pathlib import Path

import numpy as np

root, out = map(Path, sys.argv[1:])
out.mkdir(parents=True, exist_ok=True)


def write(name, header, rows):
    with (out/(name+'.csv')).open('w') as f:
        w = csv.writer(f, lineterminator='\n')
        w.writerow(header.split())
        w.writerows(rows)


def load(name, hybrid, phase):
    with (root/f'{name}_{phase}_{hybrid}.csv').open() as f:
        rows = list(csv.reader(f))
    positions = [0, 64, 127] if phase == 4 else list(range(128))
    assert [r[:5] for r in rows] == [
        [name, str(hybrid), str(phase%4), str(res), str(cc)]
        for res in (0, 1) for cc in positions]
    data = np.array([r[5:] for r in rows], dtype=float)
    assert np.isfinite(data).all()
    return data.reshape(2, len(positions), -1)


def worst(values):
    jumps = np.abs(np.diff(values, axis=1))
    p, cc = np.unravel_index(jumps.argmax(), jumps.shape)
    return [p*90, cc, round(jumps[p, cc], 4), round(values[p, cc], 4),
            round(values[p, cc+1], 4), round(np.percentile(jumps, 95), 4),
            np.argmax(np.ptp(values, axis=0)), round(np.ptp(values, axis=0).max(), 4)]


summary, cycles = [], []
for name in ('factory_280', 'omom_15', 'omom_214'):
    for h in range(1 if name == 'omom_214' else 2):
        x = np.stack([load(name, h, p) for p in range(4)])
        assert x.shape == (4, 2, 128, 4)
        assert (x[:, :, 0] == x[0, :, 0]).all()
        write(f'{name}_{h}', 'phase_deg hp_res cc rms attack tail peak_linear',
              ([p*90, r, cc, *x[p, r, cc].round(6)]
               for p, r, cc in np.ndindex(x.shape[:3])))
        periods = load(name, h, 4)
        for r in (0, 1):
            for i, cc in enumerate((0, 64, 127)):
                cycles.append([name, h, r, cc, *periods[r, i].round(5)])
            for i, window in enumerate(('full', 'attack', 'tail')):
                summary.append([name, h, r, window, *worst(x[:, r, :, i])])
write('cycles', 'id hybrid hp_res cc cycle1 cycle2 cycle3', cycles)
write('summary', 'id hybrid hp_res window phase_deg cc_from max_step_db rms_from rms_to p95_step_db cc_max_span span_db', summary)

with (root/'osc_control.csv').open() as f:
    control = list(csv.reader(f))
assert [r[4] for r in control] == ['0', '127'] and control[0][5:] == control[1][5:]
write('osc_control', 'id hybrid quarter_phase hp_res cc rms attack tail peak_linear', control)

from scipy.io import wavfile

phase_audio = []
for q in (0, 2):
    y = np.fromfile(root/f'phase_{q}.raw', '<f4').reshape(-1, 2).astype(float)
    assert len(y) == 96000
    assert abs(10*np.log10(np.mean(y*y))-load('factory_280', 0, q)[1, 58, 0]) < .00001
    phase_audio.append(y)
gain = 1/np.max(np.abs(phase_audio))
clips = [phase_audio[0]*gain, np.zeros((24000, 2)), phase_audio[1]*gain, np.zeros((24000, 2))]
movement = []
for name in ('factory_280', 'omom_15', 'omom_214'):
    a, b = (np.fromfile(root/f'{name}_{v}.raw', '<f4').reshape(-1, 2).astype(float)
            for v in (0, 1))
    assert a.shape == b.shape == (384000, 2)
    assert np.isfinite([a, b]).all() and np.array_equal(a[:1500], b[:1500])
    def rms(x):
        return 10*np.log10(np.mean(x*x))
    movement.append([name, *np.round([rms(a), rms(b), rms(a-b)-rms(a)], 5)])
    # One constant listening gain per program preserves the wheel dynamics.
    a[-960:] *= np.linspace(1, 0, 960)[:, None]
    clips.extend([a/np.max(abs(a)), np.zeros((24000, 2))])
write('motion', 'id stepped_rms ramp_rms residual_relative_db', movement)
wavfile.write(root/'Prophec-Y-DSP16-Rueda.wav', 48000,
              np.rint(28000*np.concatenate(clips[:-1])).astype('<i2'))
