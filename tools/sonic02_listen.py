"""Create an RMS-matched audition and separate WAV pairs with shared gain."""
from pathlib import Path
import sys
import wave
import zipfile
import numpy as np

source, dest = map(Path, sys.argv[1:])
dest.mkdir(parents=True, exist_ok=True)

def write(path, x):
    assert np.isfinite(x).all() and np.max(np.abs(x)) < .9
    with wave.open(str(path),'wb') as w:
        w.setparams((2,2,48000,0,'NONE','NONE'))
        w.writeframes((x*32767).round().astype('<i2').tobytes())
    with wave.open(str(path)) as w:
        assert w.getnframes()==len(x)

demo=[]
programs=[(88,'Boa Bass'), (67,'Carpenter Square'), (0,'Brassed Off'), (82,'Low Drone')]
with zipfile.ZipFile(dest/'Prophec-Y-Mixer-02.zip','w',zipfile.ZIP_DEFLATED) as z:
    for n,name in programs:
        pair=np.stack([np.fromfile(source/f'{n}{v}.f32','<f4').reshape(240000,2)
                       for v in 'AB']).astype(float)
        rms=np.sqrt(np.mean(pair**2,axis=(1,2)))
        assert min(rms)>1e-7 and not np.array_equal(pair[0],pair[1])
        print(name,round(20*np.log10(rms[1]/rms[0]),3))
        pair[:,-2400:]*=np.linspace(1,0,2400)[None,:,None]
        pair*=.82/np.max(np.abs(pair))
        for tag,y in zip(['A','B'],pair):
            path=source/f'{n:03}-{name}-{tag}.wav'
            write(path,y)
            z.write(path,path.name)
        pair/=np.sqrt(np.mean(pair**2,axis=(1,2),keepdims=True))
        pair*=min(.12,.82/np.max(np.abs(pair)))
        for y in pair:
            demo.extend([y,np.zeros((48000,2))])
write(dest/'Prophec-Y-Mixer-02-AB.wav',np.concatenate(demo))
