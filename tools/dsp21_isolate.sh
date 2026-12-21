#!/usr/bin/env bash
set -euo pipefail
root=$2
mkdir "$root"
# Patch diagnostic copies only. Keep the existing DSP-20 MIDI performance.
sed -e '1iint mask=0;' \
    -e '/    const bool held=/i\    mask=std::stoi(mode);' \
    -e '/if(i==48000) for/s/i==48000/i==48000 \&\& mask!=9/' \
    -e '/if(i==72000) send/s/i==72000/i==72000 \&\& mask!=10/' \
    -e '/if(i==96000) {/s/i==96000/i==96000 \&\& mask!=11/' \
    -e 's/for(int g:{0,1}) probe/for(int g:{1}) probe/' tools/dsp20.cpp >"$root/bank.cpp"
sed -e '1iextern int mask;' \
    -e '/out.highPass = highPass_\.process/s/params_.highPass.resonance/(mask==3?0.:params_.highPass.resonance)/' \
    -e '/out.highPass = highPass_\.process/a\        if(mask==1) out.highPass=input;' \
    -e '/out.lowPass = lowPass_\.process/s/params_.lowPass.resonance/(mask==4?0.:params_.lowPass.resonance)/' \
    -e '/out.lowPass = lowPass_\.process/a\        if(mask==2) out.lowPass=out.highPass;' \
    -e 's/out.filterEnvelope, polySource, hpOct/(mask==5?0.:out.filterEnvelope), (mask==7?0.:polySource), hpOct/' \
    -e 's/out.filterEnvelope, polySource, lpOct/(mask==6?0.:out.filterEnvelope), (mask==7?0.:polySource), lpOct/' \
    -e 's/params_.lfo.highPass ?/params_.lfo.highPass \&\& mask!=8 ?/' \
    -e 's/params_.lfo.lowPass ?/params_.lfo.lowPass \&\& mask!=8 ?/' \
    src/P6Voice.cpp >"$root/voice.cpp"
g++ -O3 -std=c++20 -Iinclude -Iplugin "$root/bank.cpp" "$root/voice.cpp" "$1" -o "$root/render"
printf '%s\n' {omom_267,omom_84,factory_93,factory_465,factory_252,factory_154}_{0..11} |
    xargs -P5 -n1 sh -c 'mask=${2##*_}; "$1/render" "$1/$mask" 0 "${2%_*}" 2 "$mask" >/dev/null' _ "$root"
