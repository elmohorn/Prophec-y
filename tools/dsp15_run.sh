#!/usr/bin/env bash
set -euo pipefail
lib=$1
root=$2
mkdir "$root"
# Share DSP-08's gesture, trim, output guard and raw sample format.
sed '/^int main(/,$d;s/<<peak<<std::endl;/<<peak;/' tools/dsp08_bank.cpp >"$root/bank.cpp"
echo '#include "dsp15_probe.cpp"' >>"$root/bank.cpp"
sed -e '1i#include "dsp14_curve.h"\n#include "p6/P6Voice.h"\nextern bool hybrid;\nextern int disabled;\nextern void measure(const p6::VoiceSample\&, double);' \
    -e '/^double P6Voice::filterBaseHz(/,/^}/s/^{$/{\n    if (hybrid \&\& highPass) rawControl = hybridHighPass(rawControl);/' \
    -e 's/out.filterEnvelope, polySource, hpOct/(disabled\&1)?0.:out.filterEnvelope, (disabled\&4)?0.:polySource, hpOct/' \
    -e 's/out.filterEnvelope, polySource, lpOct/(disabled\&2)?0.:out.filterEnvelope, (disabled\&8)?0.:polySource, lpOct/' \
    -e 's/params_.lfo.highPass ?/params_.lfo.highPass \&\& !(disabled\&16) ?/' \
    -e 's/params_.lfo.lowPass ?/params_.lfo.lowPass \&\& !(disabled\&32) ?/' \
    -e '/out.highPass = highPass_\.process/s/params_.highPass.resonance/(disabled\&256)?0.:params_.highPass.resonance/' \
    -e '/out.highPass = highPass_\.process/a\        if (disabled\&64) out.highPass=input;' \
    -e '/out.lowPass = lowPass_\.process/s/params_.lowPass.resonance/(disabled\&512)?0.:params_.lowPass.resonance/' \
    -e '/out.lowPass = lowPass_\.process/a\        if (disabled\&128) out.lowPass=out.highPass;\n        if (active_) ::measure(out,input);' src/P6Voice.cpp >"$root/voice.cpp"
for bit in 1 2 4 8 16 32 64 128 256 512; do grep -Eq "disabled&$bit[^0-9]" "$root/voice.cpp"; done
g++ -O3 -std=c++20 -Iinclude -Iplugin -Itools "$root/bank.cpp" "$root/voice.cpp" "$lib" -o "$root/render"
printf '%s\n' {omom_15,factory_280,omom_214}_{0,1}_{0,1} |
    xargs -P8 -n1 sh -c 'job=$2; v=${job##*_}; pair=${job%_*}; "$1/render" "$1" "${pair%_*}" "${pair##*_}" "$v" >"$1/$job.csv"' _ "$root"
