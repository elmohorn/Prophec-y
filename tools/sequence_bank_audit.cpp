#include "p6/P6SequencerPlayer.h"
#include "p6/SysexStream.h"
#include "p6/P6PerformanceScheduler.h"
#include <memory>
#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>
#include <iomanip>

int main(int argc, char** argv)
{
    if (argc != 2 && argc != 3) return 2;
    std::ifstream in(argv[1], std::ios::binary);
    const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(in), {}};
    const auto bank = p6::decodeP6SysexStream(bytes);
    if (bank.entries.empty()) return 1;
    // Optional controlled A/B render of the first program, before plugin Master.
    if (argc == 3) {
        if (std::string(argv[2]) != "--render-first") return 2;
        std::cout << "length,second,rms_dbfs,step_at_end\n";
        for (int length : {64, 4}) {
            auto engine = std::make_unique<p6::P6Engine>();
            engine->prepare(48000, 2);
            p6::P6PerformanceScheduler transport(*engine);
            transport.prepare(48000);
            transport.loadPatch(bank.entries.front().patch);
            transport.setClockSyncMode(p6::ClockSyncMode::Internal);
            transport.setClockBpm(120);
            transport.setClockDivision(p6::ClockDivision::Sixteenth);
            transport.setSequenceLength(length);
            transport.setSequencePlaying(true);
            for (int second = 0; second < 9; ++second) {
                double sum = 0;
                for (int i = 0; i < 48000; ++i) {
                    const auto x = transport.process();
                    sum += x.left*x.left + x.right*x.right;
                }
                if (!std::isfinite(sum) || !transport.sequencePlaying()) return 1;
                const auto step = (transport.sequenceStep()+length-1)%length+1;
                std::cout << length << ',' << second << ',' << 10*std::log10(sum/96000) << ',' << step << '\n';
            }
        }
        return 0;
    }
    std::cout << "bank,program,name,events,first_step,last_step\n";
    for (const auto& entry : bank.entries) {
        const auto& patch = entry.patch;
        p6::P6SequencerPlayer player;
        player.loadPatch(patch);
        player.setLength(64); // Factory import uses raw length 63.
        int first = 0, last = 0;
        std::size_t events = 0;
        for (int step = 1; step <= 64; ++step) {
            const auto notes = player.nextStep();
            if (!notes.count) continue;
            if (!first) first = step;
            last = step;
            events += notes.count;
        }
        const auto decoded = p6::decodeSequence(patch);
        std::size_t playable = 0;
        for (const auto& track : decoded.tracks)
            for (const auto& cell : track)
                if (cell.triggersNote()) ++playable;
        if (player.currentStep() || events != playable) return 1;
        std::cout << patch.bank << ',' << patch.program << ',' << std::quoted(patch.name, '"', '"')
                  << ',' << events << ',' << first << ',' << last << '\n';
    }
}
