// Standalone engine probe. With a filename, capture the two channels for cmp.
#include "p6/P6Engine.h"
#include <array>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>

int main(int argc, char** argv)
{
    std::ofstream capture;
    if (argc > 1) capture.open(argv[1], std::ios::binary);
    if (argc > 1 && !capture) return 1;
    std::cout << "rate,factor,voices,us_per_64,checksum\n";
    for (int rate : {48000,96000}) for (int factor : {1,2,4,8}) {
        for (int count : {0,1,6}) {
            p6::P6Engine engine;
            engine.prepare(rate,factor);
            p6::VoiceParams p;
            p.osc1.shape=.32;
            p.osc2.shape=.74;
            p.osc2.fineCents=7;
            p.lowPass.cutoffControl=91;
            p.lowPass.resonance=.41;
            p.ampRelease=.012;
            p.filterRelease=.024;
            engine.setVoiceParams(p);
            engine.setPanSpread(.7);
            for (int i=0;i<count;++i) engine.noteOn(48+i*3,.78);
            for (int i=0;i<4096;++i) engine.process();
            if (engine.activeVoiceCount()!=static_cast<unsigned>(count)) return 2;
            double sum=0;
            const auto start=std::chrono::steady_clock::now();
            constexpr int blocks=300;
            for (int i=0;i<blocks*64;++i) {
                auto out=engine.process();
                sum+=out.left+.25*out.right;
            }
            const auto us=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count();
            std::cout<<rate<<','<<factor<<','<<count<<','<<us/blocks<<','<<sum<<'\n';
            if (argc==1) continue;
            // Wake every voice after silence. Exercise changes while idle,
            // nonzero FIR tails, reassignments, sync and fallback paths.
            for (int i=0;i<40000;++i) {
                if(i==0 || i==11000 || i==30000) engine.allNotesOff();
                if(i==4200) {
                    p.sync=true; p.sonicAlpha01=true; p.sonicMixer02=true;
                    p.aftertouch.amount=.8; p.aftertouch.lowPass=true; p.aftertouch.amp=true;
                    engine.setVoiceParams(p);
                    engine.setChannelPressure(.45);
                    engine.setPitchBend(.32);
                    engine.setAnalogBehavior({1,.35f,.75f,.5f,.5f,.25f});
                }
                if(i==6500 || i==16000 || i==24200 || i==34900)
                    for (int n=0;n<6;++n) engine.noteOn(42+5*n,.8);
                if(i==13900) {p.slopDepthCents=8; p.polyMod.osc2Amount=.4; p.polyMod.osc1FreqAmount=.12; engine.setVoiceParams(p);}
                if(i==19500) engine.midiAllSoundOff();
                if(i==21000) {p.slopDepthCents=0; p.polyMod.osc2Amount=0; engine.setVoiceParams(p);}
                if(i==26000) engine.noteOn(74,.5);
                const auto out=engine.process();
                for(double x:{out.left,out.right}) {
                    if(!std::isfinite(x)) return 3;
                    capture.write(reinterpret_cast<const char*>(&x),sizeof x);
                }
            }
        }
    }
    return argc>1 && !capture ? 4 : 0;
}
