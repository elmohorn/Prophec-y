"""Keep a common gain across the two Tinker clips and across all four Boa clips."""
from pathlib import Path
import sys
import wave
import numpy as np

root=Path(sys.argv[1])

def load(name):
    a=np.fromfile(root/(name+'.raw'),'<f4').reshape(144000,4)[:,:2].astype(float)
    a[-480:]*=np.linspace(1,0,480)[:,None]
    return a

tinker=[load(folder+'factory_323_1_original') for folder in ('','lru/')]
boa=[load('factory_88_1_'+test) for test in ('original','half')]
boa.extend([np.repeat(x.mean(axis=1,keepdims=True),2,axis=1) for x in boa])
parts=[]
for clips in (tinker,boa):
    gain=.75/max(np.max(np.abs(x)) for x in clips)
    for clip in clips:
        parts.extend([clip*gain,np.zeros((24000,2))])
audio=np.concatenate(parts[:-1])
assert np.isfinite(audio).all() and np.max(np.abs(audio))<1
with wave.open(sys.argv[2],'wb') as f:
    f.setparams((2,2,48000,0,'NONE','NONE'))
    f.writeframes(np.rint(audio*32767).astype('<i2').tobytes())
