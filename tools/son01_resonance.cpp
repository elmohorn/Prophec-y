#include "p6/P6Engine.h"
#include "p6/NrpnCodec.h"
#include "p6/SysexStream.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <vector>
using namespace p6;
constexpr int sr=48000;
int note=36;
std::vector<StereoSample> render(const P6PatchState& p, const MapperCalibration& c, bool hold){
    P6Engine e;
    e.prepare(sr,2);
    e.loadPatch(p,c);
    const int n=sr*(hold?9:3);
    std::vector<StereoSample> v(n);
    for(int i=0;i<n;++i) {
        if (hold) {
            if(i==0)e.noteOn(note,96./127);
            if(i==8*sr)e.noteOff(note);
        } else {
            if(i<2*sr&&i%(sr/2)==0)e.noteOn(note,96./127);
            if(i<2*sr&&i%(sr/2)==sr*3/20)e.noteOff(note);
        }
        v[i]=e.process();
        if(!std::isfinite(v[i].left)||!std::isfinite(v[i].right))throw std::runtime_error("nonfinite");
    }
    return v;
}
void row(int program,const std::string& name,int res,int cut,bool hold,const char* window,const std::vector<StereoSample>& a,const std::vector<StereoSample>& b,int start,int end){
    double sa=0,sb=0,sd=0,pa=0,pb=0;
    for(int i=start;i<end;++i) for(auto [x,y]:{std::pair{a[i].left,b[i].left},std::pair{a[i].right,b[i].right}}){
        sa+=x*x;sb+=y*y;sd+=(x-y)*(x-y);pa=std::max(pa,std::abs(x));pb=std::max(pb,std::abs(y));
    }
    const int n=2*(end-start);
    auto db=[](double x){return 10*std::log10(std::max(x,1e-24));};
    std::cout<<program<<','<<std::quoted(name)<<','<<res<<','<<cut<<','<<(hold?"hold":"short")<<','<<window<<','<<db(sa/n)<<','<<db(sb/n)<<','<<db(sb/n)-db(sa/n)<<','<<db(sd/n)<<','<<db(pa*pa)<<','<<db(pb*pb)<<'\n';
}
int main(int argc,char** argv){
    if (argc!=2) return 5;
    note=std::stoi(argv[1]);
    if (note<0 || note>127) return 5;
    std::ifstream f("plugin/assets/presets/sequential_factory.syx",std::ios::binary);
    std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(f),{}};
    const auto bank=decodeP6SysexStream(bytes);
    if(!bank.errors.empty()||bank.entries.size()!=500)return 1;
    MapperCalibration a,b;
    const auto ref=referenceACandidateV09();
    b.lowPassResonanceScale=ref.lowPassResonanceScale;
    b.lowPassFullResonanceRange=ref.lowPassFullResonanceRange;
    std::cout<<std::setprecision(8)<<"program,name,res_raw,cut_raw,phrase,window,rms_A_dbfs,rms_B_dbfs,delta_B_A_db,residual_dbfs,peak_A_dbfs,peak_B_dbfs\n";
    int count=0;
    for(const auto& entry:bank.entries){
        const auto& p=entry.patch;
        const int res=p.rawPayload[20],cut=p.rawPayload[19];
        if(res<222 || res>235)continue;
        const int program=p.bank*100+p.program;
        ++count;
        for(bool hold:{true,false}){
            const auto x=render(p,a,hold),y=render(p,b,hold);
            if(hold) {
                row(program,p.name,res,cut,hold,"0.75-1s",x,y,sr*3/4,sr);
                row(program,p.name,res,cut,hold,"7.75-8s",x,y,sr*31/4,8*sr);
                row(program,p.name,res,cut,hold,"0-9s",x,y,0,9*sr);
            } else row(program,p.name,res,cut,hold,"0-3s",x,y,0,3*sr);
        }
    }
    // Null control uses forced raw zero, where the two laws are identical.
    auto p=bank.entries.front().patch;
    applyRawNrpn(p,{46,0});
    if(mapPatchToDSP(p,a).voice.lowPass.resonance!=mapPatchToDSP(p,b).voice.lowPass.resonance)return 2;
    const auto x=render(p,a,false),y=render(p,b,false);
    for(size_t i=0;i<x.size();++i)if(x[i].left!=y[i].left||x[i].right!=y[i].right)return 3;
    return count==21?0:4;
}
