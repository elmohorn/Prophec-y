// Repeated-note complement to dsp08_bank. Same stock patches, output and trims.
#include "p6/P6Engine.h"
#include "p6/SysexStream.h"
#include "FactoryHeadroom.h"
#include "OutputStage.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>

using namespace p6;
namespace fs = std::filesystem;
int main(int argc,char** argv) {
    if (argc!=4) return 1;
    int shard=std::stoi(argv[2]), count=std::stoi(argv[3]);
    if (shard<0 || count<=shard) return 2;
    fs::create_directories(argv[1]);
    for (std::string name:{"factory","omom"}) {
        std::ifstream f("plugin/assets/presets/sequential_"+name+".syx",std::ios::binary);
        std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(f),{}};
        auto bank=decodeP6SysexStream(bytes);
        if (!bank.errors.empty() || bank.entries.size()!=(name=="factory"?500:270)) return 3;
        for (int k=shard;k<int(bank.entries.size());k+=count) {
            const auto& p=bank.entries[k].patch;
            const auto id=name+"_"+std::to_string(p.bank*100+p.program);
            auto m=mapPatchToDSP(p,{});
            const auto trim=p6plugin::factoryAttenuation("sequential-"+name,p.bank,p.program,p.name);
            P6Engine e;
            e.prepare(48000,2);
            e.loadPatch(p,{});
            p6plugin::OutputStage stage;
            stage.prepare(48000,p6plugin::kNewMasterDb,trim);
            stage.setProtection(true);
            std::vector<float> audio;
            audio.reserve(288000);
            std::string active;
            for (int i=0;i<144000;++i) {
                if (i%12000==0) {
                    active+=char('0'+e.activeVoiceCount());
                    e.noteOn(60,96./127);
                }
                if (i%12000==6000) e.noteOff(60);
                auto [l,r]=e.process();
                if (!std::isfinite(float(l)) || !std::isfinite(float(r))) return 4;
                auto y=stage.process(l,r);
                audio.insert(audio.end(),y.begin(),y.end());
            }
            std::ofstream out(fs::path(argv[1])/(id+".raw"),std::ios::binary);
            out.write(reinterpret_cast<const char*>(audio.data()),audio.size()*sizeof(float));
            out.close();
            if (!out) return 5;
            std::cout<<id<<','<<m.unison<<','<<m.panSpread<<','<<m.voice.glideOn<<','<<active<<std::endl;
        }
    }
}
