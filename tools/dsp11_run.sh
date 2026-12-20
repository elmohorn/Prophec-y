#!/usr/bin/env bash
set -euo pipefail
root=$3
mkdir -p "$root" calibration/dsp11
for lib in ref new11; do
    if [ "$lib" = ref ]; then path=$1; name=before11; else path=$2; name=after11; fi
    for task in dsp08_bank dsp11_repeat dsp11_pitch; do
        g++ -O3 -std=c++20 -Iinclude -Iplugin "tools/$task.cpp" "$path" -o "$root/$task"
    done
    "$root/dsp11_pitch" >"calibration/dsp11/pitch_$lib.csv"
    for task in dsp08_bank dsp11_repeat; do
        if [ "$task" = dsp08_bank ]; then folder=$name; else folder=$lib-repeat; fi
        mkdir -p "$root/$folder"
        seq 0 7 | xargs -P8 -n1 sh -c '"$1" "$2" "$3" 8 >"$2/$3.csv"' _ "$root/$task" "$root/$folder"
    done
done
python tools/dsp11_compare.py "$root" >calibration/dsp11/bank.csv
python tools/dsp11_listen.py "$root" "$root/rotation.wav"
