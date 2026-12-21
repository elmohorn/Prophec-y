#pragma once

#include <array>
#include <cstdint>

namespace p6 {

enum class ClockDivision : std::uint8_t {
    Half = 0,
    Quarter = 1,
    Eighth = 2,
    EighthDotted = 3,
    EighthSwing = 4,
    EighthTriplet = 5,
    Sixteenth = 6,
    SixteenthSwing = 7,
    SixteenthTriplet = 8,
    ThirtySecond = 9
};

enum class ClockSyncMode : std::uint8_t {
    Internal = 0,
    HostPpq = 1,
    MidiClock = 2
};

struct ClockDivisionInfo {
    double quarterNotesPerStep{1.0};
    bool swing{};
};

[[nodiscard]] ClockDivisionInfo clockDivisionInfo(ClockDivision division) noexcept;
[[nodiscard]] const char* clockDivisionName(ClockDivision division) noexcept;

class P6Clock {
public:
    void prepare(double sampleRate);
    void setBpm(double bpm);
    void setDivision(ClockDivision division);
    void setSyncMode(ClockSyncMode mode) noexcept;
    void setRunning(bool running, bool restartOnStart = true);
    void restart(bool fireImmediately = true);

    // Returns the grid position of the next tick, or the supplied position when stopped.
    double alignToHostPpq(double ppq, double bpm, bool playing);

    void midiStart() noexcept;
    void midiContinue() noexcept;
    void midiStop() noexcept;
    void midiTimingClock() noexcept;

    [[nodiscard]] bool tick();

    [[nodiscard]] double sampleRate() const noexcept { return sampleRate_; }
    [[nodiscard]] double bpm() const noexcept { return bpm_; }
    [[nodiscard]] ClockDivision division() const noexcept { return division_; }
    [[nodiscard]] ClockSyncMode syncMode() const noexcept { return syncMode_; }
    [[nodiscard]] bool running() const noexcept { return running_; }
    [[nodiscard]] std::uint64_t stepIndex() const noexcept { return stepIndex_; }
    // Nominal values are pair averages. The interval after a fired edge is
    // available in exact MIDI pulses for phrase and host phase tracking.
    [[nodiscard]] double nominalStepSamples() const noexcept;
    [[nodiscard]] std::uint32_t midiClocksPerStep() const noexcept;
    [[nodiscard]] std::uint32_t intervalClocks(bool offbeat) const noexcept;
    [[nodiscard]] std::uint32_t lastIntervalClocks() const noexcept { return lastIntervalClocks_; }
    [[nodiscard]] bool midiClockSeen() const noexcept { return midiClockSeen_; }
    [[nodiscard]] bool hasExternalTempo() const noexcept {
        return (syncMode_ == ClockSyncMode::HostPpq && hostAnchorSeen_)
            || (syncMode_ == ClockSyncMode::MidiClock && midiTempoIntervalSeen_);
    }
    [[nodiscard]] bool hostAnchorSeen() const noexcept { return hostAnchorSeen_; }

private:
    double sampleRate_{48000.0};
    double bpm_{120.0};
    ClockDivision division_{ClockDivision::Sixteenth};
    ClockSyncMode syncMode_{ClockSyncMode::Internal};
    bool running_{};
    double samplesUntilNext_{};
    bool nextOffbeat_{};
    std::uint32_t lastIntervalClocks_{6};
    std::uint64_t stepIndex_{};
    std::uint64_t midiPulseIndex_{};
    std::uint64_t midiSamplesSincePulse_{};
    bool midiTempoIntervalSeen_{};
    void observeMidiInterval(double samples) noexcept;
    std::array<double, 8> midiIntervals_{};
    unsigned midiCount_{}, midiNext_{};
    double midiSum_{}, pendingInterval_{};
    bool midiBoundaryPending_{};
    bool midiClockSeen_{};
    bool hostAnchorSeen_{};
};

} // namespace p6
