// Build this same source against both versions and compare the f64 files.
#include "p6/CandidateFilters.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>

int main(int argc, char** argv)
{
    if (argc != 2) return 2;
    std::ofstream audio(argv[1], std::ios::binary);
    audio.exceptions(std::ios::badbit | std::ios::failbit);
    using Clock = std::chrono::steady_clock;
    constexpr int samples = 4096;
    struct Frame { double input, cutoff, resonance, drive; };
    std::array<Frame, samples> frames{};
    std::array<double, samples> output{};
    std::cout << "internal_hz,mode,p50_ns,p95_ns\n";
    for (int rate : {48000, 768000}) {
        for (int mode = 0; mode < 4; ++mode) {
            p6::CandidateLowPass4Pole filter;
            filter.prepare(rate);
            for (int i = 0; i < samples; ++i) {
                const double t = double(i) / samples;
                const double wave = std::sin(t * 31.0);
                frames[i] = {std::sin(t * 157.0) * (mode == 3 ? 7. : .7),
                             mode >= 2 ? 20. + 19000. * t : 2400.,
                             mode == 0 ? 0. : mode == 3 ? 1. : .65,
                             mode == 3 ? 2.25 + 1.75 * wave : 1.};
            }
            std::array<double, 201> timings{};
            for (int pass = -12; pass < int(timings.size()); ++pass) {
                const auto start = Clock::now();
                for (int i = 0; i < samples; ++i) {
                    const auto& f = frames[i];
                    output[i] = filter.process(f.input, f.cutoff, f.resonance, f.drive);
                }
                const auto end = Clock::now();
                if (pass < 0) continue;
                timings[pass] = std::chrono::duration<double, std::nano>(end-start).count() / samples;
                for (double y : output) if (!std::isfinite(y)) return 1;
                audio.write(reinterpret_cast<const char*>(output.data()), samples * sizeof(double));
            }
            std::sort(timings.begin(), timings.end());
            std::cout << rate << ',' << mode << ',' << timings[100] << ',' << timings[190] << '\n';
        }
    }
    audio.close();
}
