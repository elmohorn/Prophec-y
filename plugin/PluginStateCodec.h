#pragma once
#include "p6/P6Engine.h"

#include "p6/P6PatchState.h"
#include "CharacterFx.h"
#include "OutputStage.h"

#include <array>
#include <cstdint>
#include <span>
#include <optional>
#include <string>
#include <vector>

namespace p6plugin {

using Behavior = p6::P6Engine::Behavior;
inline constexpr std::array<const char*, Behavior::Count> kAnalogIDs{
    "analog_enabled", "analog_drift", "analog_coupling", "analog_sag", "analog_recovery", "analog_warmth"};


struct WrapperState {
    Behavior::Settings analog = Behavior::defaults;
    p6::P6PatchState patch;
    std::array<std::uint16_t, 4> sequenceControls{}; // NRPN 168..171
    std::array<std::uint8_t, 8> extras{};            // wrapper/runtime controls
    std::uint8_t presetAttenuation{}; // tenths of a dB after FX, outside hardware SysEx
    float masterOutputDb{kNewMasterDb};          // global output; absent legacy states use unity
    std::uint8_t midiInputChannel{}; // 0 Omni, 1..16 single MIDI channel
    bool arpCharacterEnabled{};
    bool arpCharacterFreeze{};
    std::uint8_t arpCharacterMask{255};
    std::uint8_t arpCharacterRhythm{8};
    float arpCharacterMotion{};
    float arpTension{};
    std::uint8_t arpStyle{}, arpKey{}, arpLength{1};
    std::uint32_t arpVariationSeed{0x735a2d97u};
    CharacterState character{};                   // never part of Prophet SysEx
};

inline constexpr std::array<std::uint8_t, 4> kStateMagic { 'P', '6', 'V', '1' };
inline constexpr std::uint16_t kStateVersion = 14;
inline constexpr std::size_t kV1StateBytes = 4 + 2 + 2 + 2 + 1024 + 8 + 8;
inline constexpr std::size_t kV2StateBytes = kV1StateBytes + 3 + 14;
inline constexpr std::size_t kV3StateBytes = kV2StateBytes + 2;
inline constexpr std::size_t kV4StateBytes = kV3StateBytes + 57;
inline constexpr std::size_t kV5StateBytes = kV4StateBytes + 1;
inline constexpr std::size_t kV6StateBytes = kV5StateBytes + 1;
inline constexpr std::size_t kV7StateBytes = kV6StateBytes + 10;
inline constexpr std::size_t kV8StateBytes = kV7StateBytes + 10;
inline constexpr std::size_t kV9StateBytes = kV8StateBytes + 1;
inline constexpr std::size_t kV10StateBytes = kV9StateBytes + 2;
inline constexpr std::size_t kV11StateBytes = kV10StateBytes + 3;
inline constexpr std::size_t kV12StateBytes = kV11StateBytes + 1;
inline constexpr std::size_t kEncodedStateBytes = kV12StateBytes + 2*Behavior::Count;
inline constexpr const char* kMidiInputChannelID = "wrapper_midi_input_channel";

std::vector<std::uint8_t> encodeState(const WrapperState& state);
bool decodeState(std::span<const std::uint8_t> bytes, WrapperState& state);

// Optional DAW-only trailer. The sound prefix remains readable by older
// decoders and library programs never include session metadata.
struct SessionPreset {
    std::string id, name;
    std::vector<std::uint8_t> baseline;
};
void appendSessionPreset(std::vector<std::uint8_t>& sound, const SessionPreset&);
std::optional<SessionPreset> readSessionPreset(std::span<const std::uint8_t> session);

} // namespace p6plugin

