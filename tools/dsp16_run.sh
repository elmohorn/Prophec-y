#!/usr/bin/env bash
set -euo pipefail
root=$2
mkdir "$root"
sed -e '1iextern double initialPhase;' -e 's/phase_ = 0.0;/phase_ = initialPhase;/' src/P6LFO.cpp >"$root/lfo.cpp"
sed -e '1i#include "dsp14_curve.h"\nextern bool hybrid;' \
    -e '/^double P6Voice::filterBaseHz(/,/^}/s/^{$/{\n    if (hybrid \&\& highPass) rawControl = hybridHighPass(rawControl);/' src/P6Voice.cpp >"$root/voice.cpp"
g++ -O3 -std=c++20 -Iinclude -Iplugin -Itools tools/dsp16.cpp "$root/voice.cpp" "$root/lfo.cpp" "$1" -o "$root/test"
printf '%s\n' {factory_280,omom_15}_{0..4}_{0,1} omom_214_{0..4}_0 |
    xargs -P8 -n1 sh -c 'IFS=_; job=$2; "$1/test" $job >"$1/$job.csv"' _ "$root"
for job in factory_280 omom_15 omom_214; do
    "$root/test" "${job%_*}" "${job##*_}" 0 0 "$root/${job}_"
done
"$root/test" omom 214 5 0 >"$root/osc_control.csv"
"$root/test" factory 280 6 0 "$root/phase_" >/dev/null
