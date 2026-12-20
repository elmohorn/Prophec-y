#!/usr/bin/env bash
set -euo pipefail
mkdir -p "$2"
# Diagnostic changes are confined to an offline copy.
sed -e '1i#include "p6/P6Voice.h"\nextern int bypass;\nextern void observe(const p6::VoiceSample\&,double);' \
    -e '/out.highPass = highPass_\.process/a\        if (::bypass==1 || ::bypass==3) out.highPass=input;' \
    -e '/out.lowPass = lowPass_\.process/a\        if (::bypass==2 || ::bypass==3) out.lowPass=out.highPass;' \
    -e '/out.dry = active_ ?/i\    if (::bypass==7) vca=1.;' \
    -e '/previousDry_ = out.dry;/a\    if (active_) ::observe(out,vca);' src/P6Voice.cpp >"$2/voice.cpp"
g++ -std=c++20 -O3 -Iinclude -Iplugin tools/dsp12_render.cpp "$2/voice.cpp" "$1" -o "$2/render"
printf '%s\n' factory_{0,24,61,129,144,148,171,344,354,389,446,482} omom_{2,9,14,31,139,214} |
    xargs -P8 -n1 sh -c '"$1/render" "$1" "$2" >"$1/$2.csv"' _ "$2"
# Render controls with the untouched production library and compare actual samples.
g++ -std=c++20 -O3 -Iinclude -Iplugin tools/dsp12_render.cpp "$1" -o "$2/control"
mkdir -p "$2/reference"
printf '%s\n' factory_{0,24,61,129,144,148,171,344,354,389,446,482} omom_{2,9,14,31,139,214} |
    xargs -P8 -n1 sh -c '"$1/control" "$1/reference" "$2" control >/dev/null' _ "$2"
for f in "$2"/reference/*.raw; do cmp "$f" "$2/${f##*/}"; done
g++ -std=c++20 -O2 -Iinclude tools/dsp12_mapping.cpp "$1" -o "$2/map"
"$2/map" >"$2/parameters.csv"
