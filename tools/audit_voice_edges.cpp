// Compare a held chord against matched MIDI/control changes at several phases.
#include "OutputStage.h"
#include "p6/P6Engine.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace
{
void setup(p6::P6Engine &engine, int rate, bool velocity, bool freeVoice, bool pedal, bool rising)
{
    engine.prepare(rate, 2);
    p6::VoiceParams patch;
    patch.osc1.shape = 0;
    patch.osc2.level = 0;
    patch.lowPass.cutoffControl = 92;
    patch.ampVelocity = velocity;
    patch.ampSustain = 1;
    engine.setVoiceParams(patch);
    for (int note : {45, 49, 52, 57, 61, 64})
        if (note != 64 || !freeVoice)
            engine.noteOn(note, rising ? .1 : 1.);
    if (pedal)
    {
        engine.setSustainPedal(true);
        engine.noteOff(45);
    }
}

void measure(int rate, int phase, std::string_view action)
{
    p6::P6Engine changed, control;
    for (auto *engine : {&changed, &control})
        setup(*engine, rate, action != "velocity_off", action == "free", action == "pedal",
              action == "rising");
    const double gain = std::pow(10., p6plugin::kNewMasterDb / 20.);
    double last = 0, lastDiff = 0, usual = 0, jump = 0, residual = 0;
    int at = 0;
    const int warmup = rate / 8 + static_cast<int>(std::round(phase * rate / (8. * 110.)));
    for (int i = -warmup; i < rate / 50; ++i)
    {
        if (i == 0)
        {
            if (action == "cc7")
                changed.setMidiVolume(0);
            else if (action == "program")
                changed.setProgramVolume(0);
            else
                changed.noteOn(69, (action == "equal" || action == "rising") ? 1. : .1);
        }
        const double y = changed.process().left * gain;
        const double diff = y - control.process().left * gain;
        if (!std::isfinite(diff) || (i < 0 && diff != 0))
            throw std::runtime_error("Invalid control");
        if (i < 0 && i >= -rate / 50)
            usual = std::max(usual, std::abs(y - last));
        if (i >= 0)
        {
            jump = std::max(jump, std::abs(y - last));
            if (std::abs(diff - lastDiff) > residual)
            {
                residual = std::abs(diff - lastDiff);
                at = i;
            }
        }
        last = y;
        lastDiff = diff;
    }
    std::cout << rate << ',' << phase << ',' << action << ',' << usual << ',' << jump << ',' << residual
              << ',' << at << '\n';
}
} // namespace

int main()
{
    std::cout << "rate,phase,action,prior_step,step,residual_step,at_sample\n";
    for (int rate : {44100, 48000, 96000})
        for (int phase = 0; phase < 8; ++phase)
            for (auto action :
                 {"free", "steal", "equal", "velocity_off", "pedal", "cc7", "program", "rising"})
                measure(rate, phase, action);
}
