"""Inspect phase cancellation in the two-voice, dry 088 patch only."""
import csv
import sys
from pathlib import Path
import numpy as np

root=Path(sys.argv[1])
def load(n,t,mode):
    x=np.fromfile(root/f'{n}-{t}-{mode}.raw',np.float64).reshape(96000,2)
    if not np.isfinite(x).all(): raise ValueError(mode)
    return x

def pan(s):
    angles=(1+s*np.array([-1.,.6]))*np.pi/4
    return np.stack([np.cos(angles),np.sin(angles)],axis=1)

def db(x):
    return 10*np.log10(max(np.mean(x*x),1e-20))

def analyze(x):
    m=x.mean(axis=1)
    return [db(x),db(m),db(m)-db(x)]

def main():
    rows=[]
    for n in [36,48,60,72]:
        for t in [0,125,250,500,1000,1500,2250,3000]:
            for mode in ['normal','noSlop','one','phase0','phase45','phase90','phase180']:
                original=load(n,t,mode)
                if mode=='phase0': np.testing.assert_array_equal(original,load(n,t,'normal'))
                voices=original@np.linalg.inv(pan(1))
                corr=np.corrcoef(voices.T)[0,1] if mode!='one' else None
                for scale in ([1] if mode=='one' or mode.startswith('phase') else [1,.65,.5,0]):
                    x=original if scale==1 else voices@pan(scale)
                    if mode=='normal' and t in [0,1500] and scale in [.5,0]:
                        actual=load(n,t,'center' if scale==0 else 'half')
                        np.testing.assert_allclose(x,actual,rtol=0,atol=1e-10)
                    # Zero-phase 20-150 Hz projection on the entire two-second clip.
                    freq=np.fft.rfftfreq(len(x),1/48000)
                    spec=np.fft.rfft(x,axis=0)
                    spec[(freq<20)|(freq>150)]=0
                    bass=np.fft.irfft(spec,axis=0)
                    rows.append([n,t,mode,scale,corr,*analyze(x),*analyze(bass)])
    with open(sys.argv[2],'w') as f:
        w=csv.writer(f,lineterminator='\n')
        w.writerow('note pre_ms mode spread voice_corr stereo_db mono_db fold_db bass_stereo_db bass_mono_db bass_fold_db'.split())
        w.writerows(rows)
    for mode in ['normal','noSlop','one','phase0','phase45','phase90','phase180']:
        for n in [36,48,60,72]:
            z=np.array([r[4:] for r in rows if r[0]==n and r[2]==mode and r[3]==1],float)
            print(mode,n,'median',np.round(np.median(z,axis=0),2),'fold range',np.round([z[:,3].min(),z[:,3].max()],2))
    for s in [1,.65,.5,0]:
        z=np.array([r[5:] for r in rows if r[2]=='normal' and r[3]==s])
        if s==1: base=z
        print(s,'median',np.round(np.median(z,axis=0),2),'delta',np.round(np.median(z-base,axis=0),2),'mono improved',sum(z[:,1]>base[:,1]))

if __name__=='__main__': main()
