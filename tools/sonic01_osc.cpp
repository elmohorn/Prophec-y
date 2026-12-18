#include "p6/P6Voice.h"
#include <array>
#include <cmath>
#include <iostream>

// One second of native float PCM per request, after settling the real voice FIR.
int main() {
    int factor, mode;
    double hz, shape, width, ratio, pwm;
    while(std::cin >> factor >> hz >> shape >> width >> ratio >> mode >> pwm) {
        p6::P6Voice voice;
        voice.prepare(48000,1,factor);
        p6::VoiceParams v;
        v.ampAttack=.001;
        v.ampSustain=1;
        v.osc1.shape=shape;
        v.osc1.pulseWidth=width;
        v.osc2.semitones=12*std::log2(hz/440);
        v.osc1.semitones=v.osc2.semitones+12*std::log2(ratio);
        v.lfo.pulseWidth=pwm>0;
        v.lfo.pulseWidthRange=pwm;
        v.sync=ratio!=1;
        if(mode) v.syncCorrectionMode=p6::HardSyncCorrectionMode::StepAndSlope;
        voice.setParams(v);
        p6::VoiceDiagnostics d;
        d.bypassFilters=true;
        d.mix=p6::VoiceDiagnosticMix::Osc1Only;
        voice.setDiagnostics(d);
        voice.noteOn(69,1);
        std::array<float,48000> block{};
        for(int i=-4800;i<48000;i++) {
            double y=voice.process(std::sin(2*3.141592653589793*5*i/48000)).dry;
            if(!std::isfinite(y)) return 1;
            if(i>=0) block[i]=float(y);
        }
        std::cout.write(reinterpret_cast<const char*>(block.data()),sizeof(block)).flush();
    }
    return std::cin.eof() && std::cout ? 0:2;
}
