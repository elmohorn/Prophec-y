// Serial Linux core benchmark. No event tracing or file I/O inside a timed block.
#include "dsp25_events.h"
#include "p6/P6MidiRouter.h"
#include "p6/P6PerformanceScheduler.h"
#include "p6/SysexStream.h"
#include "FactoryHeadroom.h"
#include "OutputStage.h"
#include <cmath>
#include <ctime>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <xmmintrin.h>

using namespace p6;

long long ns(clockid_t id) {
    timespec t{};
    if(clock_gettime(id,&t)) throw std::runtime_error("clock_gettime");
    return t.tv_sec*1000000000LL+t.tv_nsec;
}

void run(std::string bank,P6PatchState p,int rate,int block,int factor,int pass) {
    P6Engine engine;
    engine.prepare(rate,factor);
    P6PerformanceScheduler scheduler(engine);
    scheduler.prepare(rate);
    scheduler.loadPatch(p);
    P6MidiRouter router;
    p6plugin::OutputStage stage;
    stage.prepare(rate,p6plugin::kNewMasterDb,p6plugin::factoryAttenuation(
        "sequential-"+bank,p.bank,p.program,p.name));
    stage.setProtection(true);
    const auto events=dsp25::score(rate);
    const int frames=9*rate/4;
    std::vector<float> audio(2*frames);
    struct Sample {int frame; bool midi; long long cpu,wall;};
    std::vector<Sample> samples;
    samples.reserve(frames/block+1);
    size_t next=0;
    for(int i=0;i<frames;i+=block) {
        const int end=std::min(frames,i+block);
        const auto first=next;
        const auto wall=ns(CLOCK_MONOTONIC);
        const auto cpu=ns(CLOCK_THREAD_CPUTIME_ID);
        stage.beginBlock();
        for(int j=i;j<end;++j) {
            while(next<events.size() && events[next].frame==j) {
                const auto e=events[next++];
                std::uint8_t msg[]{std::uint8_t(e.status),std::uint8_t(e.number),std::uint8_t(e.value)};
                if(!router.process(msg,p,scheduler).consumed) throw std::runtime_error("MIDI");
            }
            auto x=scheduler.process();
            auto y=stage.process(x.left,x.right);
            audio[2*j]=y[0];
            audio[2*j+1]=y[1];
        }
        const auto elapsed=ns(CLOCK_THREAD_CPUTIME_ID)-cpu;
        const auto duration=ns(CLOCK_MONOTONIC)-wall;
        if(i>=rate/4 && end-i==block) samples.push_back({i,next!=first,elapsed,duration});
    }
    if(next!=events.size()) throw std::runtime_error("missed MIDI");
    double power=0;
    for(double x:audio) power+=x*x;
    if(!std::isfinite(power)||power==0) throw std::runtime_error("audio");
    for(auto s:samples)
        std::cout<<bank<<'_'<<p.bank*100+p.program<<','<<rate<<','<<block<<','<<factor<<','
                 <<pass<<','<<s.frame<<','<<s.midi<<','<<s.cpu<<','<<s.wall<<','<<power<<'\n';
}

int main() {
    _mm_setcsr(_mm_getcsr() | 0x8040); // FTZ/DAZ as in the plugin
    std::vector<std::pair<std::string,P6PatchState>> patches;
    for(std::string bank:{"factory","omom"}) {
        std::ifstream f("plugin/assets/presets/sequential_"+bank+".syx",std::ios::binary);
        std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(f),{}};
        auto data=decodeP6SysexStream(bytes);
        if(!data.errors.empty()) return 2;
        for(int id:bank=="factory"?std::vector<int>{215,440}:std::vector<int>{14,117})
            patches.emplace_back(bank,data.entries.at(id).patch);
    }
    std::cout<<"patch,rate,block,factor,pass,frame,midi,cpu,wall,power\n";
    for(int pass:{1,2}) {
        std::vector<int> factors{2,1,4,8};
        if(pass==2) std::reverse(factors.begin(),factors.end());
        for(int factor:factors) for(int rate:{48000,96000}) for(int block:{64,128,256}) {
            if(factor!=2 && block!=64) continue;
            for(auto& [bank,p]:patches) run(bank,p,rate,block,factor,pass);
        }
    }
}
