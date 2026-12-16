#pragma once
#include "../../ArpCharacterParameters.h"
#include "../../CharacterFx.h"
#include "../../PluginStateCodec.h"
#include <array>
#include <string>

namespace p6plugin {
// Keep the two mixer aliases in panel order. The editor subscribes once per ID.
// The restore probe uses this same list against the real host parameter layout.
template<class Visit>
void visitWebParameters(Visit append)
{
    constexpr std::array<int,30> kKnobNrpn{0,3,4,2,5,8,9,7,45,46,77,49,120,128,143,144,
                                           88,89,78,79,80,81,67,68,69,70,30,33,63,62};
    constexpr std::array<int,4> kFaderNrpn{2,7,27,32};
    constexpr std::array<int,14> kSwitchNrpn{135,145,146,147,148,149,91,93,94,95,97,156,29,71};
    const auto nrpnId=[](int number){
        auto digits=std::to_string(number);
        return "nrpn_"+std::string(4-digits.size(),'0')+digits;
    };
    for(int nrpn:kKnobNrpn)append(nrpnId(nrpn));
    for(int nrpn:kFaderNrpn)append(nrpnId(nrpn));
    for(int nrpn:kSwitchNrpn)append(nrpnId(nrpn));
    // Panel 02 uses existing program parameters, including both FX banks.
    for(const int nrpn : {1,6,10,11,28,31,48,50,51,52,64,66,82,96,98,109,
                          110,111,112,113,114,115,121,122,123,124,129,130,131,132,157,158})
        append(nrpnId(nrpn));
    append("wrapper_master_output_db");
    append("wrapper_oversampling");
    append(p6plugin::kMidiInputChannelID);
    append("wrapper_arp_hold");
    append("wrapper_arp_beat_sync");
    append("wrapper_clock_source");
    for(const int nrpn:{47,90,119,127,161,162,163})append(nrpnId(nrpn));
    append(nrpnId(167));
    append(nrpnId(169));
    append("runtime_sequence_play");
    append("arp_character_rhythm");
    append("arp_character_motion");
    append("arp_tension");
    append(p6plugin::kArpStyleID);
    append(p6plugin::kArpKeyID);
    append(p6plugin::kArpLengthID);
    append("arp_character_enabled");
    for(const auto* id:p6plugin::kArpStepIDs)append(id);
    append(nrpnId(160));
    append("character_bypass");
    for (const auto* id : kAnalogIDs) append(id);
    append(p6plugin::kCharacterAutoLevelID);
    append("character_type");
    append("character_custom_type");
    append("character_position");
    append("character_plasma_mode");
    append(p6plugin::kRotaryEnableID);
    for(const auto* id:p6plugin::kRotaryIDs)append(id);
    for (const auto* id : p6plugin::kTubeIDs) append(id);
    for (const auto& device : p6plugin::kCustomIDs)
        for (const auto* id : device) append(id);
}
} // namespace p6plugin
