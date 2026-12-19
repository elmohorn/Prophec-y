#include "p6/P6Engine.h"
#include "p6/SysexStream.h"
#include <fstream>
#include <iterator>
#include <cmath>
#include <iostream>
#include <vector>
using namespace p6;
double phaseOffset=0;
int main(int argc,char** argv) {
    if(argc!=2) return 1;
    int note=std::stoi(argv[1]);
    std::ifstream f("plugin/assets/presets/sequential_factory.syx",std::ios::binary);
    std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(f),{}};
    auto bank=decodeP6SysexStream(bytes);
    if(!bank.errors.empty() || bank.entries.size()!=500) return 2;
    std::cout<<"program,note,pre_ms,offset_deg,stereo_db,mono_db,fold_db,peak_db\n";
    int count=0;
    for(auto& entry:bank.entries) {
        auto& patch=entry.patch;
        if(patch.rawPayload[84]!=1 || patch.rawPayload[85]!=1) continue;
        ++count;
        for(int pre:{0,1500}) for(int deg:{0,90,180}) {
            phaseOffset=deg/360.;
            P6Engine e;
            e.prepare(48000,2);
            e.loadPatch(patch,{});
            for(int i=0;i<48*pre;i++) e.process();
            e.noteOn(note,.8);
            double stereo=0,mono=0,peak=0;
            for(int i=0;i<96000;i++) {
                if(i==72000) e.noteOff(note);
                auto [l,r]=e.process();
                stereo+=(l*l+r*r)*.5;
                mono+=(l+r)*(l+r)*.25;
                peak=std::max(peak,std::max(std::abs(l),std::abs(r)));
            }
            if(!(stereo>0 && mono>0 && std::isfinite(stereo))) return 3;
            std::cout<<patch.bank*100+patch.program<<','<<note<<','<<pre<<','<<deg<<','
                     <<10*std::log10(stereo/96000)<<','<<10*std::log10(mono/96000)<<','
                     <<10*std::log10(mono/stereo)<<','<<20*std::log10(peak)<<'\n';
        }
    }
    return count==16?0:4;
}
