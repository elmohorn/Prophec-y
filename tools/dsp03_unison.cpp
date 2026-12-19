#include "p6/P6Engine.h"
#include "p6/SysexStream.h"
#include "p6/NrpnCodec.h"
#include <fstream>
#include <iterator>
#include <vector>
#include <string>
#include <cmath>
using namespace p6;

#ifdef DSP03_PHASE_PROBE
double phaseOffset=0;
#endif
int main(int argc,char** argv) {
    if(argc!=3) return 1;
    const int note=std::stoi(argv[2]);
    std::ifstream bank("plugin/assets/presets/sequential_factory.syx",std::ios::binary);
    const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(bank),{}};
    const auto decoded=decodeP6SysexStream(bytes);
    if(!decoded.errors.empty() || decoded.entries.size()!=500) return 2;
    const auto& original=decoded.entries[88].patch;
    const auto& raw=original.rawPayload;
    if(original.bank!=0 || original.program!=88 || raw[28]!=127 || raw[46] || raw[58]
        || raw[84]!=1 || raw[85]!=1 || raw[18]!=19) return 3;
    constexpr int sr=48000;
    for(int pre:{0,125,250,500,1000,1500,2250,3000}) {
#ifdef DSP03_PHASE_PROBE
        for(const std::string mode:{"phase0","phase45","phase90","phase180"}) {
            phaseOffset=std::stoi(mode.substr(5))/360.;
#else
        for(const std::string mode:{"normal","noSlop","one","half","center"}) {
#endif
            // Verify the analytical pan reconstruction on the actual engine.
            if((mode=="half" || mode=="center") && pre!=0 && pre!=1500) continue;
            auto p=original;
            if(mode=="noSlop") applyRawNrpn(p,{33,0});
            if(mode=="one") applyRawNrpn(p,{156,0});
            P6Engine e;
            e.prepare(sr,2);
            e.loadPatch(p,{});
            if(mode=="half") e.setPanSpread(.5);
            if(mode=="center") e.setPanSpread(0);
            for(int i=0;i<pre*48;i++) e.process();
            e.noteOn(note,.8);
            if(e.activeVoiceCount()!=(mode=="one"?1:2)) return 4;
            std::ofstream out(std::string(argv[1])+"/"+std::to_string(note)+"-"+
                std::to_string(pre)+"-"+mode+".raw",std::ios::binary);
            for(int i=0;i<2*sr;i++) {
                if(i==sr*3/2) e.noteOff(note);
                auto y=e.process();
                double pair[]={y.left,y.right};
                if(!std::isfinite(y.left+y.right)) return 5;
                out.write(reinterpret_cast<const char*>(pair),sizeof(pair));
            }
            if(!out) return 6;
        }
    }
}
