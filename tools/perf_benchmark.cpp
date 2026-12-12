#include "p6/P6Engine.h"
#include "p6/P6PatchState.h"
#include "p6/NrpnCodec.h"
#include "p6/ParameterRegistry.h"
#include <stdexcept>
#ifdef __linux__
#include <ctime>
#include <memory>
#include <fstream>
#include <string>
#endif

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <string_view>

namespace {

using Clock = std::chrono::steady_clock;

void setRaw(p6::P6PatchState& patch, std::uint16_t id, std::uint16_t raw)
{
    const auto* info = p6::findProgramParameter(id);
    if (!info || raw < info->minimum || raw > info->maximum)
        throw std::invalid_argument("Invalid benchmark NRPN");
    p6::applyRawNrpn(patch, {id, raw});
}

p6::P6PatchState benchmarkPatch(bool effectsOn)
{
    p6::P6PatchState patch;
    patch.rawParameters.reserve(64);

    setRaw(patch, 0, 24);
    setRaw(patch, 2, 110);
    setRaw(patch, 3, 155);
    setRaw(patch, 4, 127);
    setRaw(patch, 5, 24);
    setRaw(patch, 6, 128);
    setRaw(patch, 7, 110);
    setRaw(patch, 8, 92);
    setRaw(patch, 9, 188);
    setRaw(patch, 10, 0);
    setRaw(patch, 11, 1);
    setRaw(patch, 27, 90);
    setRaw(patch, 32, 25);
    setRaw(patch, 45, 118);
    setRaw(patch, 46, 155);
    setRaw(patch, 49, 42);
    setRaw(patch, 50, 90);
    setRaw(patch, 62, 110);
    setRaw(patch, 66, 127);
    setRaw(patch, 67, 0);
    setRaw(patch, 68, 0);
    setRaw(patch, 69, 127);
    setRaw(patch, 70, 20);

    // A moderately expensive serial chain: resonant phaser -> Hall.
    setRaw(patch, 119, 4);
    setRaw(patch, 120, 96);
    setRaw(patch, 121, 170);
    setRaw(patch, 122, 96);
    setRaw(patch, 127, 6);
    setRaw(patch, 128, 70);
    setRaw(patch, 129, 180);
    setRaw(patch, 130, 70);
    setRaw(patch, 135, effectsOn ? 1 : 0);
    setRaw(patch, 167, 120);
    return patch;
}

struct Scenario {
    std::string_view name;
    double sampleRate;
    int oversample;
    int voices;
    bool effects;
    int blockSize;
    double panSpread{};
    bool modulation{};
};

struct Result {
    double cpuPercentOneCore{};
    double averageBlockUs{};
    double worstBlockUs{};
    double realtimeBudgetUs{};
    double checksum{};
    double p99Us{};
    int overdue{};
};

void setupEngine(p6::P6Engine& engine, const Scenario& scenario)
{
    engine.prepare(scenario.sampleRate, scenario.oversample);
    auto patch = benchmarkPatch(scenario.effects);
    if (scenario.modulation) {
        setRaw(patch, 88, 110);
        setRaw(patch, 89, 72);
        setRaw(patch, 93, 1);
        setRaw(patch, 97, 1);
    }
    engine.loadPatch(patch);
    engine.setPanSpread(scenario.panSpread);
    engine.setEffectsRuntimeBpm(120.0);

    constexpr std::array<int, 6> notes{48, 55, 60, 64, 67, 72};
    for (int i = 0; i < scenario.voices; ++i)
        engine.noteOn(notes[static_cast<std::size_t>(i)], 0.9);
}

#ifdef __linux__
// Sample resident memory after rendering. ru_maxrss can include the
// launching process's memory from before exec on Linux.
long residentKiB()
{
    std::ifstream rollup("/proc/self/smaps_rollup");
    std::string line;
    while (std::getline(rollup, line))
        if (line.starts_with("Rss:"))
            return std::stol(line.substr(4));
    return -1;
}

int multiInstance(std::string_view rate, std::string_view factor, std::string_view count)
{
    const int hz = rate == "48000" ? 48000 : rate == "96000" ? 96000 : 0;
    const int os = factor == "2" ? 2 : factor == "4" ? 4 : factor == "8" ? 8 : 0;
    const int n = count == "1" ? 1 : count == "2" ? 2 : count == "4" ? 4 : 0;
    if (!hz || !os || !n)
        return 2;
    const int frames = hz == 48000 ? 128 : 64;
    const Scenario scenario{"multi", double(hz), os, 6, true, frames, 0.0, true};
    auto engines = std::make_unique<p6::P6Engine[]>(n);
    std::array<double, 4> checksums{};
    for (int i = 0; i < n; ++i) {
        setupEngine(engines[i], scenario);
        for (int j = 0; j < hz * 15 / 100; ++j)
            engines[i].process();
    }

    constexpr int blocks = 500;
    std::array<double, blocks> times{};
    const auto cpuStart = std::clock();
    for (double& us : times) {
        const auto start = Clock::now();
        // One shared deadline for all tracks on the same audio thread.
        for (int i = 0; i < n; ++i) {
            for (int j = 0; j < frames; ++j) {
                const auto out = engines[i].process();
                checksums[i] += out.left * 0.5 + out.right * 0.25;
            }
        }
        us = std::chrono::duration<double, std::micro>(Clock::now() - start).count();
    }
    const auto cpuEnd = std::clock();
    const long rss = residentKiB();
    if (rss <= 0 || cpuStart == std::clock_t(-1) || cpuEnd == std::clock_t(-1))
        return 1;
    for (int i = 0; i < n; ++i)
        if (!std::isfinite(checksums[i]) || checksums[i] != checksums[0] || checksums[i] == 0)
            return 1;
    std::sort(times.begin(), times.end());
    const double budget = 1.e6 * frames / hz;
    const double cpu = 100.0 * (cpuEnd - cpuStart) / CLOCKS_PER_SEC / (double(blocks * frames) / hz);
    std::cout << hz << ',' << frames << ',' << os << ',' << n << ',' << std::fixed
              << std::setprecision(3) << cpu << ',' << rss << ',' << budget << ','
              << times[blocks / 2 - 1] << ',' << times[blocks * 99 / 100 - 1] << ','
              << (times.end() - std::upper_bound(times.begin(), times.end(), budget))
              << ',' << std::setprecision(9) << checksums[0] << '\n';
    return 0;
}
#endif

Result runScenario(const Scenario& scenario)
{
    p6::P6Engine engine;
    setupEngine(engine, scenario);
    const int warmSamples = static_cast<int>(scenario.sampleRate * 0.15);
    double checksum = 0.0;
    for (int i = 0; i < warmSamples; ++i) {
        const auto out = engine.process();
        checksum += out.left * 0.5 + out.right * 0.25;
    }

    constexpr int blocks = 500;
    std::array<double, blocks> timings{};
    double worstUs = 0.0;
    double totalBlockUs = 0.0;
    const auto totalStart = Clock::now();
    for (int block = 0; block < blocks; ++block) {
        const auto blockStart = Clock::now();
        for (int sample = 0; sample < scenario.blockSize; ++sample) {
            const auto out = engine.process();
            checksum += out.left * 0.5 + out.right * 0.25;
        }
        const auto blockEnd = Clock::now();
        const double us = std::chrono::duration<double, std::micro>(blockEnd - blockStart).count();
        timings[block] = us;
        worstUs = std::max(worstUs, us);
        totalBlockUs += us;
    }
    const auto totalEnd = Clock::now();

    const double processedSamples = static_cast<double>(blocks * scenario.blockSize);
    const double audioSeconds = processedSamples / scenario.sampleRate;
    const double processingSeconds = std::chrono::duration<double>(totalEnd - totalStart).count();
    const double budgetUs = 1.0e6 * static_cast<double>(scenario.blockSize) / scenario.sampleRate;

    std::sort(timings.begin(), timings.end());
    const auto firstLate = std::upper_bound(timings.begin(), timings.end(), budgetUs);
    return {
        100.0 * processingSeconds / audioSeconds,
        totalBlockUs / static_cast<double>(blocks),
        worstUs,
        budgetUs,
        checksum,
        timings[(blocks * 99 + 99) / 100 - 1],
        static_cast<int>(timings.end() - firstLate),
    };
}

} // namespace

