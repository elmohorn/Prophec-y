#include "p6/P6Engine.h"
#include "p6/SysexStream.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>

using namespace p6;

int main() {
    std::ifstream f("plugin/assets/presets/sequential_factory.syx", std::ios::binary);
    std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(f), {}};
    auto bank = decodeP6SysexStream(bytes);
    if (!bank.errors.empty() || bank.entries.size() != 500) return 2;
    std::cout << "program,mode,trial,step_2ms,peak_2ms,rms_2_20ms\n";
    for (auto& entry : bank.entries) {
        auto& p = entry.patch;
        if (!p.rawPayload[84] || p.rawPayload[86] < 3) continue;
        P6Engine engine;
        engine.prepare(48000, 2);
        engine.loadPatch(p, {});
        if (!engine.unisonEnabled() || engine.keyMode() < 3) return 3;
        engine.noteOn(48, .8);
        for (int k = 0; k < 8; ++k) {
            for (int i = 0; i < 48*(100+7*k); ++i) engine.process();
            auto [l0,r0] = engine.process();
            int note = engine.keyMode() == 3 ? 41 : 55;
            engine.noteOn(note, .8);
            double step=0, peak=0, sum=0;
            for (int i=0; i<960; ++i) {
                auto [l,r] = engine.process();
                if (!std::isfinite(l) || !std::isfinite(r)) return 4;
                if (i < 96) {
                    step = std::max({step,std::abs(l-l0),std::abs(r-r0)});
                    peak = std::max({peak,std::abs(l),std::abs(r)});
                } else sum += l*l+r*r;
                l0=l;
                r0=r;
            }
            engine.noteOff(note);
            std::cout << p.bank*100+p.program << ',' << int(engine.keyMode()) << ','
                      << k << ',' << step << ',' << peak << ',' << std::sqrt(sum/1728) << '\n';
        }
    }
}
