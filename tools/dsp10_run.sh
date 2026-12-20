#!/usr/bin/env bash
set -euo pipefail
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
# DSP-10 predates rotation. Restore the old idle scan for both control builds.
sed '/    \/\/ Rotate idle voices only/,/        return \*idle;/c\
    for (auto\& s : voices_)\
        if (!s.voice.active())\
            return s;' src/P6Engine.cpp >"$work/reference.cpp"
# Tap each slot before the stereo sum in a disposable copy of the engine.
sed '/const double sample = voiceSample.dry;/a\        ::stems[i] = static_cast<float>(sample);' "$work/reference.cpp" >"$work/probe.cpp"
sed -i '1i#include <array>\nextern std::array<float,6> stems;' "$work/probe.cpp"
grep -q '::stems' "$work/probe.cpp"
g++ -std=c++20 -O3 -Iinclude -Iplugin tools/dsp10_render.cpp "$work/probe.cpp" "$1" -o "$work/render"
printf '%s\n' factory_{27,88,215,257,303,323,348,354,469} omom_{98,172,187} |
    xargs -P6 -n1 "$work/render" "$2"
# Change only idle-slot selection. Never steal an active voice if a slot is idle.
python - "$work/probe.cpp" "$work/lru.cpp" <<'PY'
from pathlib import Path
import sys
s=Path(sys.argv[1]).read_text()
old="""    for (auto& s : voices_)
        if (!s.voice.active())
            return s;"""
assert s.count(old)==1
Path(sys.argv[2]).write_text(s.replace(old,"""    Slot* idle=nullptr;
    for (auto& s : voices_)
        if (!s.voice.active() && (!idle || s.age<idle->age)) idle=&s;
    if (idle) return *idle;"""))
PY
g++ -std=c++20 -O3 -Iinclude -Iplugin tools/dsp10_render.cpp "$work/lru.cpp" "$1" -o "$work/lru"
for id in factory_27 factory_323; do "$work/lru" "$2/lru" "$id" lru; done
# Verify the tap does not alter stereo output or pre-FX frames.
g++ -std=c++20 -O3 -Iinclude -Iplugin tools/dsp10_render.cpp "$work/reference.cpp" "$1" -o "$work/control"
printf '%s\n' factory_{27,88,215,257,303,323,348,354,469} omom_{98,172,187} |
    xargs -P6 -n1 sh -c '"$1" "$2" "$3" control' _ "$work/control" "$work/plain"
for file in "$work/plain/"*.raw; do cmp "$file" "$2/$(basename "$file")"; done
