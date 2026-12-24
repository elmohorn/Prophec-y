#pragma once
#include "p6/NrpnCodec.h"
#include <string_view>

namespace p6plugin {
// Apply once to the playback copy. PresetEntry::original keeps the hardware dump.
inline void voiceBundledPreset(std::string_view collection, p6::P6PatchState& patch)
{
    if (collection != "sequential-omom" || patch.bank != 0) return;
    if (patch.program == 0 && patch.name == "Tuba AB") {
        p6::applyRawNrpn(patch, {45, 30}); // LP floor for the sustain after the short attack
        p6::applyRawNrpn(patch, {47, 1});  // half keyboard tracking
    } else if (patch.program == 1 && patch.name == "Jarre AB") {
        p6::applyRawNrpn(patch, {62, 112}); // program volume only
    } else if (patch.program == 5 && patch.name == "Ghost Raid AB") {
        p6::applyRawNrpn(patch, {45, 82}); // retain the pitch sweep and fully wet B
        p6::applyRawNrpn(patch, {47, 2});  // follow the octave of the played note
    }
}
}
