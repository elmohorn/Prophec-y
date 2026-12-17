// Diagnostic only: measure the actual amplitude envelope at maximum controls.
#include "p6/ADSREnvelope.h"
#include "p6/ParameterMapper.h"
#include <iostream>
#include <iomanip>
#include <stdexcept>

int main()
{
    using Env = p6::ADSREnvelope;
    const p6::MapperCalibration profile{};
    std::cout << "rate,attack_s,decay_to_zero_s,release_minus60_s,release_to_zero_s\n";
    for (const int rate : {44100,48000,96000}) {
        Env env;
        env.prepare(rate);
        env.setTimes(p6::mappedEnvelopeTime(67,127,profile),
                     p6::mappedEnvelopeTime(68,127,profile),
                     p6::mappedEnvelopeTime(70,127,profile));
        auto duration = [&](Env::Stage stage, double threshold=-1.0) {
            int n=0;
            while (env.stage()==stage && env.value()>threshold) {
                env.process();
                if (++n>rate*60) throw std::runtime_error("stage timeout");
            }
            return double(n)/rate;
        };
        env.setSustain(0);
        env.noteOnFromZero();
        const auto attack=duration(Env::Stage::Attack);
        const auto decay=duration(Env::Stage::Decay);
        env.setSustain(1);
        env.noteOnFromZero();
        duration(Env::Stage::Attack);
        env.noteOff();
        const auto audible=duration(Env::Stage::Release,0.001);
        const auto release=audible+duration(Env::Stage::Release);
        if (attack<=0 || decay<=0 || audible<=0 || !env.isIdle()) return 1;
        std::cout << std::fixed << std::setprecision(6) << rate << ',' << attack << ','
                  << decay << ',' << audible << ',' << release << '\n';
    }
}
