"""Audition the effect of downstream hard clipping, not a plugin limiter."""
from pathlib import Path
import sys
import wave
import numpy as np

root = Path(sys.argv[1])
pieces = []
for case in ('14_triad36','14_poly'):
    x = np.fromfile(root / f'{case}_0.raw', '<f4').reshape(-1,2).astype(float)
    if case == '14_triad36':
        x = x[19200:115200]
    else:
        x = x[19200:211200]
    fade = np.ones((len(x),1))
    fade[-2400:,0] = np.linspace(1,0,2400)
    for signal in (x, np.clip(x,-1,1)):
        part = signal * fade
        pieces.append(part / np.sqrt(np.mean(part**2)))
        pieces.append(np.zeros((24000,2)))
audio = np.concatenate(pieces[:-1])
audio *= 0.8 / np.max(np.abs(audio))
assert np.isfinite(audio).all()
with wave.open(sys.argv[2], 'wb') as f:
    f.setparams((2,2,48000,0,'NONE','NONE'))
    f.writeframes(np.rint(audio*32767).astype('<i2').tobytes())
