#include "PluginProcessor.h"
#include "PluginStateCodec.h"
#include "PluginEditor.h"
#if defined(P6_USE_WEB_UI) && P6_USE_WEB_UI
#include "ui/web/ProphecYWebEditor.h"
#endif

#include "p6/NrpnCodec.h"
#include "p6/ParameterRegistry.h"
#include "p6/ProgramLayout.h"
#include "p6/SysexCodec.h"
#include "p6/P6Sequence.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace
{
constexpr std::array<std::uint16_t, 4> kSequenceControlNrpns { 168, 169, 170, 171 };
constexpr const char* kOversamplingID = "wrapper_oversampling";
constexpr const char* kClockSourceID = "wrapper_clock_source";
constexpr const char* kMidiStartStopID = "wrapper_midi_start_stop";
constexpr const char* kArpHoldID = "wrapper_arp_hold";
constexpr const char* kArpBeatSyncID = "wrapper_arp_beat_sync";
constexpr const char* kSlopModeID = "wrapper_slop_mode";
constexpr const char* kMixer02ID = "wrapper_sonic_mixer_02";
constexpr const char* kSonicID = "wrapper_sonic_alpha_01";
constexpr const char* kCalibrationID = "wrapper_calibration";
constexpr const char* kSequencePlayID = "runtime_sequence_play";

void setRaw (p6::P6PatchState& patch, std::uint16_t nrpn, std::uint16_t value)
{
    p6::applyRawNrpn (patch, { nrpn, value });
}

std::uint8_t clampByte (int v)
{
    return static_cast<std::uint8_t> (std::clamp (v, 0, 255));
}

constexpr std::size_t kRealtimeRawParameterCapacity = 1024;

void reserveRealtimePatchStorage (p6::P6PatchState& patch)
{
    patch.rawParameters.reserve (kRealtimeRawParameterCapacity);
    patch.name.reserve (p6::SysexCodec::kPatchNameLength);
}

void copyPatchIntoRealtimeStorage (p6::P6PatchState& dst, const p6::P6PatchState& src)
{
    // The audio copy deliberately does not need the display name. All fixed
    // state is trivially assigned; rawParameters are pushed into a capacity
    // reserved before audio starts, so this path does not grow the vector.
    dst.bank = src.bank;
    dst.program = src.program;
    dst.osc1 = src.osc1;
    dst.osc2 = src.osc2;
    dst.subLevel = src.subLevel;
    dst.noiseLevel = src.noiseLevel;
    dst.mixerDrive = src.mixerDrive;
    dst.highPass = src.highPass;
    dst.lowPass = src.lowPass;
    dst.ampEnv = src.ampEnv;
    dst.polyMod = src.polyMod;
    dst.lfo = src.lfo;
    dst.performance = src.performance;
    dst.rawPayload = src.rawPayload;
    dst.rawParameters.clear();
    for (const auto& raw : src.rawParameters)
    {
        if (dst.rawParameters.size() >= dst.rawParameters.capacity())
            break; // should be unreachable for the supported NRPN namespace
        dst.rawParameters.push_back (raw);
    }
}

} // namespace

P6AudioProcessor::StateUpdateGuard::StateUpdateGuard(P6AudioProcessor& processor)
    : owner(processor),writer(processor.stateWriterMutex_)
{
    if(owner.stateUpdateDepth_++==0) {
        owner.stateUpdateInProgress_.store(true,std::memory_order_release);
        // Wait for a control snapshot already in progress before publishing
        // partial APVTS changes. This wait is on the state writer, never audio.
        const juce::SpinLock::ScopedLockType barrier(owner.stateUpdateGate_);
    }
}
P6AudioProcessor::StateUpdateGuard::~StateUpdateGuard()
{
    if(--owner.stateUpdateDepth_==0)owner.stateUpdateInProgress_.store(false,std::memory_order_release);
}

P6AudioProcessor::P6AudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      patch_ (makeInitPatch()),
      audioPatch_ (patch_),
      apvts_ (*this, nullptr, "P6_PARAMETERS", createParameterLayout (patch_))
{
    reserveRealtimePatchStorage (patch_);
    reserveRealtimePatchStorage (audioPatch_);
    clearPendingNrpn();
    for (auto& value : hostObservedRaw_) value.store (0, std::memory_order_relaxed);
    initialiseBindings();
    for(std::size_t i=0;i<tubeParameters_.size();++i)
        tubeParameters_[i]=apvts_.getRawParameterValue(p6plugin::kTubeIDs[i]);
    outputProtection_=apvts_.getRawParameterValue(p6plugin::kProtectionID);
    masterDb_=apvts_.getRawParameterValue(p6plugin::kMasterOutputID);
    midiInputChannel_=apvts_.getRawParameterValue(p6plugin::kMidiInputChannelID);
    for (std::size_t i=0; i<analogParameters_.size(); ++i)
        analogParameters_[i]=apvts_.getRawParameterValue(p6plugin::kAnalogIDs[i]);
    plasmaMode_=apvts_.getRawParameterValue(p6plugin::kPlasmaModeID);
    arpCharacterEnabled_=apvts_.getRawParameterValue(p6plugin::kArpCharacterEnabledID);
    arpStyle_=apvts_.getRawParameterValue(p6plugin::kArpStyleID);
    arpKey_=apvts_.getRawParameterValue(p6plugin::kArpKeyID);
    arpLength_=apvts_.getRawParameterValue(p6plugin::kArpLengthID);
    arpTension_=apvts_.getRawParameterValue(p6plugin::kArpTensionID);
    arpCharacterMotion_=apvts_.getRawParameterValue(p6plugin::kArpCharacterMotionID);
    arpCharacterRhythm_=apvts_.getRawParameterValue(p6plugin::kArpCharacterRhythmID);
    arpCharacterFreeze_=apvts_.getRawParameterValue(p6plugin::kArpCharacterFreezeID);
    for(std::size_t i=0;i<arpSteps_.size();++i)arpSteps_[i]=apvts_.getRawParameterValue(p6plugin::kArpStepIDs[i]);
    customType_=apvts_.getRawParameterValue(p6plugin::kCustomTypeID);
    rotaryEnable_=apvts_.getRawParameterValue(p6plugin::kRotaryEnableID);
    for(size_t i=0;i<5;++i)rotaryParams_[i]=apvts_.getRawParameterValue(p6plugin::kRotaryIDs[i]);
    for(std::size_t d=0;d<4;++d)for(std::size_t i=0;i<7;++i)customParameters_[d][i]=apvts_.getRawParameterValue(p6plugin::kCustomIDs[d][i]);
    characterParameters_={apvts_.getRawParameterValue(p6plugin::kCharacterTypeID),
                          apvts_.getRawParameterValue(p6plugin::kCharacterPositionID),
                          apvts_.getRawParameterValue(p6plugin::kCharacterBypassID),
                          apvts_.getRawParameterValue(p6plugin::kCharacterAutoLevelID)};
    syncHostParametersFromPatch (patch_);
    hostSequencePlayObserved_.store (
        apvts_.getRawParameterValue (kSequencePlayID)->load() >= 0.5f ? 1 : 0,
        std::memory_order_relaxed);

    // Poll the lock-free MIDI->host mirror from JUCE's message thread. Using
    // Timer rather than AsyncUpdater is deliberate: JUCE documents that
    // triggerAsyncUpdate() may block when called from a realtime/audio thread.
    adoptPreset("factory-init","Init P6 Core");
    startTimerHz (30);
}

P6AudioProcessor::~P6AudioProcessor()
{
    stopTimer();
}

