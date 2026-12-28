"""Compare 48 kHz stereo renders to latency-aligned bypass. Requires numpy, scipy."""
import sys
import numpy as np
from scipy.signal import lfilter
def stats(path,t):
    x=np.fromfile(f'{path}/{t}.raw',dtype='f4').reshape(20,144000,2)
    def power(a):return np.mean(a*a,axis=(1,2))
    k=lfilter([1.53512486,-2.69169619,1.19839281],[1,-1.69065929,.73248077],x,axis=1)
    k=lfilter([1,-2,1],[1,-1.99004745,.99007225],k,axis=1)
    spec=np.abs(np.fft.rfft(x[:,24000:]*np.hanning(120000)[None,:,None],axis=1))**2
    def band(a,b):return np.sum(spec[:,int(a*2.5):int(b*2.5)],axis=(1,2))
    return np.array([power(k),power(x[:,:9600]),band(40,150),band(150,500),band(500,2000),band(2000,8000),np.max(x*x,axis=(1,2))/power(x),power(x)])
for path in sys.argv[1:]:
    ref=stats(path,0)
    print(path,'K attack bass lowMid mid top crest RMS, median / worst, dB')
    for t in range(1,7):
        d=10*np.log10(stats(path,t)/ref)
        assert np.isfinite(d).all()
        print(t,np.median(d,axis=1).round(2),np.min(d,axis=1).round(2))
