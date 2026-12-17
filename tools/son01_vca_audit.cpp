#include "son01_vca_profiles.h"
#include "p6/ADSREnvelope.h"
#include "p6/SysexStream.h"
#include <cmath>
#include <array>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <stdexcept>
#include <vector>
using namespace p6;

static void check(bool ok)
{
    if (!ok) throw std::runtime_error("VCA regression");
}

int main()
{
    using Stage=ADSREnvelope::Stage;
    std::ifstream bank("plugin/assets/presets/sequential_factory.syx",std::ios::binary);
    const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(bank),{}};
    const auto decoded=decodeP6SysexStream(bytes);
    check(decoded.errors.empty() && decoded.entries.size()==500);
    std::ofstream curves("calibration/son01/vca/curves.csv"), timings("calibration/son01/vca/timings.csv"),
                  impact("calibration/son01/vca/impact.csv");
    check(curves && timings && impact);
    curves<<"profile,raw,attack_s,decay_s,release_s\n"<<std::setprecision(10);
    timings<<"profile,rate,raw,attack_s,decay_s,release_minus60_s,release_s\n"<<std::setprecision(10);
    impact<<"profile,programs,changed,attack,decay,release,changed_excluding_full_sustain_decay\n";
    const MapperCalibration base{};
    for (std::string_view name:{"default","full","tail80","tail96"}) {
        std::array<double,3> last{};
        for (unsigned v=0;v<=127;++v) {
            auto c=base;
            son01::setProfile(c,name,v,v,v);
            const std::array<double,3> times{mappedEnvelopeTime(67,v,c),mappedEnvelopeTime(68,v,c),
                                             mappedEnvelopeTime(70,v,c)};
            curves<<name<<','<<v;
            for (unsigned k=0;k<3;++k) {
                check(times[k]>=last[k]);
                if ((name=="tail96" && v<=96) || (name=="tail80" && v<=80))
                    check(times[k]==mappedEnvelopeTime(67,v,base));
                if (name!="default" && v==127) check(times[k]==(k==2?14.:22.));
                curves<<','<<times[k];
            }
            curves<<'\n';
            last=times;
            for (auto filter:{78,79,81})
                check(mappedEnvelopeTime(filter,v,c)==mappedEnvelopeTime(filter,v,base));
            if (v!=0 && v!=32 && v!=64 && v!=80 && v!=96 && v!=104 && v!=112 && v!=120 && v!=127) continue;
            for (int rate:{44100,48000,96000}) {
                ADSREnvelope env;
                env.prepare(rate);
                env.setTimes(times[0],times[1],times[2]);
                auto duration=[&](Stage stage,double threshold=-1.) {
                    int n=0;
                    while(env.stage()==stage && env.value()>threshold) {
                        env.process();
                        check(++n<rate*30);
                    }
                    return double(n)/rate;
                };
                env.setSustain(0);
                env.noteOnFromZero();
                const auto attack=duration(Stage::Attack);
                const auto decay=duration(Stage::Decay);
                env.setSustain(1);
                env.noteOnFromZero();
                duration(Stage::Attack);
                env.noteOff();
                const auto audible=duration(Stage::Release,.001);
                const auto release=audible+duration(Stage::Release);
                check(env.isIdle() && audible>0 && std::abs(attack-times[0])<.002 &&
                      std::abs(decay-times[1])<.002 && std::abs(release-times[2])<.002);
                timings<<name<<','<<rate<<','<<v<<','<<attack<<','<<decay<<','<<audible<<','<<release<<'\n';
            }
        }
        int changed=0,attacks=0,decays=0,releases=0,exposed=0;
        for (const auto& entry:decoded.entries) {
            auto c=base;
            son01::apply(c,name,entry.patch);
            const auto x=mapPatchToDSP(entry.patch,base).voice;
            const auto y=mapPatchToDSP(entry.patch,c).voice;
            check(x.ampSustain==y.ampSustain && x.filterAttack==y.filterAttack &&
                  x.filterDecay==y.filterDecay && x.filterRelease==y.filterRelease &&
                  x.filterSustain==y.filterSustain);
            const bool a=x.ampAttack!=y.ampAttack,d=x.ampDecay!=y.ampDecay,r=x.ampRelease!=y.ampRelease;
            attacks+=a;decays+=d;releases+=r;
            changed+=a||d||r;
            exposed+=a||r||(d&&y.ampSustain<1.);
        }
        impact<<name<<",500,"<<changed<<','<<attacks<<','<<decays<<','<<releases<<','<<exposed<<'\n';
    }
}
