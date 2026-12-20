#include "p6/P6Engine.h"
#include "p6/SysexStream.h"
#include "OutputStage.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <vector>

using namespace p6;
namespace fs=std::filesystem;
int bypass=0;
struct Stats {
    double n{},mix{},hp{},lp{},vca{},cross{},low{},high{},env{};
} stats;
double sq(double x) { return x*x; }
double db(double x) { return 10*std::log10(std::max(1.e-18,x)); }

void observe(const p6::VoiceSample& x, double gain) {
    ++stats.n;
    stats.mix+=sq(x.preFilter);
    stats.hp+=sq(x.highPass);
    stats.lp+=sq(x.lowPass);
    stats.vca+=sq(x.dry);
    stats.cross+=x.highPassCutoffHz>x.lowPassCutoffHz;
    stats.low+=std::log(x.lowPassCutoffHz);
    stats.high+=std::log(x.highPassCutoffHz);
    stats.env+=gain*gain;
}

void render(const P6PatchState& p,const std::string& key,int wheel,int test,fs::path root) {
    constexpr int notes[]{48,52,55,60,64,67};
    constexpr int velocities[]{96,48,80,112,127,127};
    constexpr const char* labels[]{"stock","no_hp","no_lp","no_filters","no_filter_env","no_lfo","no_poly","open_vca","full_volume","held","hp_curve"};
    P6Engine e;
    e.prepare(48000,2);
    MapperCalibration cal;
    if (test==10) {
        const auto alt=referenceACandidateV09();
        cal.highPassFilterBaseHz=alt.highPassFilterBaseHz;
        cal.highPassFilterSemitonesPerRaw=alt.highPassFilterSemitonesPerRaw;
        cal.highPassFilterCurveExponent=alt.highPassFilterCurveExponent;
        cal.highPassFilterTopHz=alt.highPassFilterTopHz;
    }
    e.loadPatch(p,cal);
    e.setModWheel(wheel);
    const auto m=mapPatchToDSP(p,{});
    auto voice=m.voice;
    if (test==4) voice.lowPass.envAmountOctaves=voice.highPass.envAmountOctaves=0.;
    if (test==5) voice.lfo={};
    if (test==6) voice.polyMod={};
    if (test>=4 && test<=6) e.setVoiceParams(voice);
    if (test==8) e.setProgramVolume(1.);
    bypass=test;
    stats={};
    StereoSample tap{};
    e.setCharacterInsert(&tap,[](void* ptr,StereoSample x) noexcept {
        *static_cast<StereoSample*>(ptr)=x;
        return x;
    },true);
    p6plugin::OutputStage output;
    output.prepare(48000,p6plugin::kNewMasterDb);
    output.setProtection(true);
    double pre=0,post=0,peak=0;
    const int frames=test==9 ? 384000 : 144000;
    std::ofstream file;
    if (!test || test>=9) file.open(root/(key+"_"+std::to_string(wheel)+"_"+labels[test]+".raw"),std::ios::binary);
    for(int i=0;i<frames;++i) {
        if (test==9) {
            if (i==0) for(int n:notes) e.noteOn(n,1.);
            if (i==288000) for(int n:notes) e.noteOff(n);
        } else {
            if (i%12000==0 && i<72000) e.noteOn(notes[i/12000],velocities[i/12000]/127.);
            if (i==84000) {
                e.setSustainPedal(true);
                for(int n:notes) e.noteOff(n);
            }
            if (i==108000) e.setSustainPedal(false);
        }
        auto x=e.process();
        if (!std::isfinite(x.left)||!std::isfinite(x.right)) throw std::runtime_error(key);
        auto y=output.process(x.left,x.right);
        pre+=(sq(tap.left)+sq(tap.right))*.5;
        post+=(sq(y[0])+sq(y[1]))*.5;
        peak=std::max({peak,sq(y[0]),sq(y[1])});
        if (file.is_open()) file.write(reinterpret_cast<const char*>(y.data()),2*sizeof(float));
    }
    if (file.is_open()) { file.close(); if(!file) throw std::runtime_error(key); }
    if (!stats.n) return;
    double n=stats.n;
    std::cout<<key<<','<<wheel<<','<<labels[test]<<','<<db(stats.mix/n)<<','<<db(stats.hp/n)
             <<','<<db(stats.lp/n)<<','<<db(stats.vca/n)<<','<<db(stats.env/n)
             <<','<<std::exp(stats.high/n)<<','<<std::exp(stats.low/n)<<','<<100*stats.cross/n
             <<','<<db(pre/frames)+p6plugin::kNewMasterDb<<','<<db(post/frames)<<','<<db(peak)<<'\n';
}

int main(int argc,char** argv) {
    if (argc!=3 && argc!=4) return 1;
    std::string key=argv[2],bank=key.substr(0,key.find('_'));
    std::ifstream f("plugin/assets/presets/sequential_"+bank+".syx",std::ios::binary);
    std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(f),{}};
    auto data=decodeP6SysexStream(bytes);
    if(!data.errors.empty()) return 2;
    for(auto& entry:data.entries) {
        auto& p=entry.patch;
        if(bank+"_"+std::to_string(p.bank*100+p.program)!=key) continue;
        for(int wheel:{0,1}) for(int test=0;test<=10;++test) {
            if (argc==4 && test>0 && test<9) continue;
            render(p,key,wheel,test,argv[1]);
        }
        return 0;
    }
    return 3;
}
