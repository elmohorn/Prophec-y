#include "p6/CandidateFilters.h"
#include "p6/ParameterMapper.h"
#include "p6/NrpnCodec.h"
#include "p6/SysexStream.h"
#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>
#include <numbers>
#include <stdexcept>
#include <vector>
using namespace p6;

static void check(bool ok) {
    if (!ok) throw std::runtime_error("ladder regression");
}

// Coherent fundamental after settling. Only used below self-oscillation.
static double gain(int sr, int fc, int hz, double r, double amplitude) {
    CandidateLowPass4Pole lp;
    lp.prepare(sr);
    lp.start(r);
    double c=0,s=0;
    const int n=sr/5;
    for (int i=0;i<2*n;++i) {
        double phase=2*std::numbers::pi*hz*i/sr;
        double y=lp.process(amplitude*std::sin(phase),fc,r,1);
        if (i>=n) {
            c+=y*std::cos(phase);
            s+=y*std::sin(phase);
        }
    }
    double db=20*std::log10(2*std::hypot(c,s)/(n*amplitude));
    check(std::isfinite(db));
    return db;
}

static double silent(int sr,int fc,double r) {
    CandidateLowPass4Pole lp;
    lp.prepare(sr);
    lp.start(r);
    double sum=0;
    for (int i=0;i<sr;++i) {
        double y=lp.process(0,fc,r,1);
        if (i>=sr*3/4) sum+=y*y;
    }
    check(std::isfinite(sum));
    return std::sqrt(4*sum/sr);
}

int main() {
    std::ifstream bank("plugin/assets/presets/sequential_factory.syx",std::ios::binary);
    std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(bank),{}};
    auto decoded=decodeP6SysexStream(bytes);
    check(decoded.errors.empty() && decoded.entries.size()==500);
    std::cout<<"profile,raw,internal_hz,cutoff_hz,resonance,silent_rms,bass_db,bass_hot_db,peak_grid_hz,peak_db,hot_at_peak_db\n";
    for (bool ref:{false,true}) {
        auto cal=ref ? referenceACandidateV09() : MapperCalibration{};
        auto name=ref ? "A09":"default";
        auto patch=decoded.entries.front().patch;
        auto mapped=[&](std::uint16_t raw){
            applyRawNrpn(patch,{46,raw});
            return mapPatchToDSP(patch,cal).voice.lowPass.resonance;
        };
        int first=256;
        for(int raw=0;raw<=255;++raw) {
            if (silent(96000,1000,mapped(raw))>1e-4) {
                first=raw;
                break;
            }
        }
        check(first==(ref ? 236 : 222));
        int count=0;
        for(auto& e:decoded.entries) count+=e.patch.rawPayload[20]>=first;
        std::cerr<<name<<" onset "<<first<<" factory "<<count<<"/500\n";
        for (int sr:{44100,96000,192000})
        for (int fc:{250,1000,4000})
        for (int raw:{0,64,128,178,192,208,220,first-1,first,240,255}) {
            double r=mapped(raw), rms=silent(sr,fc,r);
            check((raw>=first)==(rms>1e-4));
            std::cout<<name<<','<<raw<<','<<sr<<','<<fc<<','<<r<<','<<rms<<',';
            if (raw>=first) {std::cout<<",,,,\n"; continue;}
            double bass=gain(sr,fc,50,r,.001);
            std::cout<<bass<<','<<gain(sr,fc,50,r,1)<<',';
            if (sr==96000 && fc==1000) {
                double peak=bass;
                int best=50;
                for (int hz=75;hz<=1500;hz+=25) {
                    double db=gain(sr,fc,hz,r,.001);
                    if(db>peak) { peak=db; best=hz; }
                }
                std::cout<<best<<','<<peak<<','<<gain(sr,fc,best,r,1);
            } else std::cout<<",,";
            std::cout<<'\n';
        }
    }
}