p6::P6PatchState P6AudioProcessor::makeInitPatch()
{
    p6::P6PatchState patch;
    patch.rawPayload.fill (0);

    // A conservative, immediately playable init patch. Only verified one-byte
    // mappings are written; all unknown payload bytes remain zero/preserved.
    const std::array<std::pair<std::uint16_t, std::uint16_t>, 34> init {{
        {0, 24}, {1, 0}, {2, 110}, {3, 127}, {4, 127},
        {5, 24}, {6, 127}, {7, 0}, {8, 127}, {9, 127}, {10, 0}, {11, 1},
        {27, 0}, {28, 0}, {29, 0}, {30, 0}, {31, 2}, {32, 0}, {33, 0},
        {45, 164}, {46, 0}, {47, 0}, {48, 0}, {49, 0}, {50, 0}, {51, 0}, {52, 0},
        {62, 110}, {63, 0}, {64, 0}, {66, 127}, {67, 0}, {68, 0}, {69, 127}
    }};
    for (const auto [nrpn, value] : init)
        setRaw (patch, nrpn, value);

    setRaw (patch, 70, 20);
    setRaw (patch, 71, 0);
    setRaw (patch, 77, 127);
    setRaw (patch, 78, 0);
    setRaw (patch, 79, 0);
    setRaw (patch, 80, 0);
    setRaw (patch, 81, 0);
    setRaw (patch, 82, 127);
    setRaw (patch, 88, 64);
    setRaw (patch, 89, 0);
    setRaw (patch, 90, 0);
    setRaw (patch, 91, 0);
    setRaw (patch, 109, 127);
    setRaw (patch, 119, 0);
    setRaw (patch, 127, 0);
    setRaw (patch, 135, 0);
    setRaw (patch, 143, 127);
    setRaw (patch, 144, 127);
    setRaw (patch, 156, 0);
    setRaw (patch, 157, 0);
    setRaw (patch, 158, 2);
    setRaw (patch, 160, 0);
    setRaw (patch, 161, 0);
    setRaw (patch, 162, 0);
    setRaw (patch, 163, 6);
    setRaw (patch, 167, 120);

    std::fill (patch.rawPayload.begin() + static_cast<std::ptrdiff_t> (p6::SysexCodec::kPatchNameOffset),
               patch.rawPayload.begin() + static_cast<std::ptrdiff_t> (p6::SysexCodec::kPatchNameOffset + p6::SysexCodec::kPatchNameLength),
               static_cast<std::uint8_t> (' '));
    constexpr char name[] = "Init P6 Core";
    std::copy_n (reinterpret_cast<const std::uint8_t*> (name), sizeof (name) - 1,
                 patch.rawPayload.begin() + static_cast<std::ptrdiff_t> (p6::SysexCodec::kPatchNameOffset));
    patch.name = name;

    p6::populateRawParametersFromPayload (patch);
    setRaw (patch, 168, 0);
    setRaw (patch, 169, 63);
    setRaw (patch, 170, 0);
    setRaw (patch, 171, 0);
    return patch;
}

juce::String P6AudioProcessor::hardwareParameterID (std::uint16_t nrpn)
{
    return "nrpn_" + juce::String (static_cast<int> (nrpn)).paddedLeft ('0', 4);
}

int P6AudioProcessor::rawValueFor (const p6::P6PatchState& patch, std::uint16_t nrpn, int fallback)
{
    for (const auto& raw : patch.rawParameters)
        if (raw.id == nrpn)
            return static_cast<int> (raw.raw);

    if (const auto* serialized = p6::findSerializedByNrpn (nrpn))
        return static_cast<int> (patch.rawPayload[serialized->sysexOffset]);

    return fallback;
}

juce::AudioProcessorValueTreeState::ParameterLayout
P6AudioProcessor::createParameterLayout (const p6::P6PatchState& defaults)
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    for (const auto& serialized : p6::serializedParameterLayout())
    {
        const auto* metadata = p6::findProgramParameter (serialized.nrpn);
        const auto name = metadata != nullptr ? juce::String (metadata->name.data(), metadata->name.size())
                                              : juce::String (serialized.name.data(), serialized.name.size());
        const auto def = std::clamp (rawValueFor (defaults, serialized.nrpn, serialized.minimum),
                                     static_cast<int> (serialized.minimum),
                                     static_cast<int> (serialized.maximum));
        layout.add (std::make_unique<juce::AudioParameterInt> (
            juce::ParameterID { hardwareParameterID (serialized.nrpn), 1 },
            name,
            static_cast<int> (serialized.minimum),
            static_cast<int> (serialized.maximum),
            def));
    }

    for (const auto nrpn : kSequenceControlNrpns)
    {
        const auto* metadata = p6::findProgramParameter (nrpn);
        if (metadata == nullptr)
            continue;
        layout.add (std::make_unique<juce::AudioParameterInt> (
            juce::ParameterID { hardwareParameterID (nrpn), 1 },
            juce::String (metadata->name.data(), metadata->name.size()),
            static_cast<int> (metadata->minimum),
            static_cast<int> (metadata->maximum),
            std::clamp (rawValueFor (defaults, nrpn, metadata->minimum),
                        static_cast<int> (metadata->minimum),
                        static_cast<int> (metadata->maximum))));
    }

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { kOversamplingID, 1 }, "DSP Oversampling",
        juce::StringArray { "1x", "2x", "4x", "8x" }, 1));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { kClockSourceID, 1 }, "Clock Source",
        juce::StringArray { "Internal", "Host PPQ", "MIDI Clock" }, 1));
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { kMidiStartStopID, 1 }, "MIDI Start/Stop", true));
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { kArpHoldID, 1 }, "Arp Hold", false));
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { kArpBeatSyncID, 1 }, "Arp Beat Sync", false));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { kSlopModeID, 1 }, "Slop Model",
        juce::StringArray { "Standard", "Vintage" }, 0));
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { kCalibrationID, 1 }, "Calibration",
        juce::StringArray { "Default", "Reference A v0.9" }, 0));
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { kSequencePlayID, 1 }, "Sequence Play", false));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{p6plugin::kCharacterTypeID,1},"Prophec-y Module",juce::StringArray{"None","Tube"},0));
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{p6plugin::kCharacterPositionID,1},"Prophec-y Position",juce::StringArray{"Start","End"},1));
    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{p6plugin::kCharacterBypassID,1},"Prophec-y Bypass",false));
    for(std::size_t i=0;i<p6plugin::kTubeIDs.size();++i)
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{p6plugin::kTubeIDs[i],1},juce::String("Tube ")+p6plugin::kTubeNames[i],
            juce::NormalisableRange<float>{0.f,1.f,.001f},p6plugin::kFactoryTube[i]));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{p6plugin::kMasterOutputID,1},"Master Output",
        juce::NormalisableRange<float>{-60.f,0.f,.1f},p6plugin::kNewMasterDb));
    // Append only: legacy choice range and existing host parameter indices stay stable.
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{p6plugin::kCustomTypeID,1},
        "Character Custom Module",juce::StringArray{"Legacy","Plasma","Optical Spring","Ferrofluid","Neon Wavefolder"},0));
    for(std::size_t d=0;d<4;++d)for(std::size_t i=0;i<7;++i)
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{p6plugin::kCustomIDs[d][i],1},
            juce::String(p6plugin::kCharacterNames[d+2])+" "+p6plugin::kCustomNames[d][i],juce::NormalisableRange<float>{0.f,1.f,.001f},p6plugin::kFactoryCustom[d][i]));
    juce::StringArray midiChannels{"Omni"};for(int channel=1;channel<=16;++channel)midiChannels.add(juce::String(channel));
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{p6plugin::kMidiInputChannelID,1},"MIDI Input Channel",midiChannels,0));
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{p6plugin::kPlasmaModeID,1},"Plasma Algorithm",juce::StringArray{"Legacy","Hybrid"},1));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{p6plugin::kArpCharacterEnabledID,1},"Arp Character",false));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{p6plugin::kArpCharacterMotionID,1},"Arp Motion",juce::NormalisableRange<float>{0.f,1.f,.001f},0.f));
    layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{p6plugin::kArpCharacterRhythmID,1},"Arp Rhythm",0,8,8));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{p6plugin::kArpCharacterFreezeID,1},"Arp Freeze",false));
    for(std::size_t i=0;i<p6plugin::kArpStepIDs.size();++i)
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{p6plugin::kArpStepIDs[i],1},"Arp Step "+juce::String(static_cast<int>(i+1)),true));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{p6plugin::kRotaryEnableID,1},"Rotary Selected",false));
    for(size_t i=0;i<5;++i)layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{p6plugin::kRotaryIDs[i],1},p6plugin::kRotaryIDs[i],juce::NormalisableRange<float>{0.f,1.f,.001f},p6plugin::kFactoryRotary[i]));
    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{p6plugin::kCharacterAutoLevelID,1},"Character Auto Level",true));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{p6plugin::kArpTensionID,1},
        "Arp Tension",juce::NormalisableRange<float>{0.f,1.f,.001f},0.f));
    juce::StringArray keys{"Auto"};
    for (auto suffix : {" maj"," min"})
        for (auto note : {"C","Db","D","Eb","E","F","F#","G","Ab","A","Bb","B"})
            keys.add(juce::String(note)+suffix);
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{p6plugin::kArpStyleID,1},
        "Arp Phrase Style",juce::StringArray{"Original","Flow","Pulse","Noir"},0));
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{p6plugin::kArpKeyID,1},
        "Arp Key",keys,0));
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{p6plugin::kArpLengthID,1},
        "Arp Phrase Length",juce::StringArray{"2 bars","4 bars","8 bars"},1));
    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{p6plugin::kAnalogIDs[0],1},"Analog Behavior",false));
    constexpr const char* names[]{"Enabled","Drift","Coupling","Sag","Recovery","Warmth"};
    for (std::size_t i=1; i<p6plugin::kAnalogIDs.size(); ++i)
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID{p6plugin::kAnalogIDs[i],1},juce::String("Analog ")+names[i],
            juce::NormalisableRange<float>{0.f,1.f,.001f},p6plugin::Behavior::defaults[i]));
    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{kSonicID,1},"Sonic Alpha 01",false));
    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{kMixer02ID,1},"Sonic Mixer 02",false));
    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{p6plugin::kProtectionID,1},"Output Protection",true));
    return layout;
}

