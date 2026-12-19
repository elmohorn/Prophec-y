"""A then B for each patch, with a shared listening gain per pair."""
from pathlib import Path
import sys
import wave
import numpy as np

parts=[]
for name in ('factory_159_0','factory_103_0','omom_197_0'):
    pair=[np.fromfile(Path(d)/(name+'.raw'),'<f4').reshape(144000,2).astype(float)
          for d in sys.argv[1:3]]
    gain=.76/max(np.max(np.abs(x)) for x in pair)
    for x in pair:
        x[-480:] *= np.linspace(1,0,480)[:,None]
        parts.extend([x*gain,np.zeros((24000,2))])
audio=np.concatenate(parts[:-1])
assert np.isfinite(audio).all() and np.abs(audio).max()<1
with wave.open(sys.argv[3],'wb') as f:
    f.setparams((2,2,48000,0,'NONE','NONE'))
    f.writeframes(np.rint(audio*32767).astype('<i2').tobytes())
