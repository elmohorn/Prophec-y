"""Usage: dsp25_windows.py out SHA=editor-load.zip ... (newest last)."""
import csv
from pathlib import Path
import sys
import zipfile
from collections import defaultdict
import numpy as np

out = Path(sys.argv[1])
out.mkdir(parents=True, exist_ok=True)
def read(z, name):
    return list(csv.DictReader(z.read(name).decode('utf-8-sig').splitlines()))

with (out/'editor.csv').open('w') as f:
    w = csv.writer(f, lineterminator='\n')
    w.writerow('commit device playing editor p50_us p99_us max_us late same_audio'.split())
    for arg in sys.argv[2:]:
        sha, path = arg.split('=',1)
        with zipfile.ZipFile(path) as z:
            rows = read(z, 'editor-load.csv')
        hashes = {(r['device'],r['playing'],r['editor']):r['sha256'] for r in rows}
        assert len(rows)==len(hashes)==24
        for r in rows:
            key = r['device'],r['playing']
            match = hashes[key+('0',)] == hashes[key+('1',)]
            w.writerow([sha,*[r[k] for k in 'device playing editor p50_us p99_us max_us late'.split()],int(match)])

groups = defaultdict(list)
with zipfile.ZipFile(path) as z:
    for r in read(z,'dsp25-windows.csv'):
        hz, block, frame = (int(r[k]) for k in ('rate','block','frame'))
        assert frame%block==0 and frame>=hz//4 and frame+block<=hz*9//4
        device = {'1':'Tube','5':'Neon','6':'Rotary'}[r['character']]
        groups[hz,block,device].append((float(r['wall_us']),int(r['midi']),float(r['peak'])))
assert len(groups)==18
with (out/'windows.csv').open('w') as f:
    w = csv.writer(f, lineterminator='\n')
    w.writerow('commit hz block device blocks deadline_us p50_us p95_us p99_us max_us late midi_p95_us other_p95_us peak'.split())
    for (hz,block,device), rows in sorted(groups.items()):
        assert len(rows)==hz*9//4//block-(hz//4+block-1)//block
        us,midi,peak=np.array(rows).T
        assert np.isfinite(rows).all() and peak.max()>0
        deadline=block*1e6/hz
        w.writerow([sha,hz,block,device,len(us),round(deadline,3),
                    *np.round(np.percentile(us,[50,95,99,100]),3),sum(us>deadline),
                    *[round(np.percentile(us[midi==k],95),3) for k in (1,0)],peak.max()])
