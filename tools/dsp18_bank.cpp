// Compile separately against each revision's headers and library.
#include "p6/P6PerformanceScheduler.h"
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
int main(int argc,char** argv) {
    if (argc!=3) return 1;
    const int shard=std::stoi(argv[2]);
    for(std::string bank:{"factory","omom"}) {
        std::ifstream f("plugin/assets/presets/sequential_"+bank+".syx",std::ios::binary);
        std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(f),{}};
        auto data=decodeP6SysexStream(bytes);
        if (!data.errors.empty() || data.entries.size()!=(bank=="factory"?500:270)) return 2;
        for (int i=shard;i<int(data.entries.size());i+=8) {
            auto& p=data.entries[i].patch;
            const auto id=bank+"_"+std::to_string(p.bank*100+p.program);
            const auto m=mapPatchToDSP(p,{});
            P6Engine engine;
            engine.prepare(48000,2);
            P6PerformanceScheduler s(engine);
            s.prepare(48000);
            s.loadPatch(p);
            s.setModWheel(1.);
            s.noteOn(48,1.);
            p6plugin::OutputStage stage;
            stage.prepare(48000,p6plugin::kNewMasterDb,
                p6plugin::factoryAttenuation("sequential-"+bank,p.bank,p.program,p.name));
            stage.setProtection(true);
            std::vector<float> audio;
            audio.reserve(96000);
            for(int j=0;j<48000;++j) {
                auto [l,r]=s.process();
                if (!std::isfinite(l)||!std::isfinite(r)) throw std::runtime_error(id);
                auto x=stage.process(l,r);
                audio.push_back(x[0]);
                audio.push_back(x[1]);
            }
            std::ofstream file(std::filesystem::path(argv[1])/(id+".raw"),std::ios::binary);
            file.write(reinterpret_cast<const char*>(audio.data()),audio.size()*sizeof(float));
            file.close();
            if (!file) return 3;
            std::cout<<id<<','<<m.lfo.clockSync<<','<<m.clockBpm<<','<<std::setprecision(14)
                     <<m.lfo.rateHz<<','<<engine.lfoPhaseForDiagnostics()<<std::endl;
        }
    }
}
