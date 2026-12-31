#pragma once
#include "p6/P6Engine.h"
#include "TubeScope.h"
#include <array>
#include <cstddef>
#include <memory>

namespace p6plugin {
// Stable host IDs belong to the device, never to carousel position.
inline constexpr std::array<const char*, 7> kTubeIDs {
    "character_tube_drive", "character_tube_sag", "character_tube_bass",
    "character_tube_middle", "character_tube_treble", "character_tube_mix", "character_tube_output" };
inline constexpr std::array<const char*, 7> kTubeNames {
    "Drive", "Sag", "Bass", "Middle", "Treble", "Mix", "Output" };
inline constexpr std::array<float, 7> kTubeDefaults { .25f, .3f, .5f, .5f, .5f, 1.f, .667f };
inline constexpr const char* kCharacterTypeID = "character_type";
inline constexpr const char* kCharacterPositionID = "character_position";
inline constexpr const char* kCharacterAutoLevelID = "character_auto_level";
inline constexpr const char* kCharacterBypassID = "character_bypass";

inline constexpr int kCharacterTypes=7;
inline constexpr const char* kCustomTypeID="character_custom_type";
inline constexpr const char* kPlasmaModeID="character_plasma_mode";
inline constexpr std::array<const char*,7> kCharacterNames{"None","Tube","Plasma","Optical Spring","Ferrofluid","Neon Wavefolder","Rotary"};
inline constexpr std::array<std::array<const char*,7>,4> kCustomIDs{{
    {"character_plasma_drive","character_plasma_ignition","character_plasma_sustain","character_plasma_character","character_plasma_tone","character_plasma_mix","character_plasma_output"},
    {"character_spring_drive","character_spring_decay","character_spring_tension","character_spring_pickup","character_spring_damping","character_spring_mix","character_spring_output"},
    {"character_ferro_cutoff","character_ferro_resonance","character_ferro_sensitivity","character_ferro_response","character_ferro_polarity","character_ferro_mix","character_ferro_output"},
    {"character_neon_drive","character_neon_folds","character_neon_symmetry","character_neon_bias","character_neon_tone","character_neon_mix","character_neon_output"}
}};
inline constexpr std::array<std::array<const char*,7>,4> kCustomNames{{
    {"Drive","Ignition","Sustain","Character","Tone","Mix","Output"},
    {"Drive","Decay","Tension","Pickup","Damping","Mix","Output"},
    {"Cutoff","Resonance","Sensitivity","Response","Polarity","Mix","Output"},
    {"Drive","Folds","Symmetry","Bias","Tone","Mix","Output"}
}};
inline constexpr std::array<std::array<float,7>,4> kCustomDefaults{{
    {.35f,.15f,.4f,.35f,.65f,.35f,.667f},     // Plasma Hybrid, 0 dB
    {.625f,.6f,.5f,.35f,.5f,.28f,.75f},      // Optical Spring, +3 dB
    {.4f,.35f,.62f,.3f,1.f,.55f,.667f},      // Ferrofluid, 0 dB
    {.3f,.3f,.5f,.5f,.65f,.45f,.417f}        // Neon Wavefolder, -9 dB
}};
inline constexpr const char* kRotaryEnableID="character_rotary_enable";
inline constexpr std::array<const char*,5> kRotaryIDs{"character_rotary_motion","character_rotary_wheel_depth","character_rotary_speed","character_rotary_mix","character_rotary_output"};
inline constexpr std::array<float,5> kRotaryDefaults{.3f,1.f,0.f,.75f,.5f};
// DSP-37 factory voicings. Keep output trims unchanged (matched level references)
// and retain the original defaults above for legacy state decoding.
inline constexpr std::array<float, 7> kFactoryTube { .55f, .66f, .54f, .58f, .47f, .74f, .575f };
inline constexpr std::array<std::array<float, 7>, 4> kFactoryCustom {{
    { .60f, .39f, .26f, .68f, .67f, .43f, .745f }, // Plasma
    { .64f, .76f, .72f, .57f, .39f, .24f, .72f },  // Optical Spring
    { .32f, .44f, .82f, .36f, 1.f, .51f, .565f },  // Ferrofluid
    { .37f, .40f, .62f, .54f, .68f, .34f, .30f }   // Neon
}};
inline constexpr std::array<float, 5> kFactoryRotary { .71f, .68f, 1.f, .42f, .49f };

struct DeviceTelemetry {
    std::array<float,8> values{};
    std::array<float,32> input{},wet{};
};

struct CharacterState {
    int type{}; // None, Tube, Plasma, Optical Spring, Ferrofluid, Neon.
    int legacyType{}; // underlying None/Tube automation while a custom device is selected
    int position{1}; // 0 start; 1 end
    bool bypass{};
    bool autoLevel{};
    bool tubeHeadroom{};
    bool tubeAttack{};
    bool tubeVintage{};
    bool matchedLevel{}; // DSP-33 session profile, independent of the on/off switch
    int plasmaMode{1}; // 0 Legacy, 1 Hybrid
    std::array<float,5> rotary{kRotaryDefaults};
    std::array<float, 7> tube{kTubeDefaults};
    std::array<std::array<float,7>,4> custom{kCustomDefaults};
};

inline void applyFactoryCharacterVoicings(CharacterState& state) noexcept
{
    state.tubeHeadroom = true;
    state.tubeAttack = true;
    state.tubeVintage = true;
    state.tube = kFactoryTube;
    state.custom = kFactoryCustom;
    state.rotary = kFactoryRotary;
    state.plasmaMode = 1;
}

// Audio-thread snapshot. Levels are linear RMS, not dB or a THD estimate.
// Change compares the mixed output with the latency-aligned dry waveform.
struct CharacterTelemetry {
    float inputRms{}, outputRms{}, changeRms{};
    bool active{};
    int type{};
    DeviceTelemetry device{};
    float analogDrop{};
    std::array<float,p6::P6Engine::kVoiceCount> analogDrift{};
    unsigned analogActive{};
};

// Setup on the host prepare thread; all subsequent calls belong to the stream
// owner. The one tube is retained, not allocated when the carousel changes.
class CharacterFx {
public:
    CharacterFx();
    ~CharacterFx();
    void prepare(double sampleRate);
    void setState(const CharacterState&) noexcept;
    void setTubeView(unsigned mode) noexcept; // Audio thread: 0 hidden, 1 meters, 2 scope
    bool readTubeFrame(TubeFrame&,std::uint32_t&) const noexcept; // UI thread
    void setModWheel(float amount) noexcept;
    p6::StereoSample process(p6::StereoSample) noexcept;
    // Route changes fade the complete output to silence, swap at zero, then
    // fade in after priming the delay. Moving a live Spring retains its tail.
    // Call once per rendered sample.
    bool advanceRoute() noexcept;
    bool beforeEffects() const noexcept;
    float routeGain() const noexcept;
    int latency() const noexcept;
    float excitation() const noexcept;
    CharacterTelemetry telemetry() const noexcept;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace p6plugin
