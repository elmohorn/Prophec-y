#include "p6/P6Engine.h"
#include "p6/SysexStream.h"
#include "OutputStage.h"
#include <array>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <vector>

using namespace p6;
namespace fs = std::filesystem;
std::array<float,6> stems{};
constexpr int rate=48000;
constexpr int notes[]{48,52,55,60,64,67};
constexpr int velocities[]{96,48,80,112,127,127};

static void render(const P6PatchState& p,int wheel,const std::string& test,fs::path path) {
    P6Engine e;
    e.prepare(rate,2);
    e.loadPatch(p,{});
    e.setModWheel(wheel);
    if (test=="half" || test=="center")
        e.setPanSpread(mapPatchToDSP(p,{}).panSpread*(test=="half" ? .5 : 0.));
    if (test=="dry") e.setDistortion(0.);
    StereoSample tap{};
    e.setCharacterInsert(&tap,[](void* ctx,StereoSample x) noexcept {
        *static_cast<StereoSample*>(ctx)=x;
        return x;
    },true);
    p6plugin::OutputStage output;
    output.prepare(rate,p6plugin::kNewMasterDb);
    output.setProtection(true);
    for (int i=0;i<(test=="late" ? rate*3/2 : 0);++i) e.process();
    std::ofstream f(path,std::ios::binary);
    for (int i=0;i<rate*3;++i) {
        if (test=="repeat") {
            if (i%12000==0) e.noteOn(60,96./127);
            if (i%12000==6000) e.noteOff(60);
        } else if (test=="solo" || test=="chord") {
            if (!i) for (int n:notes) {
                e.noteOn(n,96./127);
                if (test=="solo") break;
            }
        } else if (i%(rate/4)==0 && i<6*(rate/4)) {
            int k=i/(rate/4);
            if (test=="reverse") k=5-k;
            e.noteOn(notes[k],velocities[k]/127.);
        }
        if (i==rate*7/4) {
            e.setSustainPedal(true);
            for (int n:notes) e.noteOff(n);
        }
        if (i==rate*9/4) e.setSustainPedal(false);
        auto x=e.process();
        auto y=output.process(x.left,x.right);
        float frame[4]{y[0],y[1],float(tap.left),float(tap.right)};
        f.write(reinterpret_cast<const char*>(frame),sizeof(frame));
        if (test=="dry") f.write(reinterpret_cast<const char*>(stems.data()),6*sizeof(float));
    }
    f.close();
    if (!f) throw std::runtime_error(path.string());
}

int main(int argc,char** argv) {
    if (argc!=3 && argc!=4) return 1;
    std::string id=argv[2], bank=id.substr(0,id.find('_'));
    std::ifstream f("plugin/assets/presets/sequential_"+bank+".syx",std::ios::binary);
    std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(f),{}};
    auto data=decodeP6SysexStream(bytes);
    if (!data.errors.empty()) return 2;
    fs::create_directories(argv[1]);
    for (auto& entry:data.entries) {
        auto& p=entry.patch;
        if (bank+"_"+std::to_string(p.bank*100+p.program)!=id) continue;
        for (int wheel:{0,1}) {
            for (std::string test:{"original","dry","half","center","solo","chord","reverse","late","repeat"}) {
                if (argc==4 && test!="original" && test!="repeat" && test!="chord" && test!="reverse") continue;
                render(p,wheel,test,fs::path(argv[1])/(id+"_"+std::to_string(wheel)+"_"+test+".raw"));
            }
        }
        return 0;
    }
    return 3;
}
