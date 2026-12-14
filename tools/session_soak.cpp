#include "p6/P6PerformanceScheduler.h"
#include "p6/SysexStream.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <charconv>
#include <string_view>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <vector>
#include <ctime>
#include <array>

static double threadUs()
{
#ifdef CLOCK_THREAD_CPUTIME_ID
    timespec ts{};
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts) == 0)
        return ts.tv_sec * 1e6 + ts.tv_nsec / 1000.;
#endif
    return -1;
}

static int number(std::string_view arg)
{
    int value = 0;
    const auto end = arg.data() + arg.size();
    const auto parsed = std::from_chars(arg.data(), end, value);
    return parsed.ec == std::errc{} && parsed.ptr == end ? value : -1;
}

int main(int argc, char** argv)
{
    const bool profile = argc > 1 && std::string_view(argv[argc-1]) == "--profile";
    if (profile) {
        --argc;
        if (threadUs() < 0) return 2;
    }
    const bool live = argc == 5 && std::string_view(argv[4]) == "--live";
    if (argc != 4 && !live) {
        std::cerr << "usage: p6_session_soak bank.syx cycles oversampling [--live] [--profile]\n";
        return 2;
    }
    const int cycles = number(argv[2]), factor = number(argv[3]);
    if (cycles < 1 || cycles > 10000 || (factor != 2 && factor != 4 && factor != 8)) return 2;
    std::ifstream file(argv[1], std::ios::binary);
    const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(file), {}};
    const auto bank = p6::decodeP6SysexStream(bytes);
    if (!file || bank.entries.empty() || !bank.errors.empty()) return 2;

    constexpr int rate = 48000, block = 128, blocks = rate / block;
    auto engine = std::make_unique<p6::P6Engine>();
    engine->prepare(rate, factor);
    p6::P6PerformanceScheduler player(*engine);
    player.prepare(rate);
    player.setClockSyncMode(p6::ClockSyncMode::HostPpq);
    std::vector<double> times;
    times.reserve(4 * blocks * cycles);
    using Clock = std::chrono::steady_clock;
    double peak = 0, energy = 0;
    struct Sample { int cycle, block, program, voices; double wall, cpu; };
    std::vector<Sample> samples;
    if (profile) samples.reserve(times.capacity());
    int late = 0;
    for (int cycle = 0; cycle < cycles; ++cycle) {
        const auto index = (cycle * 37u) % bank.entries.size();
        const auto& patch = bank.entries[index].patch;
        auto fail = [&](const char* reason, int b) {
            std::cerr << reason << " cycle=" << cycle << " program_index=" << index << " block=" << b << '\n';
            return 1;
        };
        int advances = 0;
        for (int b = 0; b < 4 * blocks; ++b) {
            const double cpuStart = profile ? threadUs() : 0;
            const auto start = Clock::now();
            if (b == 0) {
                player.loadPatch(patch);
                player.setArpeggiatorEnabled(false);
                player.setClockDivision(cycle % 2 ? p6::ClockDivision::SixteenthSwing : p6::ClockDivision::Sixteenth);
                player.setSequenceLength(16);
                for (int n : {48,52,55,60,64,67}) player.noteOn(n, .85);
            }
            if (b == blocks) player.setArpeggiatorEnabled(true);
            if (b == 2 * blocks) player.setSequencePlaying(true);
            if (live && b == 2 * blocks + blocks / 2) {
                // Mirror the wrapper restoring Play after a full program load.
                if (!player.sequencePlaying()) return fail("Play lost before reload", b);
                player.loadPatch(bank.entries[(index + 1) % bank.entries.size()].patch);
                player.setClockDivision(p6::ClockDivision::SixteenthSwing);
                player.setSequenceLength(16);
                player.setSequencePlaying(true);
                advances = 0;
            }
            if (b == 3 * blocks) {
                player.setSequencePlaying(false);
                player.setArpeggiatorEnabled(false);
                player.setSustainPedal(true);
                for (int n : {48,52,55,60,64,67}) player.noteOff(n);
            }
            if (b == 3 * blocks + 90) player.setSustainPedal(false);
            if (b == 4 * blocks - 1) {
                player.midiAllSoundOff();
                player.resetMidiControllers();
            }
            const double t = double(b) / blocks;
            if (b < 3 * blocks) {
                player.setPitchBend(.25 * std::sin(7*t));
                player.setModWheel(.5 + .5 * std::sin(5*t));
                player.setMidiVolume(.75 + .25 * std::cos(3*t));
                engine->setAnalogBehavior({float(cycle%2),.35f,.75f,.5f,.5f,float(t/3)});
            }
            const double bpm = 90 + 10 * (cycle % 7);
            player.alignToHostPpq(std::fmod(t*bpm/60, 4.), bpm, b < 3 * blocks);
            const auto step = player.sequenceStep();
            for (int i = 0; i < block; ++i) {
                const auto x = player.process();
                if (!std::isfinite(x.left) || !std::isfinite(x.right)) return fail("nonfinite", b);
                peak = std::max({peak, std::abs(double(x.left)), std::abs(double(x.right))});
                energy += x.left*x.left + x.right*x.right;
            }
            if (player.sequenceStep() != step && player.sequencePlaying()) ++advances;
            const double us = std::chrono::duration<double, std::micro>(Clock::now()-start).count();
            if (profile) {
                const double cpuEnd = threadUs();
                if (cpuEnd < cpuStart) return fail("thread clock unavailable", b);
                const auto current = (index + (live && b >= 2 * blocks + blocks / 2)) % bank.entries.size();
                samples.push_back({cycle, b, int(current), int(engine->activeVoiceCount()), us, cpuEnd-cpuStart});
            }
            times.push_back(us);
            late += us > 1e6 * block / rate;
        }
        if (!advances) return fail("sequence stalled", 4*blocks);
        if (engine->activeVoiceCount() || engine->sustainedVoiceCount() || player.sequencePlaying())
            return fail("voice or transport after panic", 4*blocks);
    }
    if (!(energy > 0 && std::isfinite(energy))) return 1;
    if (profile) {
        // Emit only after rendering so CSV writes cannot stall a measured block.
        std::cerr << "cycle,block,program,voices,phase,wall_us,cpu_us\n";
        constexpr std::array phases{"direct","arp","seq","release"};
        for (const auto& x : samples) {
            const bool load = !x.block || (live && x.block == 2 * blocks + blocks / 2);
            std::cerr << x.cycle << ',' << x.block << ',' << x.program << ',' << x.voices
                      << ',' << (load ? "load" : phases[x.block / blocks])
                      << ',' << x.wall << ',' << x.cpu << '\n';
        }
    }
    std::sort(times.begin(), times.end());
    std::cout << "factor,seconds,program_loads,blocks,p99_us,max_us,late,peak,rms\n"
              << factor << ',' << 4*cycles << ',' << cycles * (live ? 2 : 1) << ',' << times.size() << ','
              << times[(times.size()*99-1)/100] << ',' << times.back() << ',' << late << ','
              << peak << ',' << std::sqrt(energy/(2*block*times.size())) << '\n';
}
