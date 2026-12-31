#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "p6/P6Engine.h"
#include "p6/P6PerformanceScheduler.h"
#include "p6/P6MidiRouter.h"
#include "p6/P6PatchState.h"
#include "p6/P6Sequence.h"
#include "p6/ParameterMapper.h"
#include "p6/VersionedEditMailbox.h"
#include "CharacterFx.h"
#include "RealtimeSnapshotMailbox.h"
#include "OutputStage.h"
#include "ArpCharacterParameters.h"
#include "PresetBankCodec.h"
#include "ui/ParameterPresentation.h"

#include <array>
#include <atomic>
#include <mutex>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

class P6AudioProcessor final : public juce::AudioProcessor, private juce::Timer
{
public:
    P6AudioProcessor();
    ~P6AudioProcessor() override;

    void prepareToPlay (double sampleRate, int maximumExpectedSamplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    // Two serial 1 s delays at maximum feedback (.92) can each take
    // about 83 seconds to decay by 60 dB, in addition to the voice release.
    double getTailLengthSeconds() const override { return 180.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Non-realtime import/export API for the future preset browser. SysEx is
    // deliberately not decoded in processBlock(), because the codec owns
    // strings/vectors and is not an audio-thread operation.
    bool loadSysex (std::span<const std::uint8_t> bytes, juce::String& error);
    std::vector<std::uint8_t> exportEditBuffer();

    // Non-realtime preset operations. Browsing changes musical state only.
    p6plugin::WrapperState presetSnapshot();
    static p6plugin::WrapperState factoryInitPreset();
    void loadMusicalPreset(const p6plugin::WrapperState&,const juce::String& id,const juce::String& name);
    void adoptPreset(const juce::String& id,const juce::String& name,const p6plugin::WrapperState* baseline=nullptr);
    bool presetDirty();
    bool matchesPreset(const juce::String& id, const p6plugin::WrapperState& source) const;
    juce::String activePresetId() const;
    juce::String activePresetName() const;
    juce::AudioProcessorValueTreeState& parameters() noexcept { return apvts_; }
    const p6::P6PatchState& canonicalPatchUnsafeForAudioThread() const noexcept { return patch_; }
    p6plugin::ui::ParameterContext parameterPresentationContext() const
    {
        return {selectedCalibration(),apvts_.getRawParameterValue("nrpn_0091")->load()>=.5f};
    }
    void setTubeView(unsigned mode) noexcept { tubeView_.store(mode,std::memory_order_relaxed); }
    bool readTubeFrame(p6plugin::TubeFrame& frame,std::uint32_t& generation) const noexcept
    { return character_.readTubeFrame(frame,generation); }
    float characterExcitation() const noexcept { return characterExcitation_.load(std::memory_order_relaxed); }
    // Never return a torn audio frame: all 8 device meters and 64 scope
    // samples come from the same completed processBlock publication.
    [[nodiscard]] bool readCharacterTelemetry(
        p6plugin::CharacterTelemetry& out,std::uint32_t& revision) const noexcept
    {
        return characterTelemetryMailbox_.tryRead(out,revision);
    }
    p6plugin::CharacterTelemetry characterTelemetry() const noexcept
    {
        p6plugin::CharacterTelemetry result{};
        std::uint32_t revision{};
        (void)readCharacterTelemetry(result,revision);
        return result;
    }
    int selectedCharacterType() const noexcept;
    void selectCharacterType(int);
    unsigned characterTelemetryRevision() const noexcept { return characterTelemetryMailbox_.revision(); }
    p6plugin::OutputReadings consumeOutputReadings() noexcept;
    int activeOversampling() const noexcept { return activeOversampling_.load(std::memory_order_relaxed); }
    void resetOutputClips() noexcept { outputClips_.store(0,std::memory_order_relaxed); }
    unsigned outputRevision() const noexcept { return outputRevision_.load(std::memory_order_relaxed); }
    int arpPlaybackStep() const noexcept { return arpPlaybackStep_.load(std::memory_order_relaxed); }
    int sequencePlaybackStep() const noexcept { return sequencePlaybackStep_.load(std::memory_order_relaxed); }
    std::uint32_t sequenceRevision() const noexcept { return sequenceRevision_.load(std::memory_order_acquire); }
    p6::P6Sequence sequenceSnapshot();
    // Audition only. The WebView restores all tracks when it closes.
    void setSequenceTrackMask(unsigned mask) noexcept { sequenceMask_.store(mask & 63u, std::memory_order_relaxed); }
    bool editSequenceCell(int track,int step,int note,int velocity);
    std::array<p6::MidiMonitorEvent,2> recentMidiEvents() const noexcept { return midiRouter_.recentMidiEvents(); }
    auto bendTrace() const noexcept { return midiRouter_.bendTrace(); }
    float appliedBend() const noexcept { return appliedBend_.load(std::memory_order_relaxed); }
    float bendRange() const noexcept { return bendRange_.load(std::memory_order_relaxed); }
    int midiPitchBendRaw14() const noexcept { return midiRouter_.pitchBendRaw14(); }
    unsigned midiPitchBendRevision() const noexcept { return midiRouter_.pitchBendRevision(); }

private:
    struct StateUpdateGuard {
        explicit StateUpdateGuard(P6AudioProcessor&);
        ~StateUpdateGuard();
        P6AudioProcessor& owner;
        std::unique_lock<std::recursive_mutex> writer;
    };

    struct HostBinding
    {
        std::uint16_t nrpn{};
        std::atomic<float>* value{};
    };

    enum class ClockSource : int { Internal = 0, Host = 1, Midi = 2 };
    enum class CalibrationProfile : int { Default = 0, ReferenceA09 = 1 };

    static p6::P6PatchState makeInitPatch();
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout (const p6::P6PatchState& defaults);
    static juce::String hardwareParameterID (std::uint16_t nrpn);
    static int rawValueFor (const p6::P6PatchState&, std::uint16_t nrpn, int fallback = 0);

    void initialiseBindings();
    void syncHostParametersFromPatch (const p6::P6PatchState& source);
    bool applyHostParameterChangesToPatch (p6::P6PatchState& target, bool updateBindingCache,
                                           p6::P6PatchState* mirrorTarget = nullptr);
    void invalidateMidiMirrorsForUnobservedHostChanges() noexcept;
    void applyRuntimeControls (bool force = false);
    void applyHostTransport();
    void handleMidiMessage (const juce::MidiMessageMetadata& metadata);
    void timerCallback() override;
    void queueNrpnMirror (p6::NrpnUpdate update) noexcept;
    void drainSequenceNrpnToCanonical(); // Requires patchLock_.
    void drainPendingNrpnToCanonical (bool mirrorHost);
    void clearPendingNrpn() noexcept;
    p6::MapperCalibration selectedCalibration() const;
    int selectedOversampling() const;
    ClockSource selectedClockSource() const;

    // patch_ is owned by the host/UI side. audioPatch_ is owned by the audio
    // thread so MIDI NRPN edits never race state save/load or the editor.
    p6::P6PatchState patch_;
    std::uint8_t presetAttenuation_{}; // protected by patchLock_
    bool tubeVintage_{true}; // v17, protected by patchLock_
    bool tubeAttack_{true}; // v16, protected by patchLock_
    std::atomic<unsigned> tubeView_{};
    bool tubeHeadroom_{true}; // v15, protected by patchLock_
    bool matchedLevel_{true}; // protected by patchLock_
    p6::P6PatchState audioPatch_;
    p6::P6Engine engine_;
    p6::MapperCalibration audioCalibration_{};
    p6plugin::CharacterFx character_;
    p6plugin::OutputStage output_;
    std::atomic<float>* masterDb_{};
    std::atomic<float>* outputProtection_{};
    std::atomic<float>* midiInputChannel_{};
    std::array<std::atomic<float>*,p6::P6Engine::Behavior::Count> analogParameters_{};
    std::atomic<float>* plasmaMode_{};
    std::atomic<float>* arpCharacterEnabled_{};
    std::atomic<float> *arpStyle_{}, *arpKey_{}, *arpLength_{};
    std::atomic<float>* arpTension_{};
    std::atomic<float>* arpCharacterMotion_{};
    std::atomic<float>* arpCharacterRhythm_{};
    std::atomic<float>* arpCharacterFreeze_{};
    std::array<std::atomic<float>*,8> arpSteps_{};
    std::atomic<int> arpPlaybackStep_{-1};
    std::atomic<int> sequencePlaybackStep_{-1};
    std::atomic<unsigned> sequenceMask_{63};
    std::atomic<std::uint32_t> sequenceRevision_{1};
    std::atomic<bool> sequenceEditPending_{false};
    std::atomic<std::uint32_t> arpVariationSeed_{0x735a2d97u},arpRestoreSeed_{0x735a2d97u},arpRestoreRevision_{};
    std::uint32_t appliedArpRestoreRevision_{};
    std::array<std::atomic<float>,2> outputPeak_{},outputRms_{},preMasterPeak_{};
    std::atomic<unsigned> outputClips_{},outputRevision_{};
    std::atomic<float> characterExcitation_{};
    // Single producer on the audio thread; bounded, lock-free snapshot
    // handoff to the message thread. No separate per-field atomics.
    p6plugin::RealtimeSnapshotMailbox<p6plugin::CharacterTelemetry>
        characterTelemetryMailbox_{};
    static_assert(std::atomic<unsigned>::is_always_lock_free);
    std::atomic<float>* customType_{};
    std::atomic<float>* rotaryEnable_{};
    std::array<std::atomic<float>*,5> rotaryParams_{};
    std::array<std::array<std::atomic<float>*,7>,4> customParameters_{};
    std::array<std::atomic<float>*, 7> tubeParameters_{};
    std::array<std::atomic<float>*, 4> characterParameters_{};
    p6::P6PerformanceScheduler scheduler_ { engine_ };
    p6::P6MidiRouter midiRouter_{};
    juce::AudioProcessorValueTreeState apvts_;
    std::vector<std::uint8_t> captureSound();
    mutable juce::CriticalSection presetIdentityLock_; // host/UI only, never audio
    std::vector<std::uint8_t> presetBaseline_;
    juce::String activePresetId_,activePresetName_;
    std::vector<HostBinding> bindings_;
    std::array<std::atomic<int>, 1024> hostObservedRaw_{};

    // Audio-thread MIDI edits are published with a generation. Host automation
    // advances the same per-parameter generation, so an older delayed MIDI
    // mirror can never overwrite a newer DAW edit on the message thread.
    p6::VersionedEditMailbox<1024> nrpnMailbox_{};
    p6::VersionedEditMailbox<1> sequencePlayMailbox_{};
    std::atomic<int> hostSequencePlayObserved_ {0};

    // Writers may notify the host without holding the audio gate. The audio
    // thread only tries the gate and retains its previous coherent snapshot
    // while a restore/import is in progress.
    std::recursive_mutex stateWriterMutex_;
    unsigned stateUpdateDepth_{};
    std::atomic<bool> stateUpdateInProgress_{};
    juce::SpinLock stateUpdateGate_;
    mutable juce::SpinLock patchLock_;
    std::atomic<bool> fullPatchLoadPending_ { true };
    bool prepared_{};
    double sampleRate_{48000.0};

    // Cached wrapper-only controls. Hardware-program bytes remain canonical in
    // patch_; these values intentionally live outside the SysEx payload.
    std::atomic<float> appliedBend_{},bendRange_{};
    std::atomic<int> activeOversampling_{0};
    ClockSource clockSource_{ClockSource::Host};
    bool midiStartStop_{true};
    bool arpHold_{};
    bool arpBeatSync_{};
    p6::SlopMode slopMode_{p6::SlopMode::Standard};
    bool sonicActive_{};
    bool mixer02Active_{};
    CalibrationProfile calibrationProfile_{CalibrationProfile::Default};
    std::atomic<bool> sequencePlay_ {false};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (P6AudioProcessor)
};
