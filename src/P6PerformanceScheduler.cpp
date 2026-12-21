#include "p6/P6PerformanceScheduler.h"

#include <algorithm>

namespace p6 {

void P6PerformanceScheduler::prepare(double sampleRate)
{
    nextHostEdge_.reset();
    clock_.prepare(sampleRate);
    engine_.setPerformanceBpm(clock_.bpm());
    updateClockRunning(true);
}

void P6PerformanceScheduler::loadPatch(const P6PatchState& patch,
                                       const MapperCalibration& calibration)
{
    engine_.loadPatch(patch, calibration);
    const auto mapped = mapPatchToDSP(patch, calibration);

    releaseArpNote();
    releaseSequenceNotes();
    sequencePlaying_ = false;

    arpeggiator_.clear();
    harmony_.restart();
    arpeggiator_.setMode(static_cast<ArpMode>(mapped.arpMode));
    arpeggiator_.setOctaves(static_cast<std::uint8_t>(mapped.arpRange + 1));
    arpEnabled_ = mapped.arpOn;

    if (!clock_.hasExternalTempo()) setClockBpm(mapped.clockBpm);
    clock_.setDivision(static_cast<ClockDivision>(mapped.clockDivision));
    restartPerformanceClock(true);

    sequencer_.loadPatch(patch);
    updateClockRunning(false);
}

void P6PerformanceScheduler::updatePatch(const P6PatchState& patch,
                                         const MapperCalibration& calibration)
{
    engine_.updatePatch(patch, calibration);
    const auto mapped = mapPatchToDSP(patch, calibration);

    arpeggiator_.setMode(static_cast<ArpMode>(mapped.arpMode));
    arpeggiator_.setOctaves(static_cast<std::uint8_t>(mapped.arpRange + 1));
    if (arpEnabled_ != mapped.arpOn)
        setArpeggiatorEnabled(mapped.arpOn);

    if (!clock_.hasExternalTempo()) setClockBpm(mapped.clockBpm);
    clock_.setDivision(static_cast<ClockDivision>(mapped.clockDivision));
    sequencer_.updatePatch(patch);
    updateClockRunning(false);
}

void P6PerformanceScheduler::restartPerformanceClock(bool fireImmediately)
{
    // Switching between arp and sequence must not turn the middle of an
    // externally anchored swing pair into a new downbeat.
    if (clockDivisionInfo(clock_.division()).swing &&
        ((clock_.syncMode() == ClockSyncMode::HostPpq && clock_.hostAnchorSeen()) ||
         clock_.syncMode() == ClockSyncMode::MidiClock))
        return;
    clock_.restart(fireImmediately);
    if (!fireImmediately && clockDivisionInfo(clock_.division()).swing)
        harmony_.advance(clock_.lastIntervalClocks());
}

void P6PerformanceScheduler::updateClockRunning(bool restartOnStart)
{
    bool shouldRun = sequencePlaying_ || arpEnabled_;
    if (clock_.syncMode() == ClockSyncMode::MidiClock) {
        // Follow the external pair even when Play is engaged between pulses.
        shouldRun = shouldRun || clockDivisionInfo(clock_.division()).swing;
        if (midiStartStopEnabled_)
            shouldRun = shouldRun && midiTransportRunning_;
    }
    clock_.setRunning(shouldRun, restartOnStart);
}

void P6PerformanceScheduler::setClockSyncMode(ClockSyncMode mode)
{
    if (mode != clock_.syncMode()) {
        nextHostEdge_.reset();
        harmony_.cancelResolution();
    }
    clock_.setSyncMode(mode);
    if (mode == ClockSyncMode::MidiClock)
        midiTransportRunning_ = false;
    updateClockRunning(false);
}

void P6PerformanceScheduler::setMidiStartStopEnabled(bool enabled)
{
    midiStartStopEnabled_ = enabled;
    updateClockRunning(false);
}

void P6PerformanceScheduler::midiClockStart()
{
    if (!midiStartStopEnabled_)
        return;
    midiTransportRunning_ = true;
    harmony_.restart();
    clock_.midiStart();
    updateClockRunning(false);
}

void P6PerformanceScheduler::midiClockContinue()
{
    if (!midiStartStopEnabled_)
        return;
    midiTransportRunning_ = true;
    clock_.midiContinue();
    updateClockRunning(false);
}

void P6PerformanceScheduler::midiClockStop()
{
    if (!midiStartStopEnabled_)
        return;
    midiTransportRunning_ = false;
    clock_.midiStop();
    // A stopped clock has no next boundary to release the generated notes.
    // Preserve the held keys/latch so Continue can resume the performance.
    releaseArpNote();
    releaseSequenceNotes();
}

void P6PerformanceScheduler::stopDirectPhysicalKeys()
{
    for (std::size_t i = 0; i < arpeggiator_.physicalKeyCount(); ++i) {
        const int note = arpeggiator_.physicalNote(i);
        if (note >= 0)
            engine_.detachLiveKey(note);
    }
}

void P6PerformanceScheduler::restoreDirectPhysicalKeys()
{
    for (std::size_t i = 0; i < arpeggiator_.physicalKeyCount(); ++i) {
        const int note = arpeggiator_.physicalNote(i);
        if (note >= 0)
            engine_.noteOnOwned(note, arpeggiator_.physicalVelocity(i), 0);
    }
}

void P6PerformanceScheduler::noteOn(int midiNote, double velocity01)
{
    midiNote = std::clamp(midiNote, 0, 127);
    velocity01 = std::clamp(velocity01, 0.0, 1.0);

    const bool firstPhysicalKey = arpeggiator_.physicalKeyCount() == 0;
    if (firstPhysicalKey)
        engine_.resetSyncedLfoPhase();

    arpeggiator_.noteOn(midiNote, velocity01);

    if (sequencePlaying_) {
        engine_.noteOnOwned(midiNote, velocity01, 0);
        return;
    }

    if (!arpEnabled_) {
        engine_.noteOnOwned(midiNote, velocity01, 0);
        return;
    }

    if (!arpBeatSync_) {
        const bool externalReady = clock_.syncMode() == ClockSyncMode::Internal
            || (clock_.syncMode() == ClockSyncMode::HostPpq && clock_.running() && clock_.hostAnchorSeen())
            || (clock_.syncMode() == ClockSyncMode::MidiClock && clock_.running() && clock_.midiClockSeen());
        if (externalReady) {
            fireArpStep();
            // Only the free-running clock starts a fresh interval at key-on.
            // Restarting MIDI clock also resets its pulse index and shifts the
            // grid whenever a note is played between F8 messages.
            if (clock_.syncMode() == ClockSyncMode::Internal) {
                clock_.restart(false);
                harmony_.advance(clock_.lastIntervalClocks());
            }
        }
    }
}

void P6PerformanceScheduler::noteOff(int midiNote)
{
    midiNote = std::clamp(midiNote, 0, 127);
    arpeggiator_.noteOff(midiNote);

    // A beat-synced note may otherwise remain held forever after the final
    // key-up if the external transport stops before another clock edge.
    if (arpEnabled_ && arpeggiator_.empty())
        releaseArpNote();

    if (sequencePlaying_) {
        engine_.noteOffOwned(midiNote, 0);
        return;
    }

    if (!arpEnabled_) {
        engine_.noteOffOwned(midiNote, 0);
        return;
    }

    if (!arpBeatSync_) {
        const bool externalReady = clock_.syncMode() == ClockSyncMode::Internal
            || (clock_.syncMode() == ClockSyncMode::HostPpq && clock_.running() && clock_.hostAnchorSeen())
            || (clock_.syncMode() == ClockSyncMode::MidiClock && clock_.running() && clock_.midiClockSeen());
        if (arpeggiator_.empty()) {
            releaseArpNote();
        } else if (externalReady) {
            fireArpStep();
            if (clock_.syncMode() == ClockSyncMode::Internal) {
                clock_.restart(false);
                harmony_.advance(clock_.lastIntervalClocks());
            }
        }
    }
}

void P6PerformanceScheduler::allNotesOff()
{
    arpeggiator_.clear();
    harmony_.restart();
    releaseArpNote();
    releaseSequenceNotes();
    engine_.allNotesOff();
}

void P6PerformanceScheduler::setArpeggiatorEnabled(bool enabled)
{
    if (arpEnabled_ == enabled)
        return;
    harmony_.restart();

    // SEQ owns the clock and physical keys play directly until it stops.
    // Remember the requested arp mode without disturbing either.
    if (sequencePlaying_) {
        arpEnabled_ = enabled;
        arpCharacterStep_ = -1;
        if (enabled) {
            arpeggiator_.resetStep();
            arpCharacter_.reset();
        }
        return;
    }

    if (enabled) {
        stopDirectPhysicalKeys();
        releaseArpNote();
        arpeggiator_.resetStep();
        arpCharacter_.reset();
        arpCharacterStep_ = -1;
        arpEnabled_ = true;
        const bool externalReady = clock_.syncMode() == ClockSyncMode::Internal
            || (clock_.syncMode() == ClockSyncMode::HostPpq && clock_.running() && clock_.hostAnchorSeen())
            || (clock_.syncMode() == ClockSyncMode::MidiClock && clock_.running() && clock_.midiClockSeen());
        const bool fireNow = !arpBeatSync_ && !arpeggiator_.empty() && externalReady;
        if (fireNow)
            fireArpStep();
        restartPerformanceClock(!fireNow);
    } else {
        releaseArpNote();
        arpCharacterStep_ = -1;
        arpEnabled_ = false;
        restoreDirectPhysicalKeys();
        restartPerformanceClock(true);
    }
    updateClockRunning(false);
}

void P6PerformanceScheduler::setArpMode(ArpMode mode)
{
    arpeggiator_.setMode(mode);
}

void P6PerformanceScheduler::setArpOctaves(std::uint8_t octaves)
{
    arpeggiator_.setOctaves(octaves);
}

void P6PerformanceScheduler::setArpHold(bool enabled)
{
    arpeggiator_.setHold(enabled);
    // The external clock may never deliver another edge after unlatching.
    if (arpeggiator_.empty())
        releaseArpNote();
}

void P6PerformanceScheduler::releaseArpNote()
{
    if (activeArpNote_ < 0)
        return;
    engine_.noteOffOwned(activeArpNote_, kArpOwner);
    activeArpNote_ = -1;
}

void P6PerformanceScheduler::fireArpStep()
{
    if (sequencePlaying_ || !arpEnabled_)
        return;

    releaseArpNote();
    const auto next = arpeggiator_.next();
    if (!next)
        return;

    const auto character = arpCharacter_.next();
    arpCharacterStep_ = character.index;
    if (!character.play)
        return;
    activeArpNote_ = harmony_.play(next->note, arpeggiator_, arpCharacter_);
    engine_.noteOnOwned(activeArpNote_, std::clamp(next->velocity * character.velocityScale * harmony_.velocityScale(), 0.0, 1.0), kArpOwner);
}

void P6PerformanceScheduler::releaseSequenceNotes()
{
    for (std::size_t i = 0; i < activeSequenceCount_; ++i)
        engine_.noteOffOwned(activeSequenceNotes_[i], kSeqOwner);
    activeSequenceCount_ = 0;
}

void P6PerformanceScheduler::fireSequenceStep()
{
    if (!sequencePlaying_)
        return;

    releaseSequenceNotes();
    const auto step = sequencer_.nextStep();
    for (std::size_t i = 0; i < step.count; ++i) {
        engine_.noteOnOwned(step.notes[i], step.velocities[i], kSeqOwner);
        activeSequenceNotes_[activeSequenceCount_++] = step.notes[i];
    }
}

void P6PerformanceScheduler::setSequencePlaying(bool playing)
{
    if (sequencePlaying_ == playing)
        return;
    harmony_.restart();

    if (playing) {
        releaseArpNote();
        if (arpEnabled_)
            restoreDirectPhysicalKeys();
        sequencePlaying_ = true;
        sequencer_.reset();
        restartPerformanceClock(true);
    } else {
        releaseSequenceNotes();
        if (arpEnabled_)
            stopDirectPhysicalKeys();
        sequencePlaying_ = false;
        const bool externalReady = clock_.syncMode() == ClockSyncMode::Internal
            || (clock_.syncMode() == ClockSyncMode::HostPpq && clock_.running() && clock_.hostAnchorSeen())
            || (clock_.syncMode() == ClockSyncMode::MidiClock && clock_.running() && clock_.midiClockSeen());
        const bool fireArpNow = arpEnabled_ && !arpBeatSync_ && !arpeggiator_.empty() && externalReady;
        if (fireArpNow)
            fireArpStep();
        restartPerformanceClock(!fireArpNow);
    }
    updateClockRunning(false);
}

StereoSample P6PerformanceScheduler::process()
{
    if (clock_.tick()) {
        if (nextHostEdge_)
            *nextHostEdge_ += clock_.lastIntervalClocks() / 24.0;
        if (sequencePlaying_)
            fireSequenceStep();
        else if (arpEnabled_) {
            fireArpStep();
            harmony_.advance(clock_.lastIntervalClocks());
        }
    }
    return engine_.process();
}

} // namespace p6
