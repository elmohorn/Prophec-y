// Deterministic MIDI timing traces. All call counts use actual sample distances.
#include "p6/P6Clock.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <string>

using namespace p6;

int main() {
    std::cout<<"scenario,intervals,mean_bpm,sd_bpm,min_bpm,max_bpm,phase_error_cycles,steps,settled_after\n";
    for(std::string mode:{"clean","alternating","jitter","missing","pause","idle_f8","step","small_step","fast_edge","slow_edge"}) {
        P6Clock c;
        c.prepare(48000);
        c.setSyncMode(ClockSyncMode::MidiClock);
        c.setDivision(ClockDivision::Sixteenth);
        c.midiStart();
        c.midiTimingClock();
        int n=0,settle=0,offset=0,steps=0;
        double sum=0,sq=0,lo=1e9,hi=0,drift=0;
        unsigned seed=42;
        for(int i=0;i<400;++i) {
            const bool active=i>=16;
            int ideal=1000;
            if(mode=="fast_edge") ideal=480;
            if(mode=="slow_edge") ideal=4000;
            if(i>=96 && mode=="step") ideal=2000;
            if(i>=96 && mode=="small_step") ideal=960;
            int next=0;
            seed=1664525u*seed+1013904223u;
            if(active && i<399) {
                if(mode=="alternating") next=i%2 ? 24 : -24;
                if(mode=="jitter" || mode=="fast_edge" || mode=="slow_edge")
                    next=int((seed>>16)%97)-48;
            }
            int samples=ideal+next-offset;
            offset=next;
            if(mode=="missing" && i%48==24) samples*=2;
            if((mode=="pause" || mode=="idle_f8") && i==96) {
                c.midiStop();
                for(int t=0;t<24000;++t) {
                    if(mode=="idle_f8" && t%1000==0) c.midiTimingClock();
                    if(c.tick()) return 2;
                }
                c.midiContinue();
                c.midiTimingClock();
            }
            const double target=120000./ideal;
            for(int t=0;t<samples;++t) steps+=c.tick();
            if(active) drift+=(c.bpm()-target)*samples/(60.*48000.);
            c.midiTimingClock();
            if(!active) continue;
            const double bpm=c.bpm();
            if(i>=96 && std::abs(bpm-target)>.01) settle=i-96+2;
            sum+=bpm;
            sq+=bpm*bpm;
            lo=std::min(lo,bpm);
            hi=std::max(hi,bpm);
            ++n;
        }
        const double mean=sum/n;
        std::cout<<std::setprecision(9)<<mode<<','<<n<<','<<mean<<','
                 <<std::sqrt(std::max(0.,sq/n-mean*mean))<<','<<lo<<','<<hi<<','
                 <<drift<<','<<steps<<','<<(mode=="step"||mode=="small_step"?std::max(1,settle):0)<<'\n';
    }
}
