#include "p6/P6Engine.h"
#include "p6/SysexStream.h"
#include <fstream>
#include <iterator>
#include <iostream>
#include <cmath>
#include <vector>
using namespace p6;

int main(int argc,char**argv) {
    if(argc!=2) return 1;
    std::ifstream f("plugin/assets/presets/sequential_factory.syx",std::ios::binary);
    std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(f),{}};
    auto bank=decodeP6SysexStream(bytes);
    if(!bank.errors.empty() || bank.entries.size()!=500) return 2;
    for(bool enabled:{false,true}) {
        MapperCalibration c;
        c.sonicAlpha01=enabled;
        for(const auto& entry:bank.entries) {
            const auto& patch=entry.patch;
            int id=patch.bank*100+patch.program;
            const auto v=mapPatchToDSP(patch,c).voice;
            const auto original=mapPatchToDSP(patch,{}).voice;
            if(v.lowPass.resonance!=original.lowPass.resonance ||
               v.filterAttack!=original.filterAttack || v.sonicAlpha01!=enabled) return 3;
            if(id!=0 && id!=88 && id!=78 && id!=16) continue;
            P6Engine engine;
            engine.prepare(48000,2);
            engine.loadPatch(patch,c);
            std::ofstream file(std::string(argv[1])+"/"+std::to_string(id)+(enabled?"B":"A")+".f32",std::ios::binary);
            constexpr int sr=48000;
            int seconds=id==16?10:id==78?12:5;
            int notes[]={48,55,58,60};
            for(int i=0;i<seconds*sr;++i) {
                if(id==0 || id==88) {
                    if(i<2*sr && i%(sr/2)==0) engine.noteOn(notes[i/(sr/2)],.8);
                    if(i<2*sr && i%(sr/2)==sr/4) engine.noteOff(notes[i/(sr/2)]);
                } else {
                    if(i==0) engine.noteOn(60,.85);
                    if(i==(id==16?3:11)*sr) engine.noteOff(60);
                }
                auto s=engine.process();
                float x[]={float(s.left),float(s.right)};
                if(!std::isfinite(x[0]) || !std::isfinite(x[1])) return 4;
                file.write(reinterpret_cast<const char*>(x),sizeof(x));
            }
            if(!file) return 5;
            std::cerr<<id<<" "<<patch.name<<" "<<enabled<<"\n";
        }
    }
}
