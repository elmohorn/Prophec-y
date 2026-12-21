// Hold one note while the simulated host changes tempo. Use a dry diagnostic
// triangle tremolo on program 000 so delay and pitch cannot mask the speed.
#include "p6/P6PerformanceScheduler.h"
#include "p6/SysexStream.h"
#include <cmath>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <vector>

int main(int argc,char** argv) {
    if (argc!=2) return 1;
    std::ifstream f("plugin/assets/presets/sequential_factory.syx",std::ios::binary);
    std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(f),{}};
    auto data=p6::decodeP6SysexStream(bytes);
    auto patch=data.entries.at(0).patch;
    auto set=[&](int nrpn,int raw) {
        for(auto& param:patch.rawParameters) if(param.id==nrpn) {
            param.raw=raw;
            return;
        }
        throw std::runtime_error("missing parameter");
    };
    std::ofstream file(argv[1],std::ios::binary);
    set(135,0);
    set(88,110);
    set(89,194);
    set(90,0);
    for(int i=93;i<=98;++i) set(i,i==96);
    for(int sync:{0,1}) {
        set(91,sync);
        p6::P6Engine engine;
        engine.prepare(48000,2);
        p6::P6PerformanceScheduler scheduler(engine);
        scheduler.prepare(48000);
        scheduler.loadPatch(patch);
        scheduler.setArpeggiatorEnabled(false);
        double ppq=0.;
        for(int i=0;i<9*48000;++i) {
            const double bpm=i<144000 ? 60. : i<288000 ? 120. : 180.;
            if(i%128==0) scheduler.alignToHostPpq(ppq,bpm,true);
            if(!i) scheduler.noteOn(48,1.);
            ppq+=bpm/(60*48000);
            auto [l,r]=scheduler.process();
            const float x[]{float(l),float(r)};
            file.write(reinterpret_cast<const char*>(x),sizeof(x));
        }
    }
    file.close();
    return !file;
}
