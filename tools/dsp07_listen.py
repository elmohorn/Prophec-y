"""A/B/C at matched RMS. Inputs are the DSP-06 unity renders."""
from pathlib import Path
import subprocess
import sys
import wave
import numpy as np

root = Path(sys.argv[1])
parts = []
for case, seconds in [('14_triad36',2),('14_poly',4)]:
    path = root / (case+'_0.raw')
    raw = np.fromfile(path,'<f4').reshape(-1,2)
    guarded = np.frombuffer(subprocess.check_output([sys.argv[2],path]),'<f4').reshape(-1,5,2)
    for source in (raw,np.clip(raw,-1,1),guarded[:,4,:]):
        part = source[19200:19200+48000*seconds].astype(float)
        part[-2400:] *= np.linspace(1,0,2400)[:,None]
        parts.extend([part/np.sqrt(np.mean(part**2)),np.zeros((24000,2))])
audio = np.concatenate(parts[:-1])
audio *= .8/np.max(np.abs(audio))
assert np.isfinite(audio).all()
with wave.open(sys.argv[3],'wb') as f:
    f.setparams((2,2,48000,0,'NONE','NONE'))
    f.writeframes(np.rint(audio*32767).astype('<i2').tobytes())
