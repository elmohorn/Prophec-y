#!/usr/bin/env bash
set -euo pipefail
root=$2
mkdir "$root"
# Offline single-engine probe. Smooth only the LFO value sent to the LPF.
sed -e '1idouble tauUs=0., filteredLfo=0.;' \
    -e '/    const bool held=/i\    tauUs=std::stod(mode);' \
    -e 's/for(int g:{0,1}) probe/for(int g:{1}) probe/' tools/dsp20.cpp >"$root/bank.cpp"
sed -e '1iextern double tauUs, filteredLfo;' \
    -e '/const double lfoSignal = lfo_.process()/a\    if(tauUs==0. || !rendered_) filteredLfo=lfoSignal; else filteredLfo+=(lfoSignal-filteredLfo)*(-std::expm1(-1.e6/(sampleRate_*tauUs)));' \
    src/P6Engine.cpp >"$root/engine.cpp"
sed -e '1iextern double filteredLfo;' \
    -e 's/params_.lfo.lowPass ? lfo :/params_.lfo.lowPass ? filteredLfo*params_.lfo.filterRangeSemitones :/' \
    src/P6Voice.cpp >"$root/voice.cpp"
g++ -O3 -std=c++20 -Iinclude -Iplugin "$root/bank.cpp" "$root/voice.cpp" "$root/engine.cpp" "$1" -o "$root/render"
printf '%s\n' {omom_267,omom_84,factory_93,factory_465,factory_252,factory_154}_{0,50,100,250} |
    xargs -P5 -n1 sh -c 'us=${2##*_}; "$1/render" "$1/$us" 0 "${2%_*}" 2 "$us" >/dev/null' _ "$root"
