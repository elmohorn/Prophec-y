// Compile against each version separately. No edits to the factory program.
#include "p6/P6PerformanceScheduler.h"
#include "p6/SysexStream.h"
#include "FactoryHeadroom.h"
#include "OutputStage.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <vector>

using namespace p6;
namespace fs=std::filesystem;

int main(int argc,char** argv) {
    if (argc!=2) return 1;
    fs::path root=argv[1];
    fs::create_directories(root);
    std::ifstream f("plugin/assets/presets/sequential_omom.syx",std::ios::binary);
    std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(f),{}};
    auto data=decodeP6SysexStream(bytes);
    if (!data.errors.empty()) return 2;
    for(auto& entry:data.entries) {
        auto& p=entry.patch;
        if (p.bank*100+p.program!=117) continue;
        if (p.name!="Labyrinth JH") return 3;
        for(int wheel:{0,1}) for(int repeated:{0,1}) {
            P6Engine engine;
            engine.prepare(48000,2);
            P6PerformanceScheduler s(engine);
            s.prepare(48000);
            s.loadPatch(p);
            s.setModWheel(wheel);
            p6plugin::OutputStage stage;
            stage.prepare(48000,p6plugin::kNewMasterDb,
                          p6plugin::factoryAttenuation("sequential-omom",p.bank,p.program,p.name));
            stage.setProtection(true);
            const auto id=std::to_string(wheel)+"_"+std::to_string(repeated);
            std::ofstream file(root/(id+".raw"),std::ios::binary);
            std::ofstream ends(root/(id+".txt"));
            for(int i=0;i<48000*12;++i) {
                if(i==0 || (repeated && i%24000==0)) s.noteOn(48,1.);
                if(repeated && i%24000==19200) s.noteOff(48);
                const double phase=engine.lfoPhaseForDiagnostics();
                auto [l,r]=s.process();
                if(!std::isfinite(l)||!std::isfinite(r)) return 4;
                if (engine.lfoPhaseForDiagnostics()<phase) ends<<i+1<<'\n';
                auto y=stage.process(l,r);
                file.write(reinterpret_cast<const char*>(y.data()),sizeof(float)*2);
            }
            file.close();
            if (!file) return 5;
        }
        return 0;
    }
    return 6;
}
