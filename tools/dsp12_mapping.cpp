#include "p6/P6Engine.h"
#include "p6/ProgramLayout.h"
#include "p6/SysexStream.h"
#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

using namespace p6;
static void check(bool ok) {
    if (!ok) throw std::runtime_error("DSP-12 mapping mismatch");
}

int main() {
    std::cout<<"id,lp,hp,lp_env,hp_env,filter_a,filter_d,filter_s,filter_r,amp_amount,amp_a,amp_d,amp_s,amp_r,volume,lfo_lp,lfo_hp,lfo_vca,poly_lp,poly_hp,fx_a,fx_b,fx_on\n";
    for (std::string name:{"factory","omom"}) {
        std::ifstream f("plugin/assets/presets/sequential_"+name+".syx",std::ios::binary);
        std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(f),{}};
        auto bank=decodeP6SysexStream(bytes);
        check(bank.errors.empty() && bank.entries.size()==(name=="factory"?500:270));
        for (auto& entry:bank.entries) {
            const auto& p=entry.patch;
            const auto& a=p.rawPayload;
            auto m=mapPatchToDSP(p,{});
            const auto& v=m.voice;
            const MapperCalibration c{};
            for (auto& parameter:serializedParameterLayout()) {
                bool found=false;
                for (auto& item:p.rawParameters) if(item.id==parameter.nrpn) {
                    check(item.raw==a[parameter.sysexOffset]);
                    found=true;
                }
                check(found);
            }
            check(v.lowPass.cutoffControl==a[19] && v.highPass.cutoffControl==a[23]);
            check(v.lowPass.envAmountOctaves==((a[29]-127)/127.)*c.filterEnvRangeOctaves);
            check(v.highPass.envAmountOctaves==((a[30]-127)/127.)*c.filterEnvRangeOctaves);
            check(v.ampEnvAmount==a[31]/127. && m.programVolume==a[27]/127.);
            check(v.ampSustain==a[40]/127. && v.filterSustain==a[39]/127.);
            check(v.lfo.lowPass==bool(a[67]) && v.lfo.highPass==bool(a[68]) && v.lfo.amp==bool(a[69]));
            check(v.ampAttack==mappedEnvelopeTime(67,a[36],c) && v.filterAttack==mappedEnvelopeTime(78,a[35],c));
            check(v.ampDecay==mappedEnvelopeTime(68,a[38],c) && v.filterDecay==mappedEnvelopeTime(79,a[37],c));
            check(v.ampRelease==mappedEnvelopeTime(70,a[42],c) && v.filterRelease==mappedEnvelopeTime(81,a[41],c));
            std::cout<<name<<'_'<<p.bank*100+p.program;
            for (int index:{19,23,29,30,35,37,39,41,31,36,38,40,42,27,67,68,69,82,83,44,45,46})
                std::cout<<','<<int(a[index]);
            std::cout<<'\n';
        }
    }
}
