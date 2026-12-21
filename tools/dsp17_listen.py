"""Tin Man, first-key comparison. One gain across the entire file."""
import csv
import sys
from pathlib import Path

import numpy as np
from scipy.io import wavfile

root = Path(sys.argv[1])
with (root/'attacks.csv').open() as f:
    rows = list(csv.DictReader(f))
assert len(rows) == 16
clips = []
for arp in (0, 1):
    for sync in (0, 1):
        group = [r for r in rows if int(r['arp']) == arp and int(r['sync']) == sync]
        assert [int(r['target_degrees']) for r in group] == [0, 90, 180, 270]
        print('arp', arp, 'sync', sync, 'spread dB', np.ptp([float(r['rms_dbfs']) for r in group]))
        for q, row in enumerate(group):
            x = np.fromfile(root/f'{arp}_{sync}_{q}.raw', '<f4').reshape(-1, 2).astype(float)
            assert x.shape == (96000, 2)
            assert abs(10*np.log10(np.mean(x*x))-float(row['rms_dbfs'])) < .00001
            if q in (0, 2):
                x[-480:] *= np.linspace(1, 0, 480)[:, None]
                clips.extend([x, np.zeros((24000, 2))])
audio = np.concatenate(clips[:-1])
wavfile.write(root/'Prophec-Y-DSP17-Sync.wav', 48000,
              np.rint(audio*28000/np.max(abs(audio))).astype('<i2'))