void P6AudioProcessor::initialiseBindings()
{
    bindings_.clear();
    bindings_.reserve (p6::serializedParameterLayout().size() + kSequenceControlNrpns.size());

    auto bind = [this] (std::uint16_t nrpn)
    {
        if (auto* value = apvts_.getRawParameterValue (hardwareParameterID (nrpn)))
            bindings_.push_back ({ nrpn, value });
    };

    for (const auto& serialized : p6::serializedParameterLayout())
        bind (serialized.nrpn);
    for (const auto nrpn : kSequenceControlNrpns)
        bind (nrpn);
}

void P6AudioProcessor::syncHostParametersFromPatch (const p6::P6PatchState& source)
{
    // This function is non-realtime. setValueNotifyingHost is intentional: in
    // JUCE 9, plain setValue() does not notify APVTS's ParameterAdapter, so
    // getRawParameterValue() would otherwise remain stale after state/SysEx load.
    for (auto& binding : bindings_)
    {
        const auto* metadata = p6::findProgramParameter (binding.nrpn);
        const int minValue = metadata != nullptr ? metadata->minimum : 0;
        const int maxValue = metadata != nullptr ? metadata->maximum : 16383;
        const int raw = std::clamp (rawValueFor (source, binding.nrpn, minValue), minValue, maxValue);
        if (auto* parameter = apvts_.getParameter (hardwareParameterID (binding.nrpn)))
            parameter->setValueNotifyingHost (parameter->convertTo0to1 (static_cast<float> (raw)));
        if (binding.nrpn < hostObservedRaw_.size())
            hostObservedRaw_[binding.nrpn].store (raw, std::memory_order_release);
    }
}

bool P6AudioProcessor::applyHostParameterChangesToPatch (p6::P6PatchState& target, bool updateBindingCache,
                                                           p6::P6PatchState* mirrorTarget)
{
    bool changed = false;
    for (auto& binding : bindings_)
    {
        if (binding.value == nullptr)
            continue;
        const int current = static_cast<int> (std::lround (binding.value->load()));
        const int previous = binding.nrpn < hostObservedRaw_.size()
            ? hostObservedRaw_[binding.nrpn].load (std::memory_order_acquire) : current;
        if (current == previous)
            continue;

        // Establish causal order before applying the host value. Any delayed
        // MIDI edit with an older generation will be discarded by the UI/state
        // mailbox rather than resurfacing after this newer DAW automation.
        if (binding.nrpn < 1024)
            static_cast<void> (nrpnMailbox_.markHost (binding.nrpn));

        const p6::NrpnUpdate update { binding.nrpn, static_cast<std::uint16_t> (std::max (0, current)) };
        p6::applyRawNrpn (target, update);
        if (mirrorTarget != nullptr)
            p6::applyRawNrpn (*mirrorTarget, update);
        if (updateBindingCache && binding.nrpn < hostObservedRaw_.size())
            hostObservedRaw_[binding.nrpn].store (current, std::memory_order_release);
        changed = true;
    }
    return changed;
}

void P6AudioProcessor::invalidateMidiMirrorsForUnobservedHostChanges() noexcept
{
    // The host can change APVTS before processBlock has consumed the new value.
    // Mark that parameter as newer now so the message-thread timer cannot write
    // an older MIDI mirror back over pending host automation.
    for (const auto& binding : bindings_)
    {
        if (binding.value == nullptr || binding.nrpn >= hostObservedRaw_.size())
            continue;
        const int current = static_cast<int> (std::lround (binding.value->load()));
        const int observed = hostObservedRaw_[binding.nrpn].load (std::memory_order_acquire);
        if (current != observed)
            static_cast<void> (nrpnMailbox_.markHost (binding.nrpn));
    }

    const int currentSeq = apvts_.getRawParameterValue (kSequencePlayID)->load() >= 0.5f ? 1 : 0;
    const int observedSeq = hostSequencePlayObserved_.load (std::memory_order_acquire);
    if (currentSeq != observedSeq)
        static_cast<void> (sequencePlayMailbox_.markHost (0));
}

int P6AudioProcessor::selectedOversampling() const
{
    const auto index = static_cast<int> (std::lround (apvts_.getRawParameterValue (kOversamplingID)->load()));
    constexpr std::array<int, 4> values { 1, 2, 4, 8 };
    return values[static_cast<std::size_t> (std::clamp (index, 0, 3))];
}

P6AudioProcessor::ClockSource P6AudioProcessor::selectedClockSource() const
{
    const auto value = static_cast<int> (std::lround (apvts_.getRawParameterValue (kClockSourceID)->load()));
    return static_cast<ClockSource> (std::clamp (value, 0, 2));
}

p6::MapperCalibration P6AudioProcessor::selectedCalibration() const
{
    const auto profile = static_cast<int> (std::lround (apvts_.getRawParameterValue (kCalibrationID)->load()));
    auto calibration = profile == static_cast<int> (CalibrationProfile::ReferenceA09)
        ? p6::referenceACandidateV09()
        : p6::MapperCalibration {};
    calibration.slopMode = static_cast<int> (std::lround (apvts_.getRawParameterValue (kSlopModeID)->load())) == 0
        ? p6::SlopMode::Standard
        : p6::SlopMode::Vintage;
    calibration.sonicAlpha01 = apvts_.getRawParameterValue(kSonicID)->load() >= .5f;
    calibration.sonicMixer02 = apvts_.getRawParameterValue(kMixer02ID)->load() >= .5f;
    return calibration;
}

void P6AudioProcessor::prepareToPlay (double sampleRate, int maximumExpectedSamplesPerBlock)
{
    outputClips_.store(0,std::memory_order_relaxed);
    for(std::size_t c=0;c<2;++c){outputPeak_[c].store(0);preMasterPeak_[c].store(0);outputRms_[c].store(0);}

    juce::ignoreUnused (maximumExpectedSamplesPerBlock);
    sampleRate_ = sampleRate;
    const auto quality = selectedOversampling();
    engine_.prepare (sampleRate_, quality);
    activeOversampling_.store(quality, std::memory_order_relaxed);
    character_.prepare(sampleRate_);
    setLatencySamples(character_.latency());
    engine_.setCharacterInsert(&character_, [](void* context,p6::StereoSample x) noexcept {
        return static_cast<p6plugin::CharacterFx*>(context)->process(x);
    },false);
    scheduler_.prepare (sampleRate_);

    const juce::SpinLock::ScopedLockType lock (patchLock_);
    output_.setProtection(outputProtection_->load(std::memory_order_relaxed)>=.5f);
    output_.prepare(sampleRate,masterDb_->load(std::memory_order_relaxed),presetAttenuation_);
    reserveRealtimePatchStorage (audioPatch_);
    copyPatchIntoRealtimeStorage (audioPatch_, patch_);
    midiRouter_.reset();midiRouter_.clearNoteOwnership();
    audioCalibration_=selectedCalibration();
    scheduler_.loadPatch (audioPatch_, audioCalibration_);
    prepared_ = true;
    fullPatchLoadPending_.store (false, std::memory_order_release);
    applyRuntimeControls (true);
}

