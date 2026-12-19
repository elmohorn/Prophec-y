"""Compare continuous mono folds at one gain per preset and export stereo controls."""
from pathlib import Path
import sys
import wave
import zipfile
import numpy as np

source, dest=map(Path,sys.argv[1:])
dest.mkdir(parents=True,exist_ok=True)

def save(path,x):
    assert np.isfinite(x).all() and np.abs(x).max()<.9
    with wave.open(str(path),'wb') as f:
        f.setparams((x.shape[1],2,48000,0,'NONE','NONE'))
        f.writeframes((x*32767).round().astype('<i2').tobytes())
    with wave.open(str(path)) as f:
        assert f.getnframes()==len(x)

preview=[]
with zipfile.ZipFile(dest/'Prophec-Y-DSP03-Sesiones.zip','w',zipfile.ZIP_DEFLATED) as archive:
    for n in [88,263]:
        x=np.stack([np.fromfile(source/f'{n}-{deg}.raw','<f4').reshape(24*48000,2)
                    for deg in [0,90,180]]).astype(float)
        x*=.83/np.abs(x).max()
        x[:,-960:]*=np.linspace(1,0,960)[None,:,None]
        for deg,stereo in zip([0,90,180],x):
            for tag,audio in [('stereo',stereo),('mono',stereo.mean(axis=1,keepdims=True))]:
                path=source/f'{n:03}-{deg:03}-{tag}.wav'
                save(path,audio)
                archive.write(path,path.name)
        if n==88:
            for offset in [0,12]:
                for y in x[:2]:
                    clip=y[offset*48000:(offset+4)*48000].mean(axis=1,keepdims=True)
                    clip[:240]*=np.linspace(0,1,240)[:,None]
                    clip[-960:]*=np.linspace(1,0,960)[:,None]
                    preview.extend([clip,np.zeros((48000,1))])
save(dest/'Prophec-Y-Boa-Bass-Dos-Vueltas.wav',np.concatenate(preview))
