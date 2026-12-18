// Compile only with the temporary sources produced by son01_contours.py.
#include "p6/P6Voice.h"
#include <cmath>
#include <iostream>
#include <stdexcept>

int main() {
    using E = p6::ADSREnvelope;
    std::cout << "rate,profile,stage,amp,filter,lp_hz,rms_dbfs\n";
    for (int sr : {44100,48000,96000}) {
        for (int mode=0; mode<4; ++mode) {
            E::ampD = mode & 1 ? 5 : 3.5;
            E::filterD = mode & 2 ? 2 : 3.5;
            const char* names[]={"default","amp_fall_high","filter_fall_low","pair"};
            p6::P6Voice voice;
            voice.prepare(sr,1,2);
            p6::VoiceParams p;
            p.ampAttack=p.filterAttack=1;
            p.ampDecay=p.filterDecay=1;
            p.ampSustain=p.filterSustain=.4;
            p.ampRelease=p.filterRelease=1;
            p.lowPass.cutoffControl=48;
            p.lowPass.envAmountOctaves=5;
            voice.setParams(p);
            voice.noteOn(60,1,true,true);
            for(int stage=0;stage<3;++stage) {
                if(stage==2) voice.noteOff();
                double energy=0;
                p6::VoiceSample mid{};
                for(int i=0;i<sr;++i) {
                    auto s=voice.process();
                    if(i==sr/2-1) mid=s;
                    if(i>=sr*45/100 && i<sr*55/100) energy+=s.dry*s.dry;
                }
                auto expected=[stage](double k){
                    double fraction=1/(1+std::exp(k*.5));
                    return stage==0 ? 1/(1+std::exp(-.5)) :
                           stage==1 ? .4+.6*fraction : .4*fraction;
                };
                if(!(energy>0 && std::isfinite(energy) &&
                    std::abs(mid.ampEnvelope-expected(E::ampD))<.0002 &&
                    std::abs(mid.filterEnvelope-expected(E::filterD))<.0002))
                    throw std::runtime_error("unexpected midpoint");
                std::cout<<sr<<','<<names[mode]<<','<<"ADR"[stage]<<','
                         <<mid.ampEnvelope<<','<<mid.filterEnvelope<<','
                         <<mid.lowPassCutoffHz<<','<<10*std::log10(energy*10/sr)<<'\n';
            }
        }
    }
}