void P6AudioProcessor::releaseResources()
{
    prepared_ = false;
    activeOversampling_.store(0, std::memory_order_relaxed);
}

bool P6AudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet().isDisabled()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void P6AudioProcessor::applyRuntimeControls (bool force)
{
    const auto newClock = selectedClockSource();
    const auto newMidiStartStop = apvts_.getRawParameterValue (kMidiStartStopID)->load() >= 0.5f;
    const auto newArpHold = apvts_.getRawParameterValue (kArpHoldID)->load() >= 0.5f;
    const auto newBeatSync = apvts_.getRawParameterValue (kArpBeatSyncID)->load() >= 0.5f;
    const auto newSlop = apvts_.getRawParameterValue (kSlopModeID)->load() < 0.5f
        ? p6::SlopMode::Standard : p6::SlopMode::Vintage;
    const auto newCalibration = static_cast<CalibrationProfile> (std::clamp (
        static_cast<int> (std::lround (apvts_.getRawParameterValue (kCalibrationID)->load())), 0, 1));
    const auto newSequencePlay = apvts_.getRawParameterValue (kSequencePlayID)->load() >= 0.5f;
    const int newSequencePlayInt = newSequencePlay ? 1 : 0;
    const int previousHostSequencePlay = hostSequencePlayObserved_.load (std::memory_order_acquire);
    const bool actualHostSequencePlayChanged = newSequencePlayInt != previousHostSequencePlay;
    const bool applySequencePlay = force || actualHostSequencePlayChanged;

    const bool mappingChanged = newSlop != slopMode_ || newCalibration != calibrationProfile_
        || audioCalibration_.sonicAlpha01 != sonicActive_
        || audioCalibration_.sonicMixer02 != mixer02Active_;
    mixer02Active_ = audioCalibration_.sonicMixer02;
    sonicActive_ = audioCalibration_.sonicAlpha01;
    const bool clockChanged = force || newClock != clockSource_;

    clockSource_ = newClock;
    midiStartStop_ = newMidiStartStop;
    arpHold_ = newArpHold;
    arpBeatSync_ = newBeatSync;
    slopMode_ = newSlop;
    calibrationProfile_ = newCalibration;

    if (mappingChanged && prepared_)
        scheduler_.updatePatch (audioPatch_, selectedCalibration());

    if (clockChanged)
    {
        switch (clockSource_)
        {
            case ClockSource::Internal:
                // External timing overwrites the running clock. Switching back
                // must recover the patch BPM even when no knob has moved.
                scheduler_.setClockBpm(rawValueFor(audioPatch_, 167, 120));
                scheduler_.setClockSyncMode(p6::ClockSyncMode::Internal);
                break;
            case ClockSource::Host:     scheduler_.setClockSyncMode (p6::ClockSyncMode::HostPpq); break;
            case ClockSource::Midi:     scheduler_.setClockSyncMode (p6::ClockSyncMode::MidiClock); break;
        }
    }
    scheduler_.setMidiStartStopEnabled (midiStartStop_);
    scheduler_.setArpHold (arpHold_);
    scheduler_.setArpBeatSync (arpBeatSync_);
    scheduler_.setArpCharacterEnabled(arpCharacterEnabled_->load(std::memory_order_relaxed)>=.5f);
    scheduler_.setArpPhrase(static_cast<int>(arpStyle_->load()),static_cast<int>(arpKey_->load()),
                            static_cast<int>(arpLength_->load()));
    scheduler_.setArpTension(arpTension_->load(std::memory_order_relaxed));
    scheduler_.setArpCharacterMotion(arpCharacterMotion_->load(std::memory_order_relaxed));
    scheduler_.setArpCharacterRhythm(static_cast<int>(arpCharacterRhythm_->load(std::memory_order_relaxed)));
    scheduler_.setArpCharacterFreeze(arpCharacterFreeze_->load(std::memory_order_relaxed)>=.5f);
    const auto revision=arpRestoreRevision_.load(std::memory_order_acquire);
    if(revision!=appliedArpRestoreRevision_) {
        if(arpCharacterFreeze_->load(std::memory_order_relaxed)>=.5f)
            scheduler_.restoreArpVariationSeed(arpRestoreSeed_.load(std::memory_order_relaxed));
        appliedArpRestoreRevision_=revision;
    }
    std::uint8_t mask=0;
    for(std::size_t i=0;i<arpSteps_.size();++i)
        if(arpSteps_[i]->load(std::memory_order_relaxed)>=.5f)mask=static_cast<std::uint8_t>(mask|(1u<<i));
    scheduler_.setArpCharacterMask(mask);
    if (applySequencePlay)
    {
        if (actualHostSequencePlayChanged)
            static_cast<void> (sequencePlayMailbox_.markHost (0));
        sequencePlay_.store (newSequencePlay, std::memory_order_release);
        scheduler_.setSequencePlaying (newSequencePlay);
        hostSequencePlayObserved_.store (newSequencePlayInt, std::memory_order_release);
    }
}

void P6AudioProcessor::applyHostTransport()
{
    if (clockSource_ != ClockSource::Host)
        return;

    if (auto* playHead = getPlayHead())
    {
        if (const auto position = playHead->getPosition())
        {
            const auto ppq = position->getPpqPosition();
            if (ppq.hasValue())
            {
                const auto bpm = position->getBpm().orFallback (scheduler_.clock().bpm());
                if (position->getIsPlaying()) {
                    scheduler_.alignToHostPpq (*ppq, bpm, position->getIsPlaying());
                } else {
                    // Audition the arpeggiator and explicit sequence Play at host
                    // tempo while stopped; re-align when host transport starts.
                    scheduler_.setClockBpm(bpm);
                    scheduler_.setClockSyncMode(p6::ClockSyncMode::Internal);
                }
                return;
            }
        }
    }

    // Missing host timing should not silently invent a PPQ position. Fall back
    // to the internal clock for this block while retaining the user's Host
    // preference, so notes remain playable in hosts that omit PositionInfo.
    scheduler_.setClockBpm(rawValueFor(audioPatch_, 167, 120));
    scheduler_.setClockSyncMode (p6::ClockSyncMode::Internal);
}

void P6AudioProcessor::queueNrpnMirror (p6::NrpnUpdate update) noexcept
{
    if (update.parameter >= 1024)
        return;
    static_cast<void> (nrpnMailbox_.publishMidi (update.parameter, update.value));
}

void P6AudioProcessor::clearPendingNrpn() noexcept
{
    nrpnMailbox_.clear();
    sequencePlayMailbox_.clear();
}

void P6AudioProcessor::drainSequenceNrpnToCanonical()
{
    for (std::size_t id=256;id<=1023;++id)
        if (const auto edit=nrpnMailbox_.takeCanonicalIfLatest(id);
            edit && nrpnMailbox_.isLatest(id,edit->generation)) {
            p6::applyRawNrpn(patch_,{static_cast<std::uint16_t>(id),edit->value});
            sequenceRevision_.fetch_add(1,std::memory_order_release);
        }
}

