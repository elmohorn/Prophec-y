// DSP-08. One uninterrupted performance per program and wheel position.
#include "p6/P6Engine.h"
#include "p6/SysexStream.h"
#include "FactoryHeadroom.h"
#include "OutputStage.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <vector>

using namespace p6;
namespace fs = std::filesystem;
constexpr int rate=48000;
constexpr int notes[]{48,52,55,60,64,67};
constexpr int velocity[]{96,48,80,112,127,127};

static void run(const P6PatchState& p, std::string bank, int wheel, fs::path root, int key) {
    const auto id=bank+"_"+std::to_string(p.bank*100+p.program)+"_"+std::to_string(wheel);
    const auto trim=p6plugin::factoryAttenuation("sequential-"+bank,p.bank,p.program,p.name);
    P6Engine engine;
    engine.prepare(rate,2);
    engine.loadPatch(p,{});
    engine.setModWheel(wheel);
    const bool centered=key==-1;
    if (centered) {
        engine.setPanSpread(0);
        key=0;
    }
    p6plugin::OutputStage stage;
    stage.prepare(rate,p6plugin::kNewMasterDb,trim);
    stage.setProtection(true);
    std::vector<float> audio;
    const int frames=(key ? 8 : 3)*rate;
    audio.reserve(2*frames);
    int changed=0, invalid=0;
    double peak=0;
    p6plugin::OutputStage linear;
    linear.prepare(rate,p6plugin::kNewMasterDb,trim);
    for (int i=0;i<frames;++i) {
        if (key) {
            // Key 1 selects the full six-note chord, other keys are solo probes.
            if (i==0 || i==6*rate) {
                for (int n:notes) {
                    if (i==0) engine.noteOn(key==1 ? n : key,1.);
                    else engine.noteOff(key==1 ? n : key);
                    if (key!=1) break;
                }
            }
        } else {
            if (i%(rate/4)==0 && i<6*(rate/4)) {
                int n=i/(rate/4);
                engine.noteOn(notes[n],velocity[n]/127.);
            }
            if (i==rate*7/4) {
                engine.setSustainPedal(true);
                for (int note:notes) engine.noteOff(note);
            }
            if (i==rate*9/4) engine.setSustainPedal(false);
        }
        auto [l,r]=engine.process();
        if (!std::isfinite(float(l)) || !std::isfinite(float(r))) ++invalid;
        auto x=linear.process(l,r);
        auto y=stage.process(l,r);
        if (x!=y) ++changed;
        peak=std::max({peak,std::abs(double(x[0])),std::abs(double(x[1]))});
        audio.push_back(y[0]);
        audio.push_back(y[1]);
    }
    std::ofstream out(root/(id+".raw"),std::ios::binary);
    out.write(reinterpret_cast<const char*>(audio.data()),audio.size()*sizeof(float));
    out.close();
    if (!out) throw std::runtime_error(id);
    if (centered) {
        auto m=mapPatchToDSP(p,{});
        std::cerr<<id<<','<<m.panSpread<<','<<(m.unison ? engine.unisonVoiceCount() : 0)
                 <<','<<m.programVolume<<','<<m.voice.ampEnvAmount<<','<<m.voice.ampAttack
                 <<','<<m.voice.lowPass.cutoffControl<<','<<m.voice.highPass.cutoffControl<<'\n';
    }
    std::cout<<id<<','<<std::quoted(p.name)<<','<<int(trim)<<','<<engine.unisonEnabled()
             <<','<<invalid<<','<<changed<<','<<peak<<std::endl;
}

int main(int argc,char** argv) {
    if (argc!=4 && argc!=6) return 1;
    int shard=std::stoi(argv[2]),count=std::stoi(argv[3]);
    if (shard<0 || count<=shard) return 2;
    fs::create_directories(argv[1]);
    for (std::string name:{"omom","factory"}) {
        std::ifstream f("plugin/assets/presets/sequential_"+name+".syx",std::ios::binary);
        std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(f),{}};
        auto bank=decodeP6SysexStream(bytes);
        if (!bank.errors.empty() || bank.entries.size()!=(name=="factory"?500:270)) return 3;
        for (int k=shard;k<int(bank.entries.size());k+=count) {
            const auto& p=bank.entries[k].patch;
            if (argc==6 && name+"_"+std::to_string(p.bank*100+p.program)!=argv[4]) continue;
            for (int wheel:{0,1}) run(p,name,wheel,argv[1],argc==6 ? std::stoi(argv[5]) : 0);
        }
    }
}
