import sys
from pathlib import Path
import numpy as np
from scipy.io import wavfile

root = Path(sys.argv[1])
x = np.fromfile(root/'demo.raw', '<f4').reshape(2, 432000, 2).astype(float)
assert np.isfinite(x).all()
for section in x:
    for block in np.split(section, 3):
        env = np.sqrt(np.mean(block.reshape(-1, 480, 2)**2, axis=(1, 2)))
        spectrum = abs(np.fft.rfft((env-env.mean())*np.hanning(len(env)), n=10000))
        print('Envelope peak (Hz)', np.argmax(spectrum)*.01)
x[:, -1440:] *= np.linspace(1., 0., 1440)[:, None]
y = np.concatenate([x[0], np.zeros((24000, 2)), x[1]])
wavfile.write(root/'Prophec-Y-DSP18-Tempo.wav', 48000, np.rint(y*28000/np.max(abs(y))).astype('<i2'))
