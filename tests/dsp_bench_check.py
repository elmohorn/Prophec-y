"""Validate a completed DSP-01 run without distributing any private audio."""
import csv
import math
import sys
from pathlib import Path

root=Path(sys.argv[1])
def read(name):
    with (root/name).open() as f:
        return list(csv.DictReader(f))

rows=read('bank.csv')
by_key={(r['program'],r['phrase'],r['profile']):r for r in rows}
assert len(by_key)==len(rows)==110
for (n,phrase,profile),r in by_key.items():
    base=by_key[n,phrase,'default']
    for k in ['side_mid','centroid_hz','rms_db','peak_db','upper_db','mono_db']:
        assert math.isfinite(float(r[k]))
        assert abs(float(r[k])-float(base[k])-float(r['delta_'+k]))<1e-8
    ratio=float(r['side_mid'])
    assert abs(float(r['mono_db'])+10*math.log10(1+ratio**2))<1e-6
    if profile=='mono_pan' and r['fx']=='0':
        assert ratio<1e-6
assert len(read('phase88.csv'))==21
if (root/'ra000.csv').exists():
    assert len(read('ra000.csv'))==28
    assert len(read('balance.csv'))==84
print('DSP-01 checks passed')
