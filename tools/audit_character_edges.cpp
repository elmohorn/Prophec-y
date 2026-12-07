// Isolate insert delay and switching transients from oscillator attacks.
#include "CharacterFx.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <numbers>
#include <stdexcept>
#include <vector>

namespace
{
using namespace p6plugin;

double sample(CharacterFx &fx, double input)
{
    fx.advanceRoute();
    const auto out = fx.process({input, input});
    const double value = fx.routeGain() * out.left;
    if (!std::isfinite(value))
        throw std::runtime_error("Nonfinite sample");
    return value;
}

void impulse(int rate, int type, bool bypass)
{
    CharacterState state;
    applyFactoryCharacterVoicings(state);
    state.type = type;
    state.bypass = bypass;
    CharacterFx plus, minus;
    for (auto *fx : {&plus, &minus})
    {
        fx->prepare(rate);
        fx->setState(state);
        for (int i = 0; i < rate / 10; ++i)
            sample(*fx, 0);
    }
    int first = -1, peakAt = -1;
    double peak = 0;
    for (int i = 0; i < rate / 10; ++i)
    {
        const double x = i == 0 ? .1 : 0.;
        const double y = std::abs((sample(plus, x) - sample(minus, -x)) * .5);
        if (first < 0 && y > 1.e-7)
            first = i;
        if (y > peak)
        {
            peak = y;
            peakAt = i;
        }
    }
    std::cout << "IMPULSE," << rate << ',' << type << ',' << bypass << ',' << plus.latency() << ','
              << first << ',' << peakAt << ',' << peak << '\n';
}

void change(CharacterState &state, int action)
{
    auto &knobs = state.type == 1 ? state.tube : state.custom[std::clamp(state.type - 2, 0, 3)];
    switch (action)
    {
    case 1:
        state.bypass = true;
        break;
    case 2:
        state.position = 0;
        break;
    case 3:
        if (state.type == 6)
            state.rotary[3] = 0;
        else
            knobs[5] = 0;
        break;
    case 4:
        if (state.type == 6)
            state.rotary[4] = .2f;
        else
            knobs[6] = .2f;
        break;
    case 5:
        if (state.type == 6)
            state.rotary[0] = 1;
        else
            knobs[0] = 1;
        break;
    case 6:
        state.autoLevel = true;
        break;
    }
}

void transition(int rate, int type, int action, int phase)
{
    CharacterState state;
    applyFactoryCharacterVoicings(state);
    state.type = type;
    state.position = 1;
    CharacterFx fx;
    fx.prepare(rate);
    fx.setState(state);
    double previous = 0, slope = 0, before = 0, after = 0, gainMin = 1;
    int at = 0, muted = 0;
    for (int i = -rate / 4; i < rate / 20; ++i)
    {
        if (i == 0)
        {
            change(state, action);
            fx.setState(state);
        }
        const double x = .1 * std::sin(2 * std::numbers::pi * (110. * i / rate + phase / 8.));
        const double y = sample(fx, x);
        // Second difference highlights abrupt edges. Compare with the same
        // device's steady waveform, which may already contain harmonics.
        const double curvature = std::abs((y - previous) - slope);
        slope = y - previous;
        previous = y;
        if (i < 0 && i >= -rate / 20)
            before = std::max(before, curvature);
        if (i >= 0)
        {
            if (curvature > after)
            {
                after = curvature;
                at = i;
            }
            gainMin = std::min(gainMin, double(fx.routeGain()));
            muted += fx.routeGain() == 0;
        }
    }
    std::cout << "EDGE," << rate << ',' << type << ',' << action << ',' << phase << ',' << before << ','
              << after << ',' << at << ',' << gainMin << ',' << muted << '\n';
}
} // namespace

int main()
{
    for (int rate : {44100, 48000, 96000})
    {
        for (int type = 0; type < 7; ++type)
        {
            impulse(rate, type, false);
            impulse(rate, type, true);
        }
        for (int type = 1; type < 7; ++type)
            for (int action = 1; action <= 6; ++action)
                for (int phase = 0; phase < 8; ++phase)
                    transition(rate, type, action, phase);
    }
}
