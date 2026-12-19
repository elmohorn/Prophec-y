#include "p6/P6Engine.h"
#include "p6/SysexStream.h"
#include "p6/NrpnCodec.h"
#include "../plugin/OutputStage.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <vector>

using namespace p6;
static void check(bool ok) { if (!ok) throw std::runtime_error("DSP06 invariant"); }

// poly-steal.mid, 960 PPQN at 120 BPM and 48 kHz. A control omits
// only the selected seventh note so the preceding history is identical.
static void render(P6PatchState patch, const std::string& test, int omit,
                   const std::filesystem::path& root) {
    const bool triad = test.starts_with("triad");
    const bool dry = !triad || test.ends_with("dry");
    const int transpose = triad ? std::stoi(test.substr(5))-48 : 0;
    if (dry) applyRawNrpn(patch, {135,0});
    P6Engine engine;
    engine.prepare(48000,2);
    engine.loadPatch(patch,{});
    check(!engine.unisonEnabled());
    if (dry) {
        check(!engine.effectsSettingsForDiagnostics().enabled);
        engine.setDistortion(0);
    }
    constexpr int chord[]{48,52,55,59,62,65};
    constexpr int levels[]{-29,-18,-12,-6,0};
    p6plugin::OutputStage stages[5];
    for (int i=0;i<5;++i) stages[i].prepare(48000,levels[i]);
    const auto id = std::to_string(patch.bank*100+patch.program)+"_"+test;
    std::ofstream out(root/(id+"_"+std::to_string(omit)+".raw"),std::ios::binary);
    int held=-1, tail=-1;
    for (int frame=0;frame<25*(triad ? 5760 : 11353);++frame) {
        if (frame%128==0) for (auto& stage:stages) stage.beginBlock();
        if (frame%25==0) {
            int tick=frame/25;
            if (triad) {
                for (int i=0;i<3;++i) {
                    if (tick==960) engine.noteOn(chord[i]+transpose,1.);
                    if (tick==3840) engine.noteOff(chord[i]+transpose);
                }
            } else {
                if (omit!=3) for (int n:chord) {
                    if (tick==960 || tick==5952) engine.noteOn(n,102./127);
                    if (tick==2112 || tick==6912) engine.noteOff(n);
                }
                if (tick==1561 || tick==7033) {
                    (tick==1561 ? held : tail) = engine.activeVoiceCount();
                    if (omit!=(tick==1561 ? 1 : 2))
                        engine.noteOn(69,(test=="soft" ? 16. : test=="hard" ? 127. : 102.)/127);
                }
                if ((tick==2041 && omit!=1) || (tick==7513 && omit!=2)) engine.noteOff(69);
            }
        }
        auto [l,r]=engine.process();
        check(std::isfinite(l) && std::isfinite(r));
        for (int i=0;i<5;++i) {
            auto y=stages[i].process(float(l),float(r));
            for (int c=0;c<2;++c) {
                double expected=(c ? r : l)*std::pow(10.,levels[i]/20.);
                check(std::abs(y[c]-expected)<1e-6*(1+std::abs(expected)));
            }
            if (i==4) out.write(reinterpret_cast<const char*>(y.data()),2*sizeof(float));
        }
    }
    check(out.good());
    if (!omit) std::cout<<id<<','<<held<<','<<tail<<'\n';
}

int main(int argc,char** argv) {
    if (argc!=3) return 1;
    std::filesystem::create_directories(argv[1]);
    int id=std::stoi(argv[2]);
    std::ifstream in(id==14 ? "plugin/assets/presets/sequential_omom.syx" :
                     "plugin/assets/presets/sequential_factory.syx",std::ios::binary);
    std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(in),{}};
    auto bank=decodeP6SysexStream(bytes);
    check(bank.errors.empty());
    for (auto& e:bank.entries) if (e.patch.bank*100+e.patch.program==id) {
        for (int root:{36,48,60,72}) {
            auto test = "triad"+std::to_string(root);
            render(e.patch,test,0,argv[1]);
            render(e.patch,test+"dry",0,argv[1]);
        }
        render(e.patch,"poly",3,argv[1]);
        for (auto test:{"poly","soft","hard"})
            for (int omit:{0,1,2}) render(e.patch,test,omit,argv[1]);
        return 0;
    }
    return 2;
}
