// Offline Linux audit, with thread CPU timing independent of worker descheduling.
#include "p6/P6MidiRouter.h"
#include "p6/NrpnCodec.h"
#include "p6/P6PerformanceScheduler.h"
#include "p6/SysexStream.h"
#include "FactoryHeadroom.h"
#include "OutputStage.h"
#include <algorithm>
#include <cmath>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <vector>

using namespace p6;
namespace fs=std::filesystem;
constexpr int block=256;
long long nanos() {
    timespec t{};
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t)) throw std::runtime_error("CPU clock");
    return t.tv_sec*1000000000LL+t.tv_nsec;
}

void probe(P6PatchState p,const std::string& bank,int gesture,fs::path root,int factor,bool dry,const std::string& mode) {
    const bool held=mode=="held";
    const int frames=held ? 576000 : 144000;
    if(mode=="no_fx") applyRawNrpn(p,{135,0});
    const auto key=bank+"_"+std::to_string(p.bank*100+p.program)+"_"+std::to_string(gesture);
    auto mapped=mapPatchToDSP(p,{});
    P6Engine engine;
    engine.prepare(48000,factor);
    P6PerformanceScheduler s(engine);
    s.prepare(48000);
    s.loadPatch(p);
    if(mode=="no_filter") {
        VoiceDiagnostics v;
        v.bypassFilters=true;
        engine.setVoiceDiagnostics(v);
    }
    if(mode=="no_arp") s.setArpeggiatorEnabled(false);
    if(mode=="center") engine.setPanSpread(0.);
    if (dry) {
        if (mapped.distortion==0.) return;
        engine.setDistortion(0.);
    }
    P6MidiRouter router;
    auto send=[&](int a,int b,int c) {
        std::uint8_t bytes[]{std::uint8_t(a),std::uint8_t(b),std::uint8_t(c)};
        if (!router.process(bytes,p,s).consumed) throw std::runtime_error(key);
    };
    send(176,1,gesture*127);
    p6plugin::OutputStage stage;
    stage.prepare(48000,p6plugin::kNewMasterDb,p6plugin::factoryAttenuation(
        "sequential-"+bank,p.bank,p.program,p.name));
    stage.setProtection(true);
    constexpr int notes[]{48,52,55,60,64,67}, velocity[]{96,48,80,112,127,127};
    std::vector<float> x(2*frames);
    std::vector<double> cost;
    cost.reserve(frames/block);
    int invalid=0,over=0;
    for(int start=0;start<frames;start+=block) {
        const auto begin=nanos();
        for(int i=start;i<std::min(frames,start+block);++i) {
            if(held) {
                if(!i) send(144,48,127);
                if(i==480000) send(128,48,0);
            } else if(!gesture) {
                if(i%12000==0 && i<72000) send(144,notes[i/12000],velocity[i/12000]);
                if(i==84000) {
                    send(176,64,127);
                    for(int n:notes) send(128,n,0);
                }
                if(i==108000) send(176,64,0);
            } else {
                if(!i) send(144,48,127);
                if(i==48000) for(int n:notes) if(n!=48) send(144,n,127);
                if(i==72000) send(144,72,127);
                if(i==96000) {
                    for(int n:notes) send(128,n,0);
                    send(128,72,0);
                }
            }
            auto [l,r]=s.process();
            if(!std::isfinite(l)||!std::isfinite(r)) ++invalid;
            auto y=stage.process(l,r);
            x[2*i]=y[0];
            x[2*i+1]=y[1];
        }
        double pct=(nanos()-begin)*48000./(block*1.e7);
        if (start+block<=frames) { cost.push_back(pct); over+=pct>=100.; }
    }
    std::sort(cost.begin(),cost.end());
    std::ofstream file(root/(key+".raw"),std::ios::binary);
    file.write(reinterpret_cast<const char*>(x.data()),x.size()*sizeof(float));
    file.close();
    if(!file) throw std::runtime_error(key);
    auto m=stage.readings();
    std::cout<<key<<','<<std::quoted(p.name)<<','<<s.arpeggiatorEnabled()<<','<<mapped.distortion<<','
             <<invalid<<','<<std::max(m.prePeak[0],m.prePeak[1])<<','<<cost[cost.size()/2]<<','
             <<cost[cost.size()*95/100]<<','<<cost[cost.size()*99/100]<<','<<over<<std::endl;
}

int main(int argc,char** argv) {
    const bool dry=argc==4 && std::string(argv[3])=="dry";
    if(argc!=3 && !dry && argc!=5 && argc!=6) return 1;
    fs::create_directories(argv[1]);
    for(std::string bank:{"factory","omom"}) {
        std::ifstream f("plugin/assets/presets/sequential_"+bank+".syx",std::ios::binary);
        std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(f),{}};
        auto data=decodeP6SysexStream(bytes);
        if(!data.errors.empty()||data.entries.size()!=(bank=="factory"?500:270)) return 2;
        for(int i=std::stoi(argv[2]);i<int(data.entries.size());i+=(argc>=5?1:8)) {
            const auto& p=data.entries[i].patch;
            if(argc>=5 && bank+"_"+std::to_string(p.bank*100+p.program)!=argv[3]) continue;
            for(int g:{0,1}) probe(p,bank,g,argv[1],argc>=5?std::stoi(argv[4]):2,dry,argc==6?argv[5]:"");
        }
    }
}
