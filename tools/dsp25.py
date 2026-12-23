"""Summarize serial DSP-25 runs. Percentages refer to one block deadline."""
import csv
import sys
from collections import defaultdict
from pathlib import Path

import numpy as np

dest = Path(sys.argv[2])
dest.mkdir(exist_ok=True, parents=True)
groups = defaultdict(list)
powers = defaultdict(set)
with open(sys.argv[1]) as f:
    for row in csv.DictReader(f):
        rate, size, os, run, frame, midi, cpu, wall = (
            int(row[k]) for k in ('rate','block','factor','pass','frame','midi','cpu','wall'))
        key = (rate, size, os)
        powers[row['patch'],rate,os].add(float(row['power']))
        assert frame >= rate//4 and frame+size <= rate*9//4 and frame%size==0
        assert 0 < cpu and 0 < wall
        item = (cpu, wall, midi)
        groups[key+('all',0)].append(item)
        groups[key+(row['patch'],run)].append(item)
assert len(powers)==32 and all(len(v)==1 for v in powers.values())
assert len(groups)==108
with (dest/'core.csv').open('w') as f:
    out = csv.writer(f, lineterminator='\n')
    out.writerow('hz block os patch pass blocks cpu50 cpu95 cpu99 cpu_max cpu_late wall99 wall_max wall_late midi_cpu95 other_cpu95'.split())
    for key, data in sorted(groups.items()):
        rate, size, os, patch, run = key
        count = rate*9//4//size - (rate//4+size-1)//size
        assert len(data)==count*(8 if run==0 else 1)
        cpu, wall, midi = np.array(data).T
        cpu, wall = [x*rate/(size*1e7) for x in (cpu, wall)]
        def pct(x,*q):
            return np.round(np.percentile(x,q),3)
        out.writerow([*key,len(cpu),*pct(cpu,50,95,99,100),sum(cpu>100),
                      *pct(wall,99,100),sum(wall>100),*pct(cpu[midi==1],95),*pct(cpu[midi==0],95)])

# Compare the exact same patch and sample offset across passes.
miss = defaultdict(set)
with open(sys.argv[1]) as f:
    for row in csv.DictReader(f):
        rate, size, os, run = (int(row[k]) for k in ('rate','block','factor','pass'))
        for timer in ('cpu','wall'):
            if int(row[timer])*rate > size*10**9:
                miss[rate,size,os,timer,run].add((row['patch'],row['frame']))
with (dest/'repeat.csv').open('w') as f:
    w = csv.writer(f, lineterminator='\n')
    w.writerow(['hz','block','os','timer','late_pass1','late_pass2','both'])
    for rate,size,os,patch,run in sorted(groups):
        if run:
            continue
        for timer in ('cpu','wall'):
            a,b = (miss[rate,size,os,timer,i] for i in (1,2))
            w.writerow([rate,size,os,timer,len(a),len(b),len(a&b)])
