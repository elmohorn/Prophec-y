// Offline diagnostic. Timings include the JUCE processor, with the editor closed.
#include "PluginProcessor.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace
{
using Processor = P6AudioProcessor;
using Clock = std::chrono::steady_clock;

void set(Processor &p, const char *id, float value)
{
    auto *parameter = p.parameters().getParameter(id);
    if (!parameter)
        throw std::runtime_error(id);
    parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
}

void prepare(Processor &p, int rate, int block, int quality, int type)
{
    p.loadMusicalPreset(Processor::factoryInitPreset(), {}, "Init");
    set(p, "wrapper_oversampling", static_cast<float>(quality));
    p.selectCharacterType(type);
    p.prepareToPlay(rate, block);
    if (p.activeOversampling() != (1 << quality) || p.selectedCharacterType() != type)
        throw std::runtime_error("Unexpected processor configuration");
}

void benchmark(int rate, int block, int quality, int type)
{
    Processor p;
    prepare(p, rate, block, quality, type);
    juce::AudioBuffer<float> audio(2, block);
    juce::MidiBuffer midi;
    for (int note : {48, 52, 55, 60, 64, 67})
        midi.addEvent(juce::MidiMessage::noteOn(1, note, .9f), 0);
    constexpr int count = 600;
    const double budget = 1.e6 * block / rate;
    std::vector<double> times;
    times.reserve(count);
    int late = 0;
    double peak = 0;
    for (int i = -(rate / (4 * block) + 1); i < count; ++i)
    {
        const auto start = Clock::now();
        p.processBlock(audio, midi);
        const double us = std::chrono::duration<double, std::micro>(Clock::now() - start).count();
        midi.clear();
        if (i < 0)
            continue;
        times.push_back(us);
        late += us > budget;
        peak = std::max(peak, static_cast<double>(audio.getMagnitude(0, block)));
    }
    if (!(peak > 0) || !std::isfinite(peak))
        throw std::runtime_error("Invalid benchmark signal");
    std::sort(times.begin(), times.end());
    std::cout << "PERF," << rate << ',' << block << ',' << p.activeOversampling() << ',' << type << ','
              << times[299] << ',' << times[593] << ',' << times.back() << ',' << budget << ',' << late
              << ',' << peak << std::endl;
    p.releaseResources();
}

using Frame = std::array<float, 2>;
std::vector<Frame> transition(int rate, int quality, int action, int offset)
{
    constexpr int block = 128;
    Processor p;
    prepare(p, rate, block, quality, 1);
    juce::AudioBuffer<float> audio(2, block);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 57, .9f), offset);
    std::vector<Frame> result;
    for (int b = -rate / (2 * block); b < rate / (5 * block); ++b)
    {
        if (b == 0)
        {
            switch (action)
            {
            case 1:
                set(p, p6plugin::kMasterOutputID, -45);
                break;
            case 2:
                midi.addEvent(juce::MidiMessage::controllerEvent(1, 7, 0), 0);
                break;
            case 3:
                set(p, p6plugin::kCharacterBypassID, 1);
                break;
            case 4:
                p.selectCharacterType(6);
                break;
            case 5:
                p.loadMusicalPreset(Processor::factoryInitPreset(), {}, "Init");
                break;
            case 6:
                set(p, p6plugin::kCharacterPositionID, 0);
                break;
            case 7:
                midi.addEvent(juce::MidiMessage::noteOn(1, 69, .9f), 0);
                break;
            }
        }
        p.processBlock(audio, midi);
        midi.clear();
        if (b >= -1)
            for (int i = 0; i < block; ++i)
                result.push_back({audio.getSample(0, i), audio.getSample(1, i)});
    }
    p.releaseResources();
    return result;
}

void compare(int rate, int offset)
{
    const auto ref = transition(rate, 1, 0, offset);
    for (int action = 1; action <= 7; ++action)
    {
        const auto changed = transition(rate, 1, action, offset);
        double prior = 0, jump = 0, residual = 0, tail = 0;
        int at = 0;
        for (std::size_t i = 1; i < changed.size(); ++i)
        {
            for (int ch = 0; ch < 2; ++ch)
            {
                const double y = changed[i][ch], dry = ref[i][ch];
                if (!std::isfinite(y) || !std::isfinite(dry))
                    throw std::runtime_error("Nonfinite");
                if (i < 128)
                    prior = std::max(prior, std::abs(y - dry));
                if (i >= 128 && i < 128 + rate / 20)
                {
                    const double step = y - changed[i - 1][ch];
                    jump = std::max(jump, std::abs(step));
                    const double delta = std::abs(step - (dry - ref[i - 1][ch]));
                    if (delta > residual)
                    {
                        residual = delta;
                        at = static_cast<int>(i) - 128;
                    }
                }
                if (i > changed.size() - rate / 25)
                    tail = std::max(tail, std::abs(y));
            }
        }
        std::cout << "EVENT," << rate << ',' << offset << ',' << action << ',' << prior << ',' << jump
                  << ',' << residual << ',' << at << ',' << tail << std::endl;
    }
}

void onset(int rate, int quality)
{
    Processor p;
    prepare(p, rate, 128, quality, 0);
    juce::AudioBuffer<float> audio(2, 128);
    juce::MidiBuffer midi;
    p.processBlock(audio, midi);
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, 1.f), 17);
    int first = -1, audible = -1;
    for (int b = 0; b < 16; ++b)
    {
        p.processBlock(audio, midi);
        midi.clear();
        for (int i = 0; i < 128; ++i)
        {
            const float x = std::abs(audio.getSample(0, i));
            const int n = b * 128 + i - 17;
            if (n < 0)
                continue;
            if (first < 0 && x > 1.e-9f)
                first = n;
            if (audible < 0 && x > 1.e-4f)
                audible = n;
        }
    }
    std::cout << "ONSET," << rate << ',' << p.activeOversampling() << ',' << p.getLatencySamples() << ','
              << first << ',' << audible << std::endl;
    p.releaseResources();
}
} // namespace

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    for (int rate : {44100, 48000, 96000})
    {
        for (int quality = 0; quality < 4; ++quality)
            onset(rate, quality);
        for (int offset : {0, 13, 37, 79})
            compare(rate, offset);
        for (int block : {32, 64, 128, 256, 512})
            for (int type = 0; type < 7; ++type)
                benchmark(rate, block, 1, type);
        for (int quality : {0, 2, 3})
            for (int type : {0, 1, 6})
                benchmark(rate, 64, quality, type);
    }
}
