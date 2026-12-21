#!/usr/bin/env bash
set -euo pipefail
lib=$1
root=$2
mkdir "$root"
for variant in a b; do
    dir=$root/$variant
    mkdir "$dir"
    extra=()
    if [[ $variant == b ]]; then
        sed -e '1i#include "dsp14_curve.h"' \
            -e '/^double P6Voice::filterBaseHz(/,/^}/s/^{$/{\n    if (highPass) rawControl = hybridHighPass(rawControl);/' \
            src/P6Voice.cpp >"$dir/voice.cpp"
        grep -q 'rawControl = hybridHighPass' "$dir/voice.cpp"
        extra+=("$dir/voice.cpp")
    fi
    g++ -std=c++20 -O3 -Iinclude -Iplugin -Itools tools/dsp08_bank.cpp "${extra[@]}" "$lib" -o "$dir/render"
    seq 0 7 | xargs -P8 -n1 sh -c '"$1/render" "$1" "$2" 8 >"$1/$2.csv"' _ "$dir"
done
g++ -std=c++20 -O2 -Iinclude tools/dsp12_mapping.cpp "$lib" -o "$root/map"
"$root/map" >"$root/map.csv"
g++ -std=c++20 -O3 -Iinclude -Itools tools/dsp13_sweep.cpp "$root/b/voice.cpp" "$lib" -o "$root/sweep"
"$root/sweep" >"$root/sweep.csv"