void P6AudioProcessor::drainPendingNrpnToCanonical (bool mirrorHost)
{
    // A host edit may be visible in APVTS before the audio callback has applied
    // it. Invalidate older MIDI mirrors first so delayed UI work cannot win.
    invalidateMidiMirrorsForUnobservedHostChanges();

    {
        const juce::SpinLock::ScopedLockType lock (patchLock_);
        for (std::size_t i = 0; i < 256; ++i)
        {
            const auto edit = nrpnMailbox_.takeCanonicalIfLatest (i);
            if (! edit || ! nrpnMailbox_.isLatest (i, edit->generation))
                continue;
            p6::applyRawNrpn (patch_, { static_cast<std::uint16_t> (i), edit->value });
        }
        drainSequenceNrpnToCanonical();
    }

    if (! mirrorHost)
        return;

    // Re-check after canonical state work; host automation can move while this
    // message-thread callback is running.
    invalidateMidiMirrorsForUnobservedHostChanges();

    // This runs on JUCE's message thread via Timer, never in the audio
    // callback. Mirror only the latest causally valid hardware-style MIDI edit.
    for (std::size_t i = 0; i < 1024; ++i)
    {
        const auto edit = nrpnMailbox_.takeMirrorIfLatest (i);
        if (! edit || ! nrpnMailbox_.isLatest (i, edit->generation))
            continue;
        if (auto* p = apvts_.getParameter (hardwareParameterID (static_cast<std::uint16_t> (i))))
        {
            p->setValueNotifyingHost (p->convertTo0to1 (static_cast<float> (edit->value)));
            hostObservedRaw_[i].store (edit->value, std::memory_order_release);
        }
    }
}

void P6AudioProcessor::timerCallback()
{
    // Do not replay a queued MIDI mirror into a partially restored state.
    std::unique_lock<std::recursive_mutex> stateLock(stateWriterMutex_,std::try_to_lock);
    if(!stateLock.owns_lock()||stateUpdateInProgress_.load(std::memory_order_acquire))return;
    // Message-thread-only host/UI mirror. The audio callback only performs
    // atomic stores into the versioned mailbox and never posts OS messages.
    drainPendingNrpnToCanonical (true);

    const int currentHostSeq = apvts_.getRawParameterValue (kSequencePlayID)->load() >= 0.5f ? 1 : 0;
    const int observedSeq = hostSequencePlayObserved_.load (std::memory_order_acquire);
    if (currentHostSeq != observedSeq)
        static_cast<void> (sequencePlayMailbox_.markHost (0));

    // Runtime sequence play is already applied sample-accurately to the audio
    // scheduler. The canonical side has no program byte, so consume that queue
    // solely to keep the mailbox bounded and mirror only the host/UI side.
    static_cast<void> (sequencePlayMailbox_.takeCanonicalIfLatest (0));
    const auto seqPlay = sequencePlayMailbox_.takeMirrorIfLatest (0);
    if (seqPlay && sequencePlayMailbox_.isLatest (0, seqPlay->generation))
    {
        if (auto* p = apvts_.getParameter (kSequencePlayID))
            p->setValueNotifyingHost (p->convertTo0to1 (static_cast<float> (seqPlay->value != 0)));
        hostSequencePlayObserved_.store (seqPlay->value != 0 ? 1 : 0, std::memory_order_release);
    }
}

void P6AudioProcessor::handleMidiMessage (const juce::MidiMessageMetadata& metadata)
{
    if (metadata.numBytes <= 0 || metadata.data == nullptr)
        return;

    const auto result = midiRouter_.process (
        std::span<const std::uint8_t> (metadata.data, static_cast<std::size_t> (metadata.numBytes)),
        audioPatch_, scheduler_, audioCalibration_);

    if (result.nrpnUpdate && result.nrpnUpdate->parameter < 1024)
        queueNrpnMirror (*result.nrpnUpdate);
    if (result.sequencePlay)
    {
        const auto value = static_cast<std::uint16_t> (*result.sequencePlay ? 1 : 0);
        sequencePlay_.store (*result.sequencePlay, std::memory_order_release);
        static_cast<void> (sequencePlayMailbox_.publishMidi (0, value));
    }

    // A complete Prophet-6 SysEx delivered by the host is recognised by the
    // JUCE-independent router, but v0.17 still defers decoding to the explicit
    // non-realtime loadSysex() API. A fixed RT->UI SysEx queue remains a later
    // control-contract item; never allocate/parse a 1176/1178-byte dump here.
}

void P6AudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    scheduler_.setSequenceTrackMask(sequenceMask_.load(std::memory_order_relaxed));
    // No waiting in processBlock: a restore writer first raises the flag and
    // waits for this short gate before updating any host-facing parameters.
    if(!stateUpdateInProgress_.load(std::memory_order_acquire) && stateUpdateGate_.tryEnter()) {
        if(!stateUpdateInProgress_.load(std::memory_order_acquire) && patchLock_.tryEnter()) {
            midiRouter_.setInputChannel(static_cast<int>(midiInputChannel_->load(std::memory_order_relaxed)),scheduler_);
            output_.setProtection(outputProtection_->load(std::memory_order_relaxed)>=.5f);
            output_.setDecibels(masterDb_->load(std::memory_order_relaxed),presetAttenuation_);
            audioCalibration_=selectedCalibration();
            const bool fullLoad=fullPatchLoadPending_.exchange(false,std::memory_order_acq_rel);
            const bool hardwareChanged=applyHostParameterChangesToPatch(patch_,true,&audioPatch_);
            if(fullLoad) {
                // A patch changes the range, but the engine retains the physical bend.
                copyPatchIntoRealtimeStorage(audioPatch_,patch_);midiRouter_.resetNrpn();
                scheduler_.loadPatch(audioPatch_,audioCalibration_);
            } else if(hardwareChanged) scheduler_.updatePatch(audioPatch_,audioCalibration_);
            if (!fullLoad && sequenceEditPending_.exchange(false,std::memory_order_acq_rel)) {
                // MIDI received after the UI edit is newer than the staged payload.
                drainSequenceNrpnToCanonical();
                std::copy_n(patch_.rawPayload.begin()+p6::P6Sequence::kPayloadOffset,
                            p6::P6Sequence::kPayloadSize,
                            audioPatch_.rawPayload.begin()+p6::P6Sequence::kPayloadOffset);
                scheduler_.updateSequence(audioPatch_);
            } else if (fullLoad) {
                sequenceEditPending_.store(false,std::memory_order_release);
            }
            applyRuntimeControls(false);
            // A full patch load resets the scheduler even when the host's
            // Play parameter has not changed. Restore the resolved transport.
            if (fullLoad)
                scheduler_.setSequencePlaying(sequencePlay_.load(std::memory_order_acquire));
            p6plugin::CharacterState characterState;
            characterState.type=selectedCharacterType();
            characterState.position=static_cast<int>(characterParameters_[1]->load());
            characterState.bypass=characterParameters_[2]->load()>=.5f;
            characterState.autoLevel=characterParameters_[3]->load()>=.5f;
            characterState.matchedLevel=matchedLevel_;
            characterState.tubeHeadroom=tubeHeadroom_;
            characterState.tubeAttack=tubeAttack_;
            characterState.tubeVintage=tubeVintage_;
            characterState.plasmaMode=static_cast<int>(plasmaMode_->load());
            for(std::size_t i=0;i<tubeParameters_.size();++i)characterState.tube[i]=tubeParameters_[i]->load();
            for(std::size_t d=0;d<4;++d)for(std::size_t i=0;i<7;++i)characterState.custom[d][i]=customParameters_[d][i]->load();
            for(size_t i=0;i<5;++i)characterState.rotary[i]=rotaryParams_[i]->load();
            p6plugin::Behavior::Settings analog{};
            for (std::size_t i=0; i<analog.size(); ++i)
                analog[i]=analogParameters_[i]->load(std::memory_order_relaxed);
            engine_.setAnalogBehavior(analog);
            character_.setState(characterState);
            patchLock_.exit();
        }
        stateUpdateGate_.exit();
    }
    character_.setTubeView(tubeView_.load(std::memory_order_relaxed));
    output_.beginBlock();
    applyHostTransport();
    engine_.setCharacterInsert(&character_, [](void* context,p6::StereoSample x) noexcept {
        return static_cast<p6plugin::CharacterFx*>(context)->process(x);
    },character_.beforeEffects());

    auto event = midi.cbegin();
    const auto end = midi.cend();
    const int numSamples = buffer.getNumSamples();
    auto* left = buffer.getWritePointer (0);
    auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : left;

    for (int sample = 0; sample < numSamples; ++sample)
    {
        while (event != end && (*event).samplePosition <= sample)
        {
            if ((*event).samplePosition == sample)
                handleMidiMessage (*event);
            ++event;
        }

        if(character_.advanceRoute())
            engine_.setCharacterInsert(&character_, [](void* context,p6::StereoSample x) noexcept {
                return static_cast<p6plugin::CharacterFx*>(context)->process(x);
            },character_.beforeEffects());
        character_.setModWheel(static_cast<float>(engine_.modWheel()));
        const auto out = scheduler_.process();
        const auto final=output_.process(static_cast<float>(out.left)*character_.routeGain(),static_cast<float>(out.right)*character_.routeGain());
        left[sample]=final[0];right[sample]=final[1];

    }
    appliedBend_.store(static_cast<float>(engine_.pitchBendSemitones()),std::memory_order_relaxed);
    bendRange_.store(static_cast<float>(engine_.pitchBendRangeSemitones()),std::memory_order_relaxed);
    const auto readings=output_.readings();
    arpPlaybackStep_.store(scheduler_.arpCharacterStep(),std::memory_order_relaxed);
    const auto len=scheduler_.sequenceLength();
    sequencePlaybackStep_.store(scheduler_.sequencePlaying()&&len>0
        ? static_cast<int>((scheduler_.sequenceStep()+len-1)%len) : -1,std::memory_order_relaxed);
    arpVariationSeed_.store(scheduler_.arpVariationSeed(),std::memory_order_relaxed);
    for(std::size_t c=0;c<2;++c) {
        auto retainMax=[](std::atomic<float>& slot,float value){auto old=slot.load(std::memory_order_relaxed);while(old<value&&!slot.compare_exchange_weak(old,value,std::memory_order_relaxed)){};};
        retainMax(outputPeak_[c],readings.peak[c]);retainMax(preMasterPeak_[c],readings.prePeak[c]);
        outputRms_[c].store(readings.rms[c],std::memory_order_relaxed);
    }
    outputClips_.fetch_or(readings.clips,std::memory_order_relaxed);outputRevision_.fetch_add(1,std::memory_order_relaxed);
    characterExcitation_.store(character_.excitation(),std::memory_order_relaxed);
    auto visual=character_.telemetry();
    visual.analogDrop=static_cast<float>(engine_.analogSupplyDrop());
    for (std::size_t i=0;i<visual.analogDrift.size();++i) {
        visual.analogDrift[i]=static_cast<float>(engine_.analogVoiceDrift(i));
        if(engine_.analogVoiceActive(i)) visual.analogActive |= 1u << i;
    }
    // One complete telemetry frame per audio block. The producer never
    // waits for the UI and no MIDI/audio/preset state flows back this way.
    (void)characterTelemetryMailbox_.publish(visual);
}

