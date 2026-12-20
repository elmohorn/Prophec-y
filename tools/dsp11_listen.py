"""Stereo A/B at shared gain per preset, using twelve repeated notes."""
from pathlib import Path
import sys
import wave
import numpy as np

root=Path(sys.argv[1])
parts=[]
for name in ['factory_323','factory_270','factory_161']:
    pair=[np.fromfile(root/folder/(name+'.raw'),'<f4').reshape(144000,2).astype(float)
          for folder in ['ref-repeat','new11-repeat']]
    gain=.75/max(np.max(np.abs(x)) for x in pair)
    for x in pair:
        x[-480:]*=np.linspace(1,0,480)[:,None]
        parts.extend([x*gain,np.zeros((24000,2))])
audio=np.concatenate(parts[:-1])
assert np.isfinite(audio).all() and np.max(np.abs(audio))<1
with wave.open(sys.argv[2],'wb') as f:
    f.setparams((2,2,48000,0,'NONE','NONE'))
    f.writeframes(np.rint(audio*32767).astype('<i2').tobytes())
