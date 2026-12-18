#include "p6/P6Engine.h"
#include "p6/SysexStream.h"
#include "p6/SonicMixer.h"
#include <fstream>
#include <iterator>
#include <iostream>
#include <cmath>
#include <stdexcept>
#include <vector>
using namespace p6;

struct Level {
    double energy=0,peak=0;
    void add(double x) {
        if(!std::isfinite(x)) throw std::runtime_error("non-finite signal");
        energy+=x*x;
        peak=std::max(peak,std::abs(x));
    }
};
double db(double x) { return 20*std::log10(std::max(1.e-9,x)); }

int main(int argc,char** argv) {
    std::ifstream f("plugin/assets/presets/sequential_factory.syx",std::ios::binary);
    std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(f),{}};
    auto bank=decodeP6SysexStream(bytes);
    if(!bank.errors.empty() || bank.entries.size()!=500) return 2;
    MapperCalibration a;
    a.sonicAlpha01=true;
    auto b=a;
    b.sonicMixer02=true;
    std::cout<<"program,above_knee_pct,rms_a_db,rms_b_db,peak_a_db,peak_b_db,residual_db\n";
    for(const auto& entry:bank.entries) {
        const auto& patch=entry.patch;
        int id=patch.bank*100+patch.program;
        if(argc==2) {
            if(id!=88 && id!=67 && id!=0 && id!=82) continue;
            for(bool on:{false,true}) {
                P6Engine e;
                e.prepare(48000,2);
                e.loadPatch(patch,on?b:a);
                std::ofstream file(std::string(argv[1])+"/"+std::to_string(id)+(on?"B":"A")+".f32",std::ios::binary);
                int notes[]={36,43,46,48,55,51};
                for(int i=0;i<240000;++i) {
                    if(i<144000 && i%24000==0) e.noteOn(notes[i/24000],.85);
                    if(i<144000 && i%24000==17500) e.noteOff(notes[i/24000]);
                    auto s=e.process();
                    float frame[]={float(s.left),float(s.right)};
                    file.write(reinterpret_cast<const char*>(frame),sizeof(frame));
                }
                if(!file) return 3;
            }
            continue;
        }
        P6Voice x,y;
        x.prepare(48000,1,2);
        y.prepare(48000,1,2);
        x.setParams(mapPatchToDSP(patch,a).voice);
        y.setParams(mapPatchToDSP(patch,b).voice);
        x.noteOn(48,.85);
        y.noteOn(48,.85);
        Level l,r,d;
        int hot=0;
        constexpr int n=24000;
        for(int i=0;i<n;++i) {
            auto u=x.process(),v=y.process();
            if(u.preFilter!=v.preFilter) return 4;
            hot+=std::abs(u.preFilter)>.65;
            l.add(u.dry); r.add(v.dry); d.add(u.dry-v.dry);
        }
        auto rms=[](Level z){return db(std::sqrt(z.energy/n));};
        std::cout<<id<<','<<100.*hot/n<<','<<rms(l)<<','<<rms(r)<<','
                 <<db(l.peak)<<','<<db(r.peak)<<','<<rms(d)<<'\n';
    }
}
