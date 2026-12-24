// Linux: redirect stdout to a binary file and compare builds with cmp.
#include "p6/PolyBLEPOscillator.h"
#include <iostream>
#include <random>

int main()
{
    std::mt19937 rnd(71);
    auto unit = [&]() { return rnd() / 4294967296.; };
    using Mode = p6::HardSyncCorrectionMode;
    for (double rate : {44100., 96000., 768000.}) {
        p6::PolyBLEPOscillator osc;
        osc.prepare(rate);
        for (int i = 0; i < 1000000; ++i) {
            if (i % 997 == 0) osc.reset(i % 2 ? 0. : unit());
            if (i % 379 == 0)
                osc.setHardSyncCorrectionMode(i % 2 ? Mode::StepAndSlope : Mode::LegacyStepOnly);
            if (i % 79 == 0) osc.setSyncResetPhase(unit());
            osc.setFrequency(i % 7 ? unit() * 24000 : rate / 16);
            osc.setShape(i % 3 ? unit() : (i % 2 ? .5 : 0.));
            osc.setPulseWidth(unit());
            const auto x = osc.process(i % 17 == 0 ? std::optional<double>(unit()) : std::nullopt);
            std::cout.write(reinterpret_cast<const char*>(&x), sizeof x);
        }
    }
    return std::cout ? 0 : 1;
}
