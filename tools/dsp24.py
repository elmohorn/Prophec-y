"""Compare time-aligned continuous takes. Never classify a transient as a click by amplitude alone."""
import csv
from pathlib import Path
import sys
import numpy as np

old, new, output = map(Path, sys.argv[1:4])
output.mkdir(parents=True, exist_ok=True)
paths = sorted(old.glob('*.raw'))
assert len(paths) == 24
with (output/'events.csv').open('w') as f:
    writer = csv.writer(f, lineterminator='\n')
    writer.writerow(['patch','identical','peak_before','peak_after','event','frames',
                     'max_curvature_before','max_curvature_after','before_gt_01','after_gt_01'])
    for path in paths:
        log = path.with_suffix('.csv')
        assert log.read_bytes() == (new/log.name).read_bytes()
        x = np.stack([np.fromfile(d/path.name, np.float32).reshape(576000,2) for d in (old,new)])
        assert np.isfinite(x).all()
        peaks = np.max(np.abs(x),axis=(1,2))
        curvature = np.max(np.abs(np.diff(x, n=2, axis=1)),axis=2)
        groups = {k:set() for k in ('on','seventh','chord','off','pedal_up','pedal_down','wheel','idle')}
        for row in csv.DictReader(log.open()):
            t = int(row['frame'])
            k = row['event']
            if k=='pedal':
                k = 'pedal_up' if row['value']=='0' else 'pedal_down'
            if k=='on' and t//120000%2:
                k = 'seventh' if row['note']=='72' and t%120000==16001 else 'chord'
            groups[k].add(t)
        for k, times in groups.items():
            if not times:
                continue
            # Include group delay plus the entire 0.4 ms bridge at 48 kHz.
            c = np.stack([curvature[:,max(0,t-2):t+40].max(axis=1) for t in sorted(times)])
            writer.writerow([path.stem,int(np.array_equal(*x)),*np.round(peaks,6),k,len(times),
                             *np.round(c.max(axis=0),6),*(c>.01).sum(axis=0)])

# Revisit the same instant, even when the post-change maximum moves elsewhere.
import wave
clips = []
with (output/'listen.csv').open('w') as f:
    w = csv.writer(f, lineterminator='\n')
    w.writerow(['patch','idle_frame','before','after','start_seconds'])
    for key, anchor in [('omom_117',512138),('factory_440',469433),
                        ('factory_289',261023),('factory_235',276023)]:
        times = [int(r['frame']) for r in csv.DictReader((old/(key+'.csv')).open())
                 if r['event']=='idle']
        t = min(times, key=lambda i:abs(i-anchor))
        assert abs(t-anchor)<50
        x = np.stack([np.fromfile(d/(key+'.raw'),np.float32).reshape(-1,2)
                      for d in (old,new)])
        values = np.abs(np.diff(x[:,t-2:t+42],n=2,axis=1)).max(axis=(1,2))
        w.writerow([key,t,*np.round(values,7),len(clips)*2])
        pair = x[:,t-48000:t+48000].copy()
        pair *= 24000/np.max(np.abs(pair))
        pair[:,:480] *= np.linspace(0,1,480)[:,None]
        pair[:,-480:] *= np.linspace(1,0,480)[:,None]
        clips.extend(pair)
with wave.open(str(output/'Prophec-Y-DSP24-AB.wav'),'wb') as f:
    f.setparams((2,2,48000,0,'NONE',''))
    f.writeframes(np.rint(np.concatenate(clips)).astype('<i2').tobytes())