p6plugin::OutputReadings P6AudioProcessor::consumeOutputReadings() noexcept
{
    p6plugin::OutputReadings r;
    for(std::size_t c=0;c<2;++c){r.peak[c]=outputPeak_[c].exchange(0,std::memory_order_relaxed);r.prePeak[c]=preMasterPeak_[c].exchange(0,std::memory_order_relaxed);r.rms[c]=outputRms_[c].load(std::memory_order_relaxed);}
    r.clips=outputClips_.load(std::memory_order_relaxed);return r;
}

juce::AudioProcessorEditor* P6AudioProcessor::createEditor()
{
#if defined(P6_USE_WEB_UI) && P6_USE_WEB_UI
    return new ProphecYWebEditor(*this);
#else
    return new P6PluginEditor(*this);
#endif
}

const juce::String P6AudioProcessor::getProgramName (int)
{
    const juce::SpinLock::ScopedLockType lock (patchLock_);
    return patch_.name;
}

void P6AudioProcessor::changeProgramName (int, const juce::String& newName)
{
    const std::lock_guard<std::recursive_mutex> stateWriteLock(stateWriterMutex_);
    const juce::SpinLock::ScopedLockType lock (patchLock_);
    auto ascii = newName.substring (0, static_cast<int> (p6::SysexCodec::kPatchNameLength));
    for (std::size_t i = 0; i < p6::SysexCodec::kPatchNameLength; ++i)
    {
        const auto code = i < static_cast<std::size_t> (ascii.length())
            ? static_cast<std::uint16_t> (std::clamp (static_cast<int> (ascii[static_cast<int> (i)]), 32, 125))
            : static_cast<std::uint16_t> (' ');
        p6::applyRawNrpn (patch_, { static_cast<std::uint16_t> (236 + i), code });
    }
}

std::vector<std::uint8_t> P6AudioProcessor::captureSound()
{
    const std::lock_guard<std::recursive_mutex> stateReadLock(stateWriterMutex_);
    // State save may occur before the message-thread mirror callback. Flush any
    // causally valid pending MIDI NRPN edits first so the saved payload is current.
    drainPendingNrpnToCanonical (false);
    p6plugin::WrapperState state;
    {
        const juce::SpinLock::ScopedLockType lock (patchLock_);
        state.patch = patch_;
        state.presetAttenuation = presetAttenuation_;
        state.character.matchedLevel=matchedLevel_;
        state.character.tubeHeadroom=tubeHeadroom_;
        state.character.tubeAttack=tubeAttack_;
        state.character.tubeVintage=tubeVintage_;
        // Capture automation/editor changes even if the transport is stopped and
        // processBlock() has not yet consumed them. Untouched out-of-range raw
        // bytes remain byte-exact because only values differing from the cached
        // host view are applied.
        applyHostParameterChangesToPatch (state.patch, false);
    }

    for (std::size_t i = 0; i < kSequenceControlNrpns.size(); ++i)
        state.sequenceControls[i] = static_cast<std::uint16_t> (
            rawValueFor (state.patch, kSequenceControlNrpns[i], i == 1 ? 63 : 0));

    const auto os = selectedOversampling();
    state.extras = {
        clampByte (os == 1 ? 0 : os == 2 ? 1 : os == 4 ? 2 : 3),
        clampByte (static_cast<int> (selectedClockSource())),
        static_cast<std::uint8_t> (apvts_.getRawParameterValue (kMidiStartStopID)->load() >= 0.5f),
        static_cast<std::uint8_t> (apvts_.getRawParameterValue (kArpHoldID)->load() >= 0.5f),
        static_cast<std::uint8_t> (apvts_.getRawParameterValue (kArpBeatSyncID)->load() >= 0.5f),
        static_cast<std::uint8_t> (apvts_.getRawParameterValue (kSlopModeID)->load() >= 0.5f),
        // extras[6]: bit 0 calibration, bit 1 Sonic Alpha, bit 2 Sonic Mixer, bit 3 output protection.
        static_cast<std::uint8_t>((apvts_.getRawParameterValue(kCalibrationID)->load() >= .5f ? 1 : 0)
            | (apvts_.getRawParameterValue(kSonicID)->load() >= .5f ? 2 : 0)
            | (apvts_.getRawParameterValue(kMixer02ID)->load() >= .5f ? 4 : 0)
            | (outputProtection_->load(std::memory_order_relaxed) >= .5f ? p6plugin::kProtectionBit : 0)),
        static_cast<std::uint8_t> ([this]
        {
            const bool hostValue = apvts_.getRawParameterValue (kSequencePlayID)->load() >= 0.5f;
            const int observed = hostSequencePlayObserved_.load (std::memory_order_acquire);
            // If the host value moved since the audio thread last observed it,
            // prefer that pending automation. Otherwise preserve the latest
            // sample-accurate MIDI NRPN 1088 runtime state.
            return (hostValue ? 1 : 0) != observed
                ? hostValue
                : sequencePlay_.load (std::memory_order_acquire);
        }())
    };

    for (std::size_t i=0; i<state.analog.size(); ++i)
        state.analog[i]=analogParameters_[i]->load();
    state.character.type=selectedCharacterType();
    for(size_t i=0;i<5;++i)state.character.rotary[i]=rotaryParams_[i]->load();
    state.character.legacyType=static_cast<int>(characterParameters_[0]->load());
    state.character.position=static_cast<int>(characterParameters_[1]->load());
    state.character.bypass=characterParameters_[2]->load()>=.5f;
    state.character.autoLevel=characterParameters_[3]->load()>=.5f;
    state.character.plasmaMode=static_cast<int>(plasmaMode_->load());
    for(std::size_t i=0;i<tubeParameters_.size();++i) state.character.tube[i]=tubeParameters_[i]->load();
    for(std::size_t d=0;d<4;++d)for(std::size_t i=0;i<7;++i)state.character.custom[d][i]=customParameters_[d][i]->load();
    state.masterOutputDb=masterDb_->load(std::memory_order_relaxed);
    state.midiInputChannel=static_cast<std::uint8_t>(midiInputChannel_->load(std::memory_order_relaxed));
    state.arpCharacterEnabled=arpCharacterEnabled_->load()>=.5f;
    state.arpCharacterFreeze=arpCharacterFreeze_->load()>=.5f;
    state.arpStyle=static_cast<std::uint8_t>(arpStyle_->load());
    state.arpKey=static_cast<std::uint8_t>(arpKey_->load());
    state.arpLength=static_cast<std::uint8_t>(arpLength_->load());
    state.arpTension=arpTension_->load();
    state.arpCharacterMotion=arpCharacterMotion_->load();
    state.arpVariationSeed=state.arpCharacterFreeze?arpVariationSeed_.load(std::memory_order_relaxed):0x735a2d97u;
    state.arpCharacterRhythm=static_cast<std::uint8_t>(arpCharacterRhythm_->load());
    state.arpCharacterMask=0;
    for(std::size_t i=0;i<arpSteps_.size();++i)
        if(arpSteps_[i]->load()>=.5f)state.arpCharacterMask=static_cast<std::uint8_t>(state.arpCharacterMask|(1u<<i));
    return p6plugin::encodeState(state);
}

