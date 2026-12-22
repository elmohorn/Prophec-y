#!/usr/bin/env bash
set -euo pipefail
lib=${1:?p6core archive}
out=${2:?fresh output directory}
mkdir "$out"
# Instrument a disposable DSP-20 runner. Transpose note events only.
python3 - "$out" <<'PY'
from pathlib import Path
import sys
src = Path('tools/dsp20.cpp').read_text()
anchor = '    auto mapped=mapPatchToDSP(p,{});'
assert src.count(anchor)==1 and src.count('    send(176,1,gesture*127);')==1
src = src.replace(anchor, '''    if(mode=="nodist" || mode=="clean") applyRawNrpn(p,{64,0});
    if(mode=="clean") applyRawNrpn(p,{135,0});
    if(mode.starts_with("half")) applyRawNrpn(p,{63,64});
    if(mode.starts_with("wide")) applyRawNrpn(p,{63,96});
    if(mode=="one") applyRawNrpn(p,{157,0});
''' + anchor)
anchor = '    auto send=[&](int a,int b,int c) {'
assert src.count(anchor)==1
src = src.replace(anchor, anchor+'''
        if(a==144 || a==128) {
            if(mode.ends_with("lower")) b-=12;
            if(mode.ends_with("upper")) b+=12;
            if(mode.ends_with("fifth")) b+=7;
        }''')
Path(sys.argv[1],'render.cpp').write_text(src)
PY
g++ -O3 -std=c++20 -Iinclude -Iplugin "$out/render.cpp" "$lib" -o "$out/render"
for mode in base no_fx nodist clean center half wide one lower upper fifth {wide,half}_{lower,upper,fifth}; do
    mkdir "$out/$mode"
    printf '%s\n' factory_88 factory_215 factory_348 factory_354 omom_98 |
      xargs -P5 -n1 sh -c '"$1/render" "$1/$2" 0 "$3" 2 "$2" >"$1/$2/$3.log"' sh "$out" "$mode"
done
