#include "p6/P6Engine.h"
#include "p6/SysexStream.h"
#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string_view>
#include <vector>

using namespace p6;
constexpr int ms=48, duration=3000*ms;
struct Frame { StereoSample pre, post; int mask; };
using Trace=std::vector<Frame>;

Trace render(const P6PatchState& p, bool alternate, std::string_view test, int gate) {
    MapperCalibration c;
    if (alternate) {
        const auto ref=referenceACandidateV09();
        c.lowPassResonanceScale=ref.lowPassResonanceScale;
        c.lowPassFullResonanceRange=ref.lowPassFullResonanceRange;
    }
    P6Engine e;
    e.prepare(48000,2);
    e.loadPatch(p,c);
    auto v=mapPatchToDSP(p,c).voice;
    if(test=="edge") v.lowPass.resonance=(alternate?221.:222.)/255.;
    if(test=="noLPenv") v.lowPass.envAmountOctaves=0;
    if(test=="fastVCA") v.ampAttack=.0005;
    if(test=="noMix") v.osc1.level=v.osc2.level=v.subLevel=v.noiseLevel=0;
    if(test=="edge" || test=="noLPenv" || test=="fastVCA" || test=="noMix") e.setVoiceParams(v);
    if(test=="bypass") {
        VoiceDiagnostics d;
        d.bypassFilters=true;
        e.setVoiceDiagnostics(d);
    }
    StereoSample tap{};
    e.setCharacterInsert(&tap,[](void* ctx,StereoSample x) noexcept {
        *static_cast<StereoSample*>(ctx)=x;
        return x;
    },true);
    Trace data(duration);
    int mask=0;
    for(int i=0;i<duration;++i) {
        int period=500*ms;
        if(i<(test=="repeat"?4:1)*period && i%period==0) {
            e.noteOn(72,96./127);
            mask=0;
            for(int j=0;j<6;++j) if(e.analogVoiceActive(j)) mask|=1<<j;
        }
        if(test=="repeat" ? i<4*period && i%period==gate*ms : i==gate*ms) e.noteOff(72);
        auto out=e.process();
        data[i]={tap,out,mask};
    }
    return data;
}
double rms(const Trace& t,int lo,int hi,bool post) {
    double energy=0;
    for(int i=lo*ms;i<hi*ms;++i) {
        auto x=post?t[i].post:t[i].pre;
        energy+=x.left*x.left+x.right*x.right;
    }
    if(!std::isfinite(energy)) throw std::runtime_error("nonfinite");
    return 10*std::log10(std::max(1e-24,energy/(2*ms*(hi-lo))));
}
int main(int argc, char** argv) {
    const bool control=argc==2 && std::string_view(argv[1])=="--no-seed-control";
    std::ifstream f("plugin/assets/presets/sequential_factory.syx",std::ios::binary);
    std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(f),{}};
    auto bank=decodeP6SysexStream(bytes);
    if(!bank.errors.empty() || bank.entries.size()!=500) return 1;
    std::cout<<"program,test,gate_ms,start_ms,end_ms,active_mask_at_onset,pre_A,pre_B,pre_delta,post_A,post_B,post_delta\n";
    int count=0;
    for(auto& entry:bank.entries) {
        const auto& p=entry.patch;
        int id=p.bank*100+p.program;
        if(id!=458 && id!=300) continue;
        ++count;
        auto v=mapPatchToDSP(p,{}).voice;
        std::cerr<<id<<" amp A/R "<<v.ampAttack<<" "<<v.ampRelease<<" filter A/R "<<v.filterAttack<<" "<<v.filterRelease
                 <<" depth "<<v.lowPass.envAmountOctaves<<" mix "<<v.osc1.level<<" "<<v.osc2.level<<" "<<v.subLevel<<" "<<v.noiseLevel<<"\n";
        for(std::string_view test:{"repeat","single","noLPenv","fastVCA","noMix","bypass","edge"}) {
            for(int gate:{150,300,600,1200}) {
                if(test!="single" && gate!=150) continue;
                auto a=render(p,false,test,gate), b=render(p,true,test,gate);
                auto report=[&](int lo,int hi) {
                    std::cout<<id<<','<<test<<','<<gate<<','<<lo<<','<<hi<<','<<a[lo*ms].mask;
                    for(bool post:{false,true}) {
                        double x=rms(a,lo,hi,post),y=rms(b,lo,hi,post);
                        if(control && test=="noMix" && (x!=-240 || y!=-240)) throw std::runtime_error("seed control mismatch");
                        if(test=="bypass" && x!=y) throw std::runtime_error("bypass mismatch");
                        if(!control && test=="repeat" && post && lo==0 && hi==3000 &&
                           std::abs(y-x-(id==458?-17.936059:-13.687949))>.001)
                            throw std::runtime_error("baseline mismatch");
                        std::cout<<','<<x<<','<<y<<','<<y-x;
                    }
                    std::cout<<'\n';
                };
                report(0,3000);
                if(test=="repeat") {
                    for(int i=0;i<2000;i+=500) {
                        report(i,i+150);
                        report(i+150,i+500);
                    }
                    report(2000,3000);
                } else {
                    report(0,gate);
                    report(gate,3000);
                }
            }
        }
    }
    return count==2?0:2;
}