void P6AudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    const std::lock_guard<std::recursive_mutex> writer(stateWriterMutex_);
    auto bytes = captureSound();
    {
        const juce::ScopedLock lock(presetIdentityLock_);
        p6plugin::appendSessionPreset(bytes, {activePresetId_.toStdString(),
                                            activePresetName_.toStdString(), presetBaseline_});
    }
    destData.replaceAll (bytes.data(), bytes.size());
}

void P6AudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (data == nullptr || sizeInBytes <= 0)
        return;

    p6plugin::WrapperState state;
    const std::span<const std::uint8_t> bytes(static_cast<const std::uint8_t*>(data),
                                              static_cast<std::size_t>(sizeInBytes));
    if (!p6plugin::decodeState(bytes, state)) return;
    auto preset = p6plugin::readSessionPreset(bytes);

    StateUpdateGuard update(*this);
    clearPendingNrpn();
    p6::P6PatchState hostSnapshot;
    reserveRealtimePatchStorage(state.patch);
    {
        const juce::SpinLock::ScopedLockType lock (patchLock_);
        patch_ = std::move (state.patch);
        presetAttenuation_ = state.presetAttenuation;
        matchedLevel_=state.character.matchedLevel;
        tubeHeadroom_=state.character.tubeHeadroom;
        tubeAttack_=state.character.tubeAttack;
        tubeVintage_=state.character.tubeVintage;
        hostSnapshot = patch_;
    }
    syncHostParametersFromPatch (hostSnapshot);

    auto setActual = [this] (const char* id, int actual)
    {
        if (auto* p = apvts_.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (static_cast<float> (actual)));
    };
    setActual (kOversamplingID, std::clamp<int> (state.extras[0], 0, 3));
    setActual (kClockSourceID, std::clamp<int> (state.extras[1], 0, 2));
    setActual (kMidiStartStopID, state.extras[2] != 0);
    setActual (kArpHoldID, state.extras[3] != 0);
    setActual (kArpBeatSyncID, state.extras[4] != 0);
    setActual (kSlopModeID, state.extras[5] != 0);
    setActual (kCalibrationID, state.extras[6] & 1);
    setActual (p6plugin::kProtectionID, (state.extras[6] & p6plugin::kProtectionBit) != 0);
    setActual (kMixer02ID, (state.extras[6] & 4) != 0);
    setActual (kSonicID, (state.extras[6] & 2) != 0);
    setActual (kSequencePlayID, state.extras[7] != 0);
    setActual(p6plugin::kMidiInputChannelID,state.midiInputChannel);
    for (std::size_t i=0; i<state.analog.size(); ++i)
        if (auto* p=apvts_.getParameter(p6plugin::kAnalogIDs[i]))
            p->setValueNotifyingHost(state.analog[i]);
    setActual(p6plugin::kPlasmaModeID,state.character.plasmaMode);
    setActual(p6plugin::kArpCharacterEnabledID,state.arpCharacterEnabled);
    arpRestoreSeed_.store(state.arpVariationSeed,std::memory_order_relaxed);
    arpVariationSeed_.store(state.arpVariationSeed,std::memory_order_relaxed);
    arpRestoreRevision_.fetch_add(1,std::memory_order_release);
    setActual(p6plugin::kArpCharacterFreezeID,state.arpCharacterFreeze);
    setActual(p6plugin::kArpCharacterRhythmID,state.arpCharacterRhythm);
    setActual(p6plugin::kArpStyleID,state.arpStyle);
    setActual(p6plugin::kArpKeyID,state.arpKey);
    setActual(p6plugin::kArpLengthID,state.arpLength);
    if(auto* p=apvts_.getParameter(p6plugin::kArpTensionID))p->setValueNotifyingHost(state.arpTension);
    if(auto* p=apvts_.getParameter(p6plugin::kArpCharacterMotionID))p->setValueNotifyingHost(p->convertTo0to1(state.arpCharacterMotion));
    for(std::size_t i=0;i<p6plugin::kArpStepIDs.size();++i)setActual(p6plugin::kArpStepIDs[i],(state.arpCharacterMask&(1u<<i))!=0);
    setActual(p6plugin::kCharacterTypeID,state.character.type<2?state.character.type:state.character.legacyType);
    setActual(p6plugin::kCustomTypeID,state.character.type>=2 && state.character.type<=5?state.character.type-1:0);
    setActual(p6plugin::kRotaryEnableID,state.character.type==6);
    for(size_t i=0;i<5;++i)if(auto* p=apvts_.getParameter(p6plugin::kRotaryIDs[i]))p->setValueNotifyingHost(state.character.rotary[i]);
    for(std::size_t d=0;d<4;++d)for(std::size_t i=0;i<7;++i)
        if(auto* p=apvts_.getParameter(p6plugin::kCustomIDs[d][i]))p->setValueNotifyingHost(state.character.custom[d][i]);
    setActual(p6plugin::kCharacterPositionID,state.character.position);
    setActual(p6plugin::kCharacterBypassID,state.character.bypass?1:0);
    setActual(p6plugin::kCharacterAutoLevelID,state.character.autoLevel?1:0);
    for(std::size_t i=0;i<p6plugin::kTubeIDs.size();++i)
        if(auto* p=apvts_.getParameter(p6plugin::kTubeIDs[i])) p->setValueNotifyingHost(state.character.tube[i]);
    if(auto* master=apvts_.getParameter(p6plugin::kMasterOutputID))
        master->setValueNotifyingHost(master->convertTo0to1(state.masterOutputDb));
    sequencePlay_.store (state.extras[7] != 0, std::memory_order_release);
    hostSequencePlayObserved_.store (state.extras[7] != 0 ? 1 : 0, std::memory_order_release);

    fullPatchLoadPending_.store (true, std::memory_order_release);
    sequenceRevision_.fetch_add(1,std::memory_order_release);
    const auto validText = [](const std::string& s) {
        return juce::CharPointer_UTF8::isValidString(s.c_str(), static_cast<int>(s.size() + 1));
    };
    if (preset && validText(preset->id) && validText(preset->name)) {
        const juce::ScopedLock lock(presetIdentityLock_);
        activePresetId_ = juce::String::fromUTF8(preset->id.c_str());
        activePresetName_ = juce::String::fromUTF8(preset->name.c_str());
        presetBaseline_ = std::move(preset->baseline);
    } else {
        adoptPreset({}, getProgramName(0));
    }
}

p6::P6Sequence P6AudioProcessor::sequenceSnapshot()
{
    const std::lock_guard<std::recursive_mutex> stateReadLock(stateWriterMutex_);
    drainPendingNrpnToCanonical(false);
    const juce::SpinLock::ScopedLockType lock(patchLock_);
    return p6::decodeSequence(patch_);
}

