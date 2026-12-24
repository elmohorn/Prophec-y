"""Use each revision's own libp6core and include directory. Run from the project root."""
import csv
from pathlib import Path
import subprocess, sys
from concurrent.futures import ThreadPoolExecutor
import numpy as np

old_headers, old_lib, new_headers, new_lib, target = map(Path, sys.argv[1:])
target.mkdir(parents=True, exist_ok=True)
# Keep DSP-24's MIDI router, patch loader, factory trims and output protection.
source = Path('tools/dsp24.cpp').read_text()
start = source.index('        const int section=')
end = source.index('        const auto before=', start)
source = source[:start] + '''        if (i==0) send(176,1,factor==2?127:0);
        if (i==12001) send(144,48,112);
        if (i==24001) send(128,48,0);
''' + source[end:]
source = source.replace('engine.prepare(48000,factor);','engine.prepare(48000,2);')
source = source.replace('12*48000','30000')
probe = target/'probe.cpp'
probe.write_text(source)
dirs = []
for version,headers,lib in [('old',old_headers,old_lib),('new',new_headers,new_lib)]:
    d = target/version
    d.mkdir(exist_ok=True)
    subprocess.run(['g++','-O3','-std=c++20','-I'+str(headers),'-Iplugin',probe,lib,'-o',d/'render'],check=True)
    dirs.append(d)

def measure(item):
    bank, n, mode = item
    key = f'{bank}_{n}'
    data = []
    for d in dirs:
        subprocess.run([d/'render',d,bank,str(n),str(mode)],check=True)
        data.append(np.fromfile(d/(key+'.raw'),np.float32).reshape(30000,2))
    assert (dirs[0]/(key+'.csv')).read_bytes() == (dirs[1]/(key+'.csv')).read_bytes()
    x = np.asarray(data,dtype=np.float64)
    assert np.isfinite(x).all() and np.array_equal(*x[:,:12001])
    curvature = np.abs(np.diff(x[:,11999:12043],n=2,axis=1)).max((1,2))
    rms = np.sqrt(np.mean(x[:,12001:24001]**2,axis=(1,2)))
    return [key,127 if mode==2 else 0,int(np.array_equal(*x)),*curvature,*rms,*np.abs(x).max((1,2))]

with (target/'bank.csv').open('w') as stream, ThreadPoolExecutor(6) as pool:
    w=csv.writer(stream,lineterminator='\n')
    w.writerow('patch,wheel,identical,curvature_before,curvature_after,rms_before,rms_after,peak_before,peak_after'.split(','))
    for mode in (1,2):
        w.writerows(pool.map(measure,((bank,n,mode) for bank,size in [('factory',500),('omom',270)] for n in range(size))))
