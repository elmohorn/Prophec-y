// Continuous stress run. Keep one engine, scheduler and output stage per patch.
#include "p6/P6MidiRouter.h"
#include "p6/P6PerformanceScheduler.h"
#include "p6/SysexStream.h"
#include "FactoryHeadroom.h"
#include "OutputStage.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <vector>

using namespace p6;
namespace fs = std::filesystem;
int main(int argc, char** argv) {
    if (argc != 5) return 1;
    const fs::path root = argv[1];
    const std::string bank = argv[2];
    const int id = std::stoi(argv[3]);
    const int factor = std::stoi(argv[4]);
    fs::create_directories(root);
    std::ifstream file("plugin/assets/presets/sequential_"+bank+".syx",std::ios::binary);
    std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(file),{}};
    auto data = decodeP6SysexStream(bytes);
    if (!data.errors.empty()) return 2;
    auto p = data.entries.at(id).patch;
    if (p.bank*100+p.program != id) return 3;
    const auto key = bank+"_"+std::to_string(id);
    std::ofstream events(root/(key+".csv"));
    events << "frame,event,note,value,active,sustained\n";
    P6Engine engine;
    engine.prepare(48000,factor);
    P6PerformanceScheduler scheduler(engine);
    scheduler.prepare(48000);
    scheduler.loadPatch(p);
    P6MidiRouter router;
    p6plugin::OutputStage stage;
    stage.prepare(48000,p6plugin::kNewMasterDb,p6plugin::factoryAttenuation(
        "sequential-"+bank,p.bank,p.program,p.name));
    stage.setProtection(true);
    constexpr int frames = 12*48000;
    std::vector<float> out(2*frames);
    for (int i=0; i<frames; ++i) {
        auto log = [&](const char* type,int n,int v) {
            events << i << ',' << type << ',' << n << ',' << v << ','
                   << engine.activeVoiceCount() << ',' << engine.sustainedVoiceCount() << '\n';
        };
        auto send = [&](int a,int b,int c) {
            log(a==144?"on":a==128?"off":b==64?"pedal":"wheel",b,c);
            std::uint8_t msg[]{std::uint8_t(a),std::uint8_t(b),std::uint8_t(c)};
            if (!router.process(msg,p,scheduler).consumed) throw std::runtime_error(key);
        };
        const int section=i/120000, t=i%120000;
        if (section < 4) {
            if (!t) send(176,1,section<2?0:127);
            if (section%2==0) {
                // Repeated short notes and isolated releases.
                int n=48+(t/15000)%4;
                if (t%15000==0) send(144,n,t/15000%2?127:40);
                if (t%15000==6000) send(128,n,0);
            } else {
                // Six keys, seventh, pedal, then overlapping chord changes.
                constexpr int chord[]{48,52,55,60,64,67};
                if (!t) for (int n:chord) send(144,n,108);
                if (t==16001) send(144,72,127);
                if (t==24000) send(176,64,127);
                if (t==31001) {
                    for (int n:chord) send(128,n,0);
                    send(128,72,0);
                }
                if (t>=36000 && t<108000) {
                    int j=(t-36000)/9000;
                    for (int n:chord) {
                        if ((t-36000)%9000==0) send(144,n+j%3,j%2?32:127);
                        if ((t-36000)%9000==7103) send(128,n+j%3,0);
                    }
                }
                if (t==109013) send(176,64,0);
            }
        }
        const auto before=engine.activeVoiceCount();
        auto [l,r]=scheduler.process();
        if (engine.activeVoiceCount()<before) log("idle",0,int(before-engine.activeVoiceCount()));
        if (!std::isfinite(l)||!std::isfinite(r)) return 4;
        auto y=stage.process(l,r);
        out[2*i]=y[0];
        out[2*i+1]=y[1];
    }
    std::ofstream raw(root/(key+".raw"),std::ios::binary);
    raw.write(reinterpret_cast<const char*>(out.data()),out.size()*sizeof(float));
    return raw && events ? 0 : 5;
}
