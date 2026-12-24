#pragma once

#include "p6/NrpnCodec.h"
#include "p6/P6PatchState.h"
#include "p6/P6PerformanceScheduler.h"
#include "p6/ParameterMapper.h"

#include <atomic>
#include <array>
#include <cstdint>
#include <optional>
#include <span>

namespace p6 {

// Result of routing one complete MIDI message through the performance layer.
// NRPN edits report the exact parameter/value so a wrapper may mirror the
// hardware-style edit onto its host-facing parameter surface off the RT thread.
struct MidiRouteResult {
    bool consumed{};
    bool patchChanged{};
    bool sysexDeferred{};
    std::optional<NrpnUpdate> nrpnUpdate;
    // Prophet-6 control NRPN 1088 is runtime Seq Play/Stop, not program data.
    std::optional<bool> sequencePlay;
};

struct MidiMonitorEvent {
    bool valid{}, filtered{}, pitchBend{};
    int channel{}, controller{}, value{};
};

// JUCE/VST-independent MIDI input router. Keeping message semantics here makes
// the plug-in wrapper a transport adapter rather than a second performance
// implementation. SysEx is only identified here; parsing remains explicitly
// non-realtime because SysexCodec allocates strings/vectors.
class P6MidiRouter {
public:
    void resetNrpn() noexcept
    {
        for (auto& decoder : nrpn_) decoder.reset();
    }

    void reset() noexcept
    {
        resetNrpn();
        for(auto& value:bendTrace_)value.store(0,std::memory_order_relaxed);
        traceIndex_.store(0,std::memory_order_release);
        pitchBendRaw14_.store(8192, std::memory_order_relaxed);
        pitchBendRevision_.fetch_add(1, std::memory_order_relaxed);
    }

    // Channel 0 is Omni; changing channel silences held notes and clears
    // controller/NRPN state so filtered note-offs cannot leave stuck voices.
    void setInputChannel(int channel, P6PerformanceScheduler& scheduler) noexcept;
    [[nodiscard]] int inputChannel() const noexcept { return inputChannel_; }
    // Call when the engine is prepared/cleared. reset() deliberately preserves
    // held-note ownership during a program reload.
    void clearNoteOwnership() noexcept { noteChannels_.fill(0); }
    [[nodiscard]] std::array<MidiMonitorEvent,2> recentMidiEvents() const noexcept;

    MidiRouteResult process(std::span<const std::uint8_t> message,
                            P6PatchState& patch,
                            P6PerformanceScheduler& scheduler,
                            const MapperCalibration& calibration = {});

    // Newest first. Pack channel and value together, so even a concurrent
    // update cannot attribute one controller's value to another channel.
    struct BendPoint { int channel{},raw{}; bool controllerReset{}; };
    std::array<BendPoint,8> bendTrace() const noexcept {
        std::array<BendPoint,8> result{};
        const auto next=traceIndex_.load(std::memory_order_acquire);
        for(unsigned i=0;i<result.size();++i){
            const auto v=bendTrace_[(next-1-i)%result.size()].load(std::memory_order_relaxed);
            result[i]={int((v>>16)&31),int(v&16383),bool(v&0x4000)};
        }
        return result;
    }

    // UI/debug telemetry only. The audio path still consumes the decoded bend
    // directly in the scheduler/engine; these atomics simply let the editor
    // show exactly what the controller sent without touching RT-owned state.
    [[nodiscard]] int pitchBendRaw14() const noexcept
    {
        return pitchBendRaw14_.load(std::memory_order_relaxed);
    }
    [[nodiscard]] unsigned pitchBendRevision() const noexcept
    {
        return pitchBendRevision_.load(std::memory_order_relaxed);
    }

private:
    static int rawValueFor(const P6PatchState& patch, std::uint16_t nrpn, int fallback = 0);
    static std::pair<int, int> rangeFor(std::uint16_t nrpn);
    MidiRouteResult applyNrpn(P6PatchState& patch,
                              P6PerformanceScheduler& scheduler,
                              const MapperCalibration& calibration,
                              NrpnUpdate update);

    std::array<NrpnDecoder,16> nrpn_{};
    std::array<std::uint16_t,128> noteChannels_{};
    int inputChannel_{};
    std::array<std::atomic<std::uint32_t>,4> monitorEvents_{};
    std::atomic<unsigned> monitorRevision_{};
    std::array<std::atomic<unsigned>,8> bendTrace_{};
    std::atomic<unsigned> traceIndex_{};
    void recordBend(unsigned channel,unsigned raw,bool reset) noexcept {
        const auto i=traceIndex_.load(std::memory_order_relaxed);
        bendTrace_[i%bendTrace_.size()].store((channel<<16)|raw|(reset?0x4000u:0u),std::memory_order_relaxed);
        traceIndex_.store(i+1,std::memory_order_release);
    }
    std::atomic<int> pitchBendRaw14_{8192};
    std::atomic<unsigned> pitchBendRevision_{};
};

} // namespace p6
