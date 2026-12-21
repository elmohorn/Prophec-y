#include "p6/P6Clock.h"

#include <algorithm>
#include <cmath>

namespace p6 {

ClockDivisionInfo clockDivisionInfo(ClockDivision division) noexcept
{
    switch (division) {
    case ClockDivision::Half:              return {2.0, false};
    case ClockDivision::Quarter:           return {1.0, false};
    case ClockDivision::Eighth:            return {0.5, false};
    case ClockDivision::EighthDotted:      return {0.75, false};
    case ClockDivision::EighthSwing:       return {0.5, true};
    case ClockDivision::EighthTriplet:     return {1.0 / 3.0, false};
    case ClockDivision::Sixteenth:         return {0.25, false};
    case ClockDivision::SixteenthSwing:    return {0.25, true};
    case ClockDivision::SixteenthTriplet:  return {1.0 / 6.0, false};
    case ClockDivision::ThirtySecond:      return {0.125, false};
    }
    return {0.25, false};
}

const char* clockDivisionName(ClockDivision division) noexcept
{
    switch (division) {
    case ClockDivision::Half:             return "Half";
    case ClockDivision::Quarter:          return "Qtr";
    case ClockDivision::Eighth:           return "8th";
    case ClockDivision::EighthDotted:     return "8th D";
    case ClockDivision::EighthSwing:      return "8th S";
    case ClockDivision::EighthTriplet:    return "8th T";
    case ClockDivision::Sixteenth:        return "16th";
    case ClockDivision::SixteenthSwing:   return "16th S";
    case ClockDivision::SixteenthTriplet: return "16th T";
    case ClockDivision::ThirtySecond:     return "32nd";
    }
    return "16th";
}

void P6Clock::prepare(double sampleRate)
{
    sampleRate_ = std::max(8000.0, sampleRate);
    midiSamplesSincePulse_ = 0;
    midiTempoIntervalSeen_ = false;
    restart(true);
}

void P6Clock::setBpm(double bpm)
{
    if (!std::isfinite(bpm)) return;
    const double next = std::clamp(bpm, 30.0, 250.0);
    // Preserve the unplayed musical fraction when automating the internal
    // tempo in either half of a swing pair. External clocks supply their phase.
    if (next != bpm_ && syncMode_ == ClockSyncMode::Internal && clockDivisionInfo(division_).swing)
        samplesUntilNext_ *= bpm_ / next;
    bpm_ = next;
}

void P6Clock::setDivision(ClockDivision division)
{
    const auto raw = static_cast<unsigned>(division);
    division_ = raw <= static_cast<unsigned>(ClockDivision::ThirtySecond)
        ? division : ClockDivision::Sixteenth;
}

void P6Clock::setSyncMode(ClockSyncMode mode) noexcept
{
    syncMode_ = mode;
    midiBoundaryPending_ = false;
    if (mode == ClockSyncMode::HostPpq)
        hostAnchorSeen_ = false;
    if (mode == ClockSyncMode::MidiClock) {
        midiPulseIndex_ = 0;
        midiClockSeen_ = false;
        midiSamplesSincePulse_ = 0;
        midiTempoIntervalSeen_ = false;
    }
}

void P6Clock::setRunning(bool running, bool restartOnStart)
{
    if (running && !running_ && restartOnStart)
        restart(true);
    running_ = running;
}

void P6Clock::restart(bool fireImmediately)
{
    stepIndex_ = 0;
    midiPulseIndex_ = 0;
    midiBoundaryPending_ = false;
    // restart(false) follows a note already fired by the free-running arp.
    lastIntervalClocks_ = intervalClocks(false);
    nextOffbeat_ = !fireImmediately;
    samplesUntilNext_ = fireImmediately ? 0.0 : sampleRate_ * 60.0 / bpm_ * (lastIntervalClocks_ / 24.0);
}

double P6Clock::nominalStepSamples() const noexcept
{
    const auto info = clockDivisionInfo(division_);
    return sampleRate_ * (60.0 / std::max(1.0, bpm_)) * info.quarterNotesPerStep;
}

std::uint32_t P6Clock::midiClocksPerStep() const noexcept
{
    const double clocks = 24.0 * clockDivisionInfo(division_).quarterNotesPerStep;
    return static_cast<std::uint32_t>(std::max(1.0, std::round(clocks)));
}

std::uint32_t P6Clock::intervalClocks(bool offbeat) const noexcept
{
    const auto nominal = midiClocksPerStep();
    if (!clockDivisionInfo(division_).swing)
        return nominal;
    // Triplet swing. Both divisions fit the 24 PPQN grid exactly.
    const auto shortPart = (2u * nominal) / 3u;
    return offbeat ? shortPart : 2u * nominal - shortPart;
}

double P6Clock::alignToHostPpq(double ppq, double bpm, bool playing)
{
    syncMode_ = ClockSyncMode::HostPpq;
    hostAnchorSeen_ = true;
    setBpm(bpm);
    running_ = playing;
    midiBoundaryPending_ = false;
    if (!playing)
        return ppq;

    const auto info = clockDivisionInfo(division_);
    const double stepQn = info.quarterNotesPerStep;
    if (!(stepQn > 0.0) || !std::isfinite(ppq)) {
        samplesUntilNext_ = 0.0;
        return ppq;
    }
    // Locate the preceding edge in a pair, including negative pre-roll.
    // Derive parity from absolute transport time on every block and loop.
    const double period = info.swing ? 2.0 * stepQn : stepQn;
    double phase = std::fmod(ppq, period);
    if (phase < 0.0)
        phase += period;
    const double first = intervalClocks(false) / 24.0;
    const bool afterOffbeat = info.swing && phase >= first;
    if (afterOffbeat)
        phase -= first;
    const double interval = afterOffbeat ? period - first : first;
    // A boundary can fall between the final sample of one host block and the
    // first sample of the next. The host PPQ at that next block is already
    // slightly past the grid; snap that sub-sample overshoot to its first
    // playable sample instead of silently skipping the entire step.
    const double quarterNotesPerSample = bpm_ / (60.0 * sampleRate_);
    // Use the same rounding allowance at both ends of a sample. Otherwise
    // PPQ rounding can replay the preceding sample's tick on a block boundary.
    constexpr double gridTolerance = 1.0e-9;
    const bool justCrossed = phase + gridTolerance < quarterNotesPerSample;
    const double distance = justCrossed ? -phase : interval - phase;
    nextOffbeat_ = info.swing && (justCrossed ? afterOffbeat : !afterOffbeat);
    // Carry fractional overshoot into the following interval, even when the
    // first playable sample falls at the start of this block.
    const double remaining = (distance - gridTolerance) / quarterNotesPerSample;
    samplesUntilNext_ = info.swing ? remaining : std::max(0.0, remaining);
    const double index = info.swing
        ? 2.0 * std::floor(ppq / period) + (afterOffbeat ? 1.0 : 0.0)
        : std::floor(ppq / stepQn);
    stepIndex_ = static_cast<std::uint64_t>(std::max(0.0, index));
    return ppq + distance;
}

void P6Clock::midiStart() noexcept
{
    if (syncMode_ != ClockSyncMode::MidiClock)
        return;
    running_ = true;
    midiPulseIndex_ = 0;
    stepIndex_ = 0;
    midiBoundaryPending_ = false;
    midiClockSeen_ = false;
    midiSamplesSincePulse_ = 0;
    midiTempoIntervalSeen_ = false;
}

void P6Clock::midiContinue() noexcept
{
    if (syncMode_ == ClockSyncMode::MidiClock) {
        running_ = true;
        midiClockSeen_ = false;
        midiSamplesSincePulse_ = 0;
        midiTempoIntervalSeen_ = false;
    }
}

void P6Clock::midiStop() noexcept
{
    if (syncMode_ == ClockSyncMode::MidiClock)
        running_ = false;
}

void P6Clock::observeMidiInterval(double samples) noexcept
{
    // Estimate rate only. Step boundaries still use the incoming F8 pulses.
    const double scale = sampleRate_ * 60.0 / 24.0;
    // Allow timing jitter near the supported endpoints, clamp only after
    // averaging periods. Do not feed a transport gap into the window.
    if (samples < 0.8 * scale / 250.0 || samples > 1.2 * scale / 30.0) {
        pendingInterval_ = 0.0;
        return;
    }

    if (!midiTempoIntervalSeen_) {
        midiCount_ = midiNext_ = 0;
        midiSum_ = pendingInterval_ = 0.0;
    } else {
        const double mean = midiSum_ / midiCount_;
        if (std::abs(samples - mean) > mean * 0.15) {
            // A single lost pulse looks exactly like half tempo. Wait for
            // confirmation before replacing the current estimate.
            if (pendingInterval_ == 0.0 ||
                std::abs(samples - pendingInterval_) > pendingInterval_ * 0.15) {
                pendingInterval_ = samples;
                return;
            }
            midiIntervals_[0] = pendingInterval_;
            midiSum_ = pendingInterval_;
            midiCount_ = midiNext_ = 1;
        } else if (midiCount_ >= 3 && std::abs(samples - mean) > mean * 0.01) {
            // A small clean tempo change need not wait for the full window.
            // One sample of tolerance accommodates fractional pulse periods.
            const auto size = midiIntervals_.size();
            const double last = midiIntervals_[(midiNext_ + size - 1) % size];
            const double prev = midiIntervals_[(midiNext_ + size - 2) % size];
            if (std::abs(samples - last) <= 1.0 && std::abs(samples - prev) <= 1.0) {
                midiIntervals_[0] = prev;
                midiIntervals_[1] = last;
                midiSum_ = prev + last;
                midiCount_ = midiNext_ = 2;
            }
        }
    }
    pendingInterval_ = 0.0;
    if (midiCount_ == midiIntervals_.size())
        midiSum_ -= midiIntervals_[midiNext_];
    else
        ++midiCount_;
    midiIntervals_[midiNext_] = samples;
    midiNext_ = (midiNext_ + 1) % midiIntervals_.size();
    midiSum_ += samples;
    bpm_ = std::clamp(scale * midiCount_ / midiSum_, 30.0, 250.0);
    midiTempoIntervalSeen_ = true;
}

void P6Clock::midiTimingClock() noexcept
{
    if (syncMode_ != ClockSyncMode::MidiClock)
        return;

    if (midiClockSeen_ && midiSamplesSincePulse_ > 0u)
        observeMidiInterval(static_cast<double>(midiSamplesSincePulse_));

    midiSamplesSincePulse_ = 0;
    midiClockSeen_ = true;
    if (!running_)
        return;

    const auto phase = midiPulseIndex_ % (2u * midiClocksPerStep());
    if (phase == 0 || phase == intervalClocks(false)) {
        lastIntervalClocks_ = intervalClocks(phase != 0);
        midiBoundaryPending_ = true;
    }
    ++midiPulseIndex_;
}

bool P6Clock::tick()
{
    // Count sample distance between MIDI Timing Clock bytes even while stopped;
    // some devices continue sending F8 while transport is idle.
    if (syncMode_ == ClockSyncMode::MidiClock && midiClockSeen_)
        ++midiSamplesSincePulse_;

    if (!running_)
        return false;

    if (syncMode_ == ClockSyncMode::MidiClock) {
        const bool fired = midiBoundaryPending_;
        midiBoundaryPending_ = false;
        if (fired)
            ++stepIndex_;
        return fired;
    }

    bool fired = false;
    if (samplesUntilNext_ <= 1.0e-12) {
        fired = true;
        ++stepIndex_;
        lastIntervalClocks_ = intervalClocks(nextOffbeat_);
        nextOffbeat_ = !nextOffbeat_;
        samplesUntilNext_ += sampleRate_ * 60.0 / bpm_ * (lastIntervalClocks_ / 24.0);
    }
    samplesUntilNext_ -= 1.0;
    return fired;
}

} // namespace p6
