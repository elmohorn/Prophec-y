#include "p6/P6Engine.h"
#include "p6/SysexStream.h"
#include "FactoryHeadroom.h"
#include "OutputStage.h"
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <vector>

using namespace p6;
constexpr int rate=48000;
double initialPhase;
bool hybrid;

struct Level {
    double energy{}, peak{};
    int frames{};
    void add(double l,double r) {
        if (!std::isfinite(l) || !std::isfinite(r)) throw std::runtime_error("invalid audio");
        energy+=(l*l+r*r)*.5;
        peak=std::max({peak,std::abs(l),std::abs(r)});
        ++frames;
    }
    double rms() const { return 10*std::log10(std::max(energy/frames,1.e-20)); }
};

void test(const P6PatchState& p,const std::string& bank,int phase,int res,int cc,bool cycles,bool isolate,const char* path=nullptr) {
    initialPhase=phase*.25;
    P6Engine engine;
    engine.prepare(rate,2);
    engine.loadPatch(p,{});
    const auto m=mapPatchToDSP(p,{});
    if (!res || isolate) {
        auto v=m.voice;
        if (!res) v.highPass.resonance=0.;
        if (isolate) v.lfo.osc1Freq=v.lfo.osc2Freq=false;
        engine.setVoiceParams(v);
    }
    engine.setModWheel(cc/127.);
    engine.noteOn(48,1.);
    if (engine.lfoPhaseForDiagnostics()!=initialPhase) throw std::runtime_error("phase");
    p6plugin::OutputStage stage;
    stage.prepare(rate,p6plugin::kNewMasterDb,
                  p6plugin::factoryAttenuation("sequential-"+bank,p.bank,p.program,p.name));
    stage.setProtection(true);
    std::ofstream capture;
    if (path) capture.open(path,std::ios::binary);
    Level all,early,late,cycle;
    int count=0;
    for(int i=0;cycles ? count<3 : i<rate*2;++i) {
        if (i>=rate*30) throw std::runtime_error("cycle timeout");
        const double before=engine.lfoPhaseForDiagnostics();
        auto [l,r]=engine.process();
        if (!std::isfinite(l)||!std::isfinite(r)) throw std::runtime_error("invalid engine");
        auto y=stage.process(l,r);
        if (path) capture.write(reinterpret_cast<const char*>(y.data()),2*sizeof(float));
        all.add(y[0],y[1]);
        if (i<rate/4) early.add(y[0],y[1]);
        if (i>=rate) late.add(y[0],y[1]);
        if (cycles) {
            cycle.add(y[0],y[1]);
            if (engine.lfoPhaseForDiagnostics()<before) {
                std::cout<<','<<cycle.rms();
                cycle={};
                ++count;
            }
        }
    }
    if (!cycles) std::cout<<','<<all.rms()<<','<<early.rms()<<','<<late.rms()<<','<<all.peak;
    std::cout<<'\n';
}

// Move one CC unit every 1500 frames. Compare against a 5 ms linear ramp
// at each change, keeping the same note, LFO and effects history.
void motion(const P6PatchState& p,const std::string& bank,const std::string& path) {
    for (int smooth:{0,1}) {
        P6Engine engine;
        engine.prepare(rate,2);
        engine.loadPatch(p,{});
        p6plugin::OutputStage stage;
        stage.prepare(rate,p6plugin::kNewMasterDb,
                      p6plugin::factoryAttenuation("sequential-"+bank,p.bank,p.program,p.name));
        stage.setProtection(true);
        std::ofstream file(path+std::to_string(smooth)+".raw",std::ios::binary);
        int previous=0;
        for(int i=0;i<8*rate;++i) {
            int index=i/1500;
            int cc=index<128 ? index : 255-index;
            double alpha=smooth ? std::min(1.,(i%1500+1)/240.) : 1.;
            engine.setModWheel((previous+alpha*(cc-previous))/127.);
            if (i%1500==1499) previous=cc;
            if (bank=="factory") {
                if (i%24000==0) engine.noteOn(48,1.);
                if (i%24000==19200) engine.noteOff(48);
            } else if (!i) engine.noteOn(48,1.);
            auto [l,r]=engine.process();
            if (!std::isfinite(l)||!std::isfinite(r)) throw std::runtime_error("invalid audio");
            auto y=stage.process(l,r);
            file.write(reinterpret_cast<const char*>(y.data()),sizeof(float)*2);
        }
        file.close();
        if (!file) throw std::runtime_error(path);
    }
}

int main(int argc,char** argv) {
    if (argc!=5 && argc!=6) return 1;
    std::string bank=argv[1];
    int id=std::stoi(argv[2]), phase=std::stoi(argv[3]);
    hybrid=std::stoi(argv[4]);
    std::ifstream f("plugin/assets/presets/sequential_"+bank+".syx",std::ios::binary);
    std::vector<std::uint8_t> b{std::istreambuf_iterator<char>(f),{}};
    auto data=decodeP6SysexStream(b);
    if (!data.errors.empty()) return 2;
    std::cout<<std::setprecision(10);
    for(auto& entry:data.entries) {
        auto& p=entry.patch;
        if (p.bank*100+p.program!=id) continue;
        if (argc==6) {
            if (phase==6) {
                for (int q:{0,2}) {
                    std::string path=std::string(argv[5])+std::to_string(q)+".raw";
                    test(p,bank,q,1,58,false,false,path.c_str());
                }
            } else motion(p,bank,argv[5]);
            return 0;
        }
        for(int res:{0,1}) for(int cc=0;cc<128;++cc) {
            bool cycles=phase==4;
            if (phase==5 && (res==0 || (cc!=0 && cc!=127))) continue;
            if (cycles && cc!=0 && cc!=64 && cc!=127) continue;
            std::cout<<bank<<'_'<<id<<','<<hybrid<<','<<phase%4<<','<<res<<','<<cc;
            test(p,bank,phase%4,res,cc,cycles,phase==5);
        }
        return 0;
    }
    return 3;
}
