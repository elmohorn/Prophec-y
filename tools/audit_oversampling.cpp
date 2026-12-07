// Offline timing and exact stereo comparison. Build against both revisions
// with the same compiler and flags, then compare the two binary streams.
#include "p6/P6Engine.h"
#include "p6/SysexStream.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <vector>

namespace
{
using Clock = std::chrono::steady_clock;
constexpr int block = 64, count = 300;

void measure(int rate, int factor, bool modulated, std::ofstream &file)
{
    p6::P6Engine engine;
    engine.prepare(rate, factor);
    p6::VoiceParams p;
    p.ampVelocity = true;
    if (modulated)
    {
        p.sync = true;
        p.osc2.semitones = 7.;
        p.polyMod = {.2, .4, .5, .4, .3};
        p.lowPass = {90., .6, .5, true, 2., .3};
        p.highPass = {25., .2, .5, false, .5, .1};
        p.filterCurveExponent = 1.3;
        p.slopDepthCents = 6.;
    }
    engine.setVoiceParams(p);
    engine.setPanSpread(.8);
    for (int note : {48, 52, 55, 60, 64, 67})
        engine.noteOn(note, .9);
    std::array<double, count> times{};
    std::array<double, block * 2> audio{};
    const double budget = 1.e6 * block / rate;
    int late = 0;
    double peak = 0.;
    for (int b = -64; b < count; ++b)
    {
        if (modulated && b == 70)
        {
            // Change the cutoff law without changing the cutoff control.
            p.filterTopHz = 15000.;
            p.highPass.resonance = .7;
            p.osc2.meanNormalizationAmount = .25;
            engine.setVoiceParams(p);
        }
        if (modulated && b == 130)
        {
            p.lowPass.cutoffControl = 67.;
            p.osc2.pulseWidth = .17;
            engine.setVoiceParams(p);
            engine.setPitchBend(.3);
            engine.noteOn(72, .2);
        }
        const auto start = Clock::now();
        for (int i = 0; i < block; ++i)
        {
            const auto y = engine.process();
            audio[2 * i] = y.left;
            audio[2 * i + 1] = y.right;
        }
        const double us = std::chrono::duration<double, std::micro>(Clock::now() - start).count();
        for (double x : audio)
        {
            if (!std::isfinite(x))
                throw std::runtime_error("Nonfinite audio");
            peak = std::max(peak, std::abs(x));
        }
        file.write(reinterpret_cast<const char *>(audio.data()), sizeof(double) * audio.size());
        if (b >= 0)
        {
            times[b] = us;
            late += us > budget;
        }
    }
    if (!(peak > 0.))
        throw std::runtime_error("Silent render");
    std::sort(times.begin(), times.end());
    std::cout << rate << ',' << factor << ',' << modulated << ',' << times[149] << ',' << times[296]
              << ',' << budget << ',' << late << std::endl;
}

// Short attack regression across both bundled banks. This deliberately
// bypasses the wrapper and its preset calibration to isolate the engine.
void renderBank(const char *path, std::ofstream &file)
{
    std::ifstream input(path, std::ios::binary);
    const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(input), {}};
    const auto bank = p6::decodeP6SysexStream(bytes);
    if (bank.entries.empty() || !bank.errors.empty())
        throw std::runtime_error("Invalid bank");
    for (const auto &entry : bank.entries)
    {
        p6::P6Engine engine;
        engine.prepare(96000, 8);
        engine.loadPatch(entry.patch);
        for (int note : {48, 52, 55, 60, 64, 67})
            engine.noteOn(note, .9);
        for (int i = 0; i < 4096; ++i)
        {
            if (i == 2048)
            {
                engine.setModWheel(1.);
                engine.setPitchBend(.25);
                engine.noteOn(72, .3);
            }
            const auto y = engine.process();
            if (!std::isfinite(y.left) || !std::isfinite(y.right))
                throw std::runtime_error("Nonfinite bank audio");
            file.write(reinterpret_cast<const char *>(&y.left), sizeof(y.left));
            file.write(reinterpret_cast<const char *>(&y.right), sizeof(y.right));
        }
    }
    std::cout << path << ", " << bank.entries.size() << " programs\n";
}
} // namespace

int main(int argc, char **argv)
{
    if (argc < 2)
    {
        std::cerr << "Usage: p6_audit_oversampling output.f64 [bank.syx ...]\n";
        return 2;
    }
    std::ofstream file(argv[1], std::ios::binary);
    file.exceptions(std::ios::badbit | std::ios::failbit);
    if (argc > 2)
    {
        for (int i = 2; i < argc; ++i)
            renderBank(argv[i], file);
        file.close();
        return 0;
    }
    std::cout << "rate,factor,modulated,p50_us,p99_us,budget_us,late\n";
    for (int rate : {44100, 48000, 96000})
        for (int factor : {1, 2, 4, 8})
            for (bool modulated : {false, true})
                measure(rate, factor, modulated, file);
    file.close();
}