int main(int argc, char** argv)
{
#ifdef __linux__
    if (argc == 5 && std::string_view(argv[1]) == "--multi")
        return multiInstance(argv[2], argv[3], argv[4]);
#else
    (void)argv;
#endif
    if (argc != 1)
        return 2;
    constexpr std::array<Scenario, 21> scenarios{{
        {"48k_1x_1voice_dry", 48000.0, 1, 1, false, 64},
        {"48k_2x_1voice_dry", 48000.0, 2, 1, false, 64},
        {"48k_2x_6voice_dry", 48000.0, 2, 6, false, 64},
        {"48k_2x_6voice_pan", 48000.0, 2, 6, false, 64, 1.0},
        {"48k_2x_6voice_fx", 48000.0, 2, 6, true, 64},
        {"48k_4x_6voice_fx", 48000.0, 4, 6, true, 64},
        {"48k_2x_6voice_fx_128", 48000.0, 2, 6, true, 128},
        {"48k_4x_6voice_fx_128", 48000.0, 4, 6, true, 128},
        {"96k_1x_6voice_fx", 96000.0, 1, 6, true, 64},
        {"96k_2x_6voice_dry", 96000.0, 2, 6, false, 64},
        {"96k_2x_6voice_fx", 96000.0, 2, 6, true, 64},
        {"96k_2x_6voice_mod", 96000.0, 2, 6, false, 64, 0.0, true},
        {"96k_2x_6voice_mod_fx", 96000.0, 2, 6, true, 64, 0.0, true},
        {"96k_4x_6voice_dry", 96000.0, 4, 6, false, 64, 0.0, false},
        {"96k_4x_6voice_mod", 96000.0, 4, 6, false, 64, 0.0, true},
        {"96k_4x_6voice_fx", 96000.0, 4, 6, true, 64, 0.0, false},
        {"96k_4x_6voice_mod_fx", 96000.0, 4, 6, true, 64, 0.0, true},
        {"96k_8x_6voice_dry", 96000.0, 8, 6, false, 64, 0.0, false},
        {"96k_8x_6voice_mod", 96000.0, 8, 6, false, 64, 0.0, true},
        {"96k_8x_6voice_fx", 96000.0, 8, 6, true, 64, 0.0, false},
        {"96k_8x_6voice_mod_fx", 96000.0, 8, 6, true, 64, 0.0, true},
    }};

    std::cout << "scenario,cpu_percent_one_core,avg_block_us,worst_block_us,budget_us,worst_budget_percent,checksum,p99_us,over_budget_blocks\n";
    std::cout << std::fixed << std::setprecision(3);
    for (const auto& scenario : scenarios) {
        const auto result = runScenario(scenario);
        std::cout << scenario.name << ','
                  << result.cpuPercentOneCore << ','
                  << result.averageBlockUs << ','
                  << result.worstBlockUs << ','
                  << result.realtimeBudgetUs << ','
                  << (100.0 * result.worstBlockUs / result.realtimeBudgetUs) << ','
                  << std::setprecision(9) << result.checksum << std::setprecision(3)
                  << ',' << result.p99Us << ',' << result.overdue
                  << '\n';
    }
    return 0;
}