bool P6AudioProcessor::editSequenceCell(int track,int step,int note,int velocity)
{
    if(track<0||track>=static_cast<int>(p6::P6Sequence::kTracks)||
       step<0||step>=static_cast<int>(p6::P6Sequence::kSteps)||
       note<12||note>108||velocity<0||velocity>127)return false;
    StateUpdateGuard update(*this);
    {
        const juce::SpinLock::ScopedLockType lock(patchLock_);
        const auto base=256+track*128+step;
        static_cast<void>(nrpnMailbox_.markHost(static_cast<std::size_t>(base)));
        static_cast<void>(nrpnMailbox_.markHost(static_cast<std::size_t>(base+64)));
        // applyRawNrpn preserves the opaque high velocity flag from imported
        // Sequential factory programs; the UI never assigns it tie semantics.
        p6::applyRawNrpn(patch_,{static_cast<std::uint16_t>(base),
                                 static_cast<std::uint16_t>(note)});
        p6::applyRawNrpn(patch_,{static_cast<std::uint16_t>(base+64),
                                 static_cast<std::uint16_t>(velocity)});
    }
    sequenceEditPending_.store(true,std::memory_order_release);
    sequenceRevision_.fetch_add(1,std::memory_order_release);
    return true;
}

p6plugin::WrapperState P6AudioProcessor::presetSnapshot()
{
    p6plugin::WrapperState state;
    p6plugin::decodeState(captureSound(), state);
    return state;
}
p6plugin::WrapperState P6AudioProcessor::factoryInitPreset()
{
    p6plugin::WrapperState state;
    state.patch = makeInitPatch();
    state.sequenceControls = {0, 63, 0, 0};
    p6plugin::applyFactoryCharacterVoicings(state.character);
    return state;
}
void P6AudioProcessor::adoptPreset(const juce::String& id,const juce::String& name,const p6plugin::WrapperState* baseline)
{
    const std::lock_guard<std::recursive_mutex> writer(stateWriterMutex_);
    const auto bytes=p6plugin::musicalPresetBytes(baseline?*baseline:presetSnapshot());
    const juce::ScopedLock lock(presetIdentityLock_);presetBaseline_=bytes;activePresetId_=id;activePresetName_=name;
}
bool P6AudioProcessor::matchesPreset(const juce::String& id, const p6plugin::WrapperState& source) const
{
    const auto bytes = p6plugin::musicalPresetBytes(source);
    const juce::ScopedLock lock(presetIdentityLock_);
    return id.isNotEmpty() && id == activePresetId_ && bytes == presetBaseline_;
}
bool P6AudioProcessor::presetDirty()
{
    const std::lock_guard<std::recursive_mutex> writer(stateWriterMutex_);
    const auto bytes=p6plugin::musicalPresetBytes(presetSnapshot());
    const juce::ScopedLock lock(presetIdentityLock_);return bytes!=presetBaseline_;
}
juce::String P6AudioProcessor::activePresetId() const {const juce::ScopedLock lock(presetIdentityLock_);return activePresetId_;}
juce::String P6AudioProcessor::activePresetName() const {const juce::ScopedLock lock(presetIdentityLock_);return activePresetName_;}
void P6AudioProcessor::loadMusicalPreset(const p6plugin::WrapperState& source,const juce::String& id,const juce::String& name)
{
    const std::lock_guard<std::recursive_mutex> writer(stateWriterMutex_);
    auto current=presetSnapshot();
    const bool autoLevel=current.character.autoLevel;
    const bool matchedLevel=current.character.matchedLevel;
    const bool tubeHeadroom=current.character.tubeHeadroom;
    const bool tubeAttack=current.character.tubeAttack;
    const bool tubeVintage=current.character.tubeVintage;
    current.patch=source.patch;current.sequenceControls=source.sequenceControls;
    current.presetAttenuation=source.presetAttenuation;
    current.character=source.character;
    current.analog=source.analog;
    current.character.autoLevel=autoLevel;
    current.character.matchedLevel=matchedLevel;
    current.character.tubeHeadroom=tubeHeadroom;
    current.character.tubeAttack=tubeAttack;
    current.character.tubeVintage=tubeVintage;
    current.arpCharacterEnabled=source.arpCharacterEnabled;current.arpCharacterFreeze=source.arpCharacterFreeze;
    current.arpStyle=source.arpStyle;
    current.arpKey=source.arpKey;
    current.arpLength=source.arpLength;
    current.arpTension=source.arpTension;
    current.arpCharacterMask=source.arpCharacterMask;current.arpCharacterRhythm=source.arpCharacterRhythm;current.arpCharacterMotion=source.arpCharacterMotion;
    current.arpVariationSeed=source.arpVariationSeed;
    auto bytes = p6plugin::encodeState(current);
    p6plugin::appendSessionPreset(bytes, {id.toStdString(), name.toStdString(),
                                        p6plugin::musicalPresetBytes(source)});
    setStateInformation(bytes.data(), static_cast<int>(bytes.size()));
}

bool P6AudioProcessor::loadSysex (std::span<const std::uint8_t> bytes, juce::String& error)
{
    const auto decoded = p6::SysexCodec::decode (bytes);
    if (! decoded.ok)
    {
        error = decoded.error;
        return false;
    }

    StateUpdateGuard update(*this);
    clearPendingNrpn();
    p6::P6PatchState hostSnapshot;
    {
        const juce::SpinLock::ScopedLockType lock (patchLock_);
        patch_ = decoded.patch;
        presetAttenuation_ = 0;
        // NRPN-only sequence controls do not have verified payload offsets. Give
        // them conservative defaults without modifying any unknown SysEx bytes.
        setRaw (patch_, 168, 0);
        setRaw (patch_, 169, 63);
        setRaw (patch_, 170, 0);
        setRaw (patch_, 171, 0);
        hostSnapshot = patch_;
    }
    syncHostParametersFromPatch (hostSnapshot);
    for (std::size_t i=0; i<p6plugin::kAnalogIDs.size(); ++i)
        if (auto* p=apvts_.getParameter(p6plugin::kAnalogIDs[i]))
            p->setValueNotifyingHost(p6plugin::Behavior::defaults[i]);
    // Prophet SysEx has no Prophec-Y arpeggiator extension. Imported programs
    // start in the compatible mode even if the previous program used it.
    if(auto* parameter=apvts_.getParameter(p6plugin::kArpCharacterEnabledID))
        parameter->setValueNotifyingHost(0.f);
    fullPatchLoadPending_.store (true, std::memory_order_release);
    adoptPreset({}, getProgramName(0));
    error.clear();
    return true;
}

std::vector<std::uint8_t> P6AudioProcessor::exportEditBuffer()
{
    const std::lock_guard<std::recursive_mutex> stateReadLock(stateWriterMutex_);
    drainPendingNrpnToCanonical (false);
    const juce::SpinLock::ScopedLockType lock (patchLock_);
    auto snapshot = patch_;
    applyHostParameterChangesToPatch (snapshot, false);
    return p6::SysexCodec::encodeEditBuffer (snapshot);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new P6AudioProcessor();
}


int P6AudioProcessor::selectedCharacterType() const noexcept
{
    if(rotaryEnable_->load(std::memory_order_relaxed)>=.5f)return 6;
    const int custom=static_cast<int>(customType_->load(std::memory_order_relaxed));
    return custom>0?custom+1:static_cast<int>(characterParameters_[0]->load(std::memory_order_relaxed));
}
void P6AudioProcessor::selectCharacterType(int type)
{
    type=std::clamp(type,0,p6plugin::kCharacterTypes-1);
    auto change=[this](const char* id,float value){auto* p=apvts_.getParameter(id);p->beginChangeGesture();p->setValueNotifyingHost(p->convertTo0to1(value));p->endChangeGesture();};
    change(p6plugin::kRotaryEnableID,type==6?1.f:0.f);
    if(type==6)return;
    if(type<2)change(p6plugin::kCharacterTypeID,static_cast<float>(type));
    change(p6plugin::kCustomTypeID,type>=2?static_cast<float>(type-1):0.f);
}
