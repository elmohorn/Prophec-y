#include "p6/P6Voice.h"
#include <cmath>
#include <iostream>

int main()
{
    for (int factor : {1, 2, 4, 8}) {
        p6::P6Voice candidate, reference;
        p6::VoiceParams patch;
        patch.ampRelease = .002;
        patch.filterRelease = .004;
        patch.lowPass.cutoffControl = 96;
        patch.lowPass.resonance = .92;
        patch.sync = true;
        patch.osc2.semitones = 17;
        patch.noiseLevel = .12;
        patch.subLevel = .25;
        patch.aftertouch.amount = .6;
        patch.aftertouch.amp = true;
        patch.lfo.pulseWidth = patch.lfo.osc2Freq = patch.lfo.lowPass = true;
        for (auto* voice : {&candidate, &reference}) voice->prepare(48000, 71, factor);
        candidate.setParams(patch);
        // Force the full path with an unrouted source. It changes only the
        // polyModSource diagnostic, since all destination depths are zero.
        auto full = patch;
        full.polyMod.osc2Amount = .5;
        reference.setParams(full);
        int audible = 0;
        for (int i = 0; i < 16000; ++i) {
            const double lfo = std::sin(.013 * i);
            for (auto* voice : {&candidate, &reference}) {
                if (i == 2000 || i == 7500 || i == 12000) voice->noteOn(56, .8);
                if (i == 3800) voice->noteOff();
                if (i == 8200) voice->silence();
                if (i == 5300) voice->setPitchBendSemitones(-1.5);
                voice->setAnalogOffsets({lfo, -lfo, .2*lfo, 1.1, .3});
            }
            if (i == 11500) {
                patch.slopDepthCents = 15;
                patch.polyMod.osc2Amount = .4;
                patch.polyMod.osc1FreqAmount = .15;
                candidate.setParams(patch);
                reference.setParams(patch);
            }
            const auto a = candidate.process(lfo, .5);
            const auto b = reference.process(lfo, .5);
            if (a.dry != b.dry || a.lowPass != b.lowPass || a.highPass != b.highPass ||
                a.osc2 != b.osc2 || a.preFilter != b.preFilter || a.slop1Cents != b.slop1Cents ||
                a.slop2Cents != b.slop2Cents || candidate.active() != reference.active()) {
                std::cerr << "Idle path mismatch at " << factor << "x, sample " << i << '\n';
                return 1;
            }
            if (i > 12000 && std::abs(a.dry) > 1.e-8) ++audible;
        }
        if (!audible) return 2;
    }
}
