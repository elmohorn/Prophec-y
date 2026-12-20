#!/usr/bin/env bash
set -euo pipefail
lib=$1
root=$2
mkdir "$root"
for curve in stock mid ref; do
    mkdir "$root/$curve"
    extra=()
    if [[ $curve != stock ]]; then
        # Change only the HP base before pitch modulation and cutoff limiting.
        result=alt
        if [[ $curve == mid ]]; then result='std::sqrt(base*alt)'; fi
        sed "/^double P6Voice::filterBaseHz(/,/^}/s@^    return base;@    if (highPass) { const double alt=40.*std::pow(500.,std::pow(std::clamp(rawControl,0.,164.)/164.,4.)); return $result; } return base;@" src/P6Voice.cpp >"$root/$curve/voice.cpp"
        grep -q 'const double alt=' "$root/$curve/voice.cpp"
        extra+=("$root/$curve/voice.cpp")
    fi
    g++ -O3 -std=c++20 -Iinclude -Iplugin tools/dsp08_bank.cpp "${extra[@]}" "$lib" -o "$root/$curve/render"
    seq 0 7 | xargs -P8 -n1 sh -c '"$1/render" "$1" "$2" 8 >"$1/$2.csv"' _ "$root/$curve"
done
