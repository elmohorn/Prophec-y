"""Build an isolated contour experiment from a clean copy of the core (Linux)."""
import json
import shutil
import subprocess as sp
import sys
from pathlib import Path

out = Path(sys.argv[1]).resolve()
out.mkdir(parents=True, exist_ok=False)
for folder in ('include', 'src'):
    shutil.copytree(folder, out/folder)
renderer = out/'render.cpp'
shutil.copy('tools/render_events_calibration.cpp', renderer)

def edit(path, before, after):
    text = path.read_text()
    if text.count(before) != 1:
        raise ValueError(before)
    path.write_text(text.replace(before, after))

header = out/'include/p6/ADSREnvelope.h'
edit(header, '    void prepare', '''    inline static double ampA=1, ampD=3.5, filterA=1, filterD=3.5;
    double attackK=1, fallK=3.5;
    void prepare''')
voice = out/'src/P6Voice.cpp'
edit(voice,'    ampEnv_.prepare', '''    ampEnv_.attackK=ADSREnvelope::ampA;
    ampEnv_.fallK=ADSREnvelope::ampD;
    filterEnv_.attackK=ADSREnvelope::filterA;
    filterEnv_.fallK=ADSREnvelope::filterD;
    ampEnv_.prepare''')
env = out/'src/ADSREnvelope.cpp'
edit(env,'attackSeconds_, 1.0','attackSeconds_, attackK')
for stage in ('decay','release'):
    edit(env, stage+'Seconds_, kEnvConstants', stage+'Seconds_, fallK')
edit(env,'aim_ = kAttackAim;', 'aim_ = attackK==1 ? kAttackAim : -1/std::expm1(-attackK);')
for prefix in ('aim_ = -','aim_ = sustain_ - '):
    edit(env,prefix+'kUndershoot',prefix+'(fallK==3.5 ? kUndershoot : 1/std::expm1(fallK))')
profiles = {'default': {'renderer_args': []}}
branches = []
for dest in ('amp','filter'):
    for stage,values in [('A',[0.25,2]), ('D',[2,5])]:
        for i,value in enumerate(values):
            name = dest+'_'+('attack' if stage=='A' else 'fall')+('_high' if i else '_low')
            profiles[name] = {'renderer_args':['--'+name]}
            branches.append(f'else if(a=="--{name}") p6::ADSREnvelope::{dest}{stage}={value};')
edit(renderer,'else if(a=="--vca-profile")','\n        '.join(branches)+'\n        else if(a=="--vca-profile")')
profiles['pair'] = {'renderer_args':['--amp_fall_high','--filter_fall_low']}
(out/'profiles.json').write_text(json.dumps({'profiles':profiles},indent=2)+'\n')
sources = Path('CMakeLists.txt').read_text().split('add_library(p6core',1)[1].split(')',1)[0].split()
sp.run(['g++','-std=c++20','-O2','-Iinclude','-I'+str(Path('tools').resolve()),
        *sources,'render.cpp','-o','render'],cwd=out,check=True)
sp.run(['g++','-std=c++20','-O2','-Iinclude',*sources,
        str(Path('tools/son01_contour_probe.cpp').resolve()),'-o','probe'],cwd=out,check=True)
with (out/'probe.csv').open('w') as stream:
    sp.run([out/'probe'],stdout=stream,check=True)
