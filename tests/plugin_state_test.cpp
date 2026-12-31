#include "PluginStateCodec.h"
#include "p6/NrpnCodec.h"
#include "p6/ParameterRegistry.h"
#include "p6/ProgramLayout.h"
#include "p6/SysexCodec.h"

#include <array>
#include <cstdint>
#include <iostream>
#include <cmath>
#include <unordered_set>

#define P6_CHECK(expr) \
    do { \
        if (!(expr)) { \
            std::cerr << "CHECK failed: " #expr << " at " << __FILE__ << ':' << __LINE__ << '\n'; \
            return 1; \
        } \
    } while (false)

int main()
{
    // Catch accidental std::array over-sizing: a default-initialised trailing
    // SerializedParameterInfo previously created a duplicate NRPN 0 parameter
    // with min == max, which JUCE normalised to NaN and pluginval correctly
    // rejected. Every serialized entry must be real, uniquely addressable, and
    // backed by registry metadata.
    const auto layout = p6::serializedParameterLayout();
    P6_CHECK(layout.size() == 87);
    std::unordered_set<std::uint16_t> seenNrpns;
    std::unordered_set<std::size_t> seenOffsets;
    for (const auto& entry : layout)
    {
        P6_CHECK(!entry.name.empty());
        P6_CHECK(entry.maximum > entry.minimum);
        P6_CHECK(seenNrpns.insert(entry.nrpn).second);
        P6_CHECK(seenOffsets.insert(entry.sysexOffset).second);
        P6_CHECK(p6::findProgramParameter(entry.nrpn) != nullptr);
    }

    p6plugin::WrapperState a;
    a.patch.bank = -1;
    a.patch.program = 499;
    for (std::size_t i = 0; i < a.patch.rawPayload.size(); ++i)
        a.patch.rawPayload[i] = static_cast<std::uint8_t>((i * 73u + 19u) & 0xffu);

    // Make the visible name bytes valid but retain arbitrary data everywhere else.
    constexpr char name[] = "State Roundtrip";
    for (std::size_t i = 0; i < p6::SysexCodec::kPatchNameLength; ++i)
        a.patch.rawPayload[p6::SysexCodec::kPatchNameOffset + i] = i < sizeof(name) - 1
            ? static_cast<std::uint8_t>(name[i]) : static_cast<std::uint8_t>(' ');
    p6::populateRawParametersFromPayload(a.patch);

    a.sequenceControls = { 1, 37, 2, 3 };
    a.extras = { 3, 2, 1, 1, 0, 1, 1, 1 };
    a.midiInputChannel=16;
    a.character.type=1;a.character.position=0;a.character.bypass=true;
    a.character.autoLevel=true;
    a.character.plasmaMode=1;
    a.character.tube={.123f,.456f,.789f,.1f,.2f,.3f,.9f};

    a.presetAttenuation=15;
    const auto bytes = p6plugin::encodeState(a);
    P6_CHECK(bytes.size() == p6plugin::kV12StateBytes);

    p6plugin::WrapperState b;
    P6_CHECK(p6plugin::decodeState(bytes, b));
    P6_CHECK(b.presetAttenuation==15);
    P6_CHECK(b.analog==p6plugin::Behavior::defaults);
    auto extended=b;
    extended.analog={1,.2f,.3f,.4f,.5f,.6f};
    auto v13=p6plugin::encodeState(extended);
    P6_CHECK(v13.size()==p6plugin::kEncodedStateBytes && v13[4]==13);
    auto restored=b;
    P6_CHECK(p6plugin::decodeState(v13,restored) && restored.analog==extended.analog);
    P6_CHECK(restored.presetAttenuation==15);
    P6_CHECK(!restored.character.matchedLevel);
    for(bool enabled : {false,true}) {
        auto current=b;
        current.character.matchedLevel=true;
        current.character.autoLevel=enabled;
        auto session=p6plugin::encodeState(current);
        P6_CHECK(session[4]==14 && session.size()==p6plugin::kEncodedStateBytes);
        p6plugin::appendSessionPreset(session,{"alpha","Matched",bytes});
        P6_CHECK(p6plugin::readSessionPreset(session).has_value());
        P6_CHECK(p6plugin::decodeState(session,restored) && restored.character.matchedLevel);
        P6_CHECK(restored.character.autoLevel==enabled);
        P6_CHECK(!restored.character.tubeHeadroom);
        current.character.tubeHeadroom=true;
        auto v15=p6plugin::encodeState(current);
        P6_CHECK(v15[4]==15 && v15.size()==p6plugin::kEncodedStateBytes);
        p6plugin::appendSessionPreset(v15,{"alpha","Headroom",bytes});
        P6_CHECK(p6plugin::readSessionPreset(v15).has_value());
        P6_CHECK(p6plugin::decodeState(v15,restored) && restored.character.tubeHeadroom);
        P6_CHECK(!restored.character.tubeAttack);
        current.character.tubeAttack=true;
        auto v16=p6plugin::encodeState(current);
        P6_CHECK(v16[4]==16 && v16.size()==p6plugin::kEncodedStateBytes);
        p6plugin::appendSessionPreset(v16,{"alpha","Attack",bytes});
        P6_CHECK(p6plugin::readSessionPreset(v16).has_value());
        P6_CHECK(p6plugin::decodeState(v16,restored) && restored.character.tubeHeadroom && restored.character.tubeAttack);
        P6_CHECK(!restored.character.tubeVintage);
        current.character.tubeVintage=true;
        auto v17=p6plugin::encodeState(current);
        P6_CHECK(v17[4]==17 && v17.size()==p6plugin::kEncodedStateBytes);
        p6plugin::appendSessionPreset(v17,{"alpha","Vintage",bytes});
        P6_CHECK(p6plugin::readSessionPreset(v17).has_value());
        P6_CHECK(p6plugin::decodeState(v17,restored) && restored.character.tubeVintage);
        P6_CHECK(restored.character.tubeAttack && restored.character.tubeHeadroom);
        P6_CHECK(restored.character.autoLevel==enabled);
    }
    auto corrupt=v13;
    corrupt.back()=255;
    P6_CHECK(!p6plugin::decodeState(corrupt,restored));
    corrupt.pop_back();
    P6_CHECK(!p6plugin::decodeState(corrupt,restored));
    p6plugin::appendSessionPreset(v13,{"alpha","Analog",bytes});
    P6_CHECK(p6plugin::readSessionPreset(v13).has_value());
    P6_CHECK(p6plugin::decodeState(bytes,restored) && restored.analog==b.analog);

    auto invalidTrim=bytes;
    invalidTrim.back()=255;
    P6_CHECK(!p6plugin::decodeState(invalidTrim,b) && b.presetAttenuation==15);
    auto prior=bytes;
    prior.resize(p6plugin::kV11StateBytes);
    prior[4]=11;
    p6plugin::WrapperState migrated=b;
    P6_CHECK(p6plugin::decodeState(prior,migrated) && migrated.presetAttenuation==0);
    P6_CHECK(p6plugin::encodeState(migrated)==prior);
    P6_CHECK(b.patch.bank == a.patch.bank);
    P6_CHECK(b.patch.program == a.patch.program);
    P6_CHECK(b.patch.rawPayload == a.patch.rawPayload);
    P6_CHECK(b.patch.name == "State Roundtrip");
    P6_CHECK(b.sequenceControls == a.sequenceControls);
    P6_CHECK(b.extras == a.extras);
    P6_CHECK(b.midiInputChannel==16);
    P6_CHECK(b.character.type==1 && b.character.position==0 && b.character.bypass);
    P6_CHECK(b.character.plasmaMode==1);
    P6_CHECK(b.character.autoLevel);
    for(std::size_t i=0;i<a.character.tube.size();++i)
        P6_CHECK(std::abs(b.character.tube[i]-a.character.tube[i])<.00001f);
    // Previous sessions contain no extension and must reopen with None.
    auto legacy=bytes;legacy.resize(p6plugin::kV1StateBytes);legacy[4]=1;legacy[5]=0;
    P6_CHECK(p6plugin::decodeState(legacy,b));
    P6_CHECK(b.character.type==0 && b.character.tube==p6plugin::kTubeDefaults);
    P6_CHECK(b.patch.rawPayload==a.patch.rawPayload);
    auto version8 = bytes;
    version8.resize(p6plugin::kV8StateBytes);
    version8[4] = 8;
    P6_CHECK(p6plugin::decodeState(version8,b));
    P6_CHECK(!b.character.autoLevel);
    P6_CHECK(b.character.tube == a.character.tube);
    auto invalidAutoLevel = bytes;
    invalidAutoLevel[p6plugin::kV9StateBytes-1] = 2;
    P6_CHECK(!p6plugin::decodeState(invalidAutoLevel,b));
    auto invalid=bytes;invalid[p6plugin::kV1StateBytes]=9;
    P6_CHECK(!p6plugin::decodeState(invalid,b));

    auto broken = bytes;
    broken[0] = 'X';
    P6_CHECK(!p6plugin::decodeState(broken, b));
    P6_CHECK(!p6plugin::decodeState(std::span<const std::uint8_t>(bytes.data(), bytes.size() - 1), b));

    // Both sound versions remain readable without interpreting the DAW trailer.
    for (int trim : {0, 35}) {
        p6plugin::WrapperState original;
        original.presetAttenuation = static_cast<std::uint8_t>(trim);
        const auto baseline = p6plugin::encodeState(original);
        original.patch.rawPayload[1023] = 213;
        const auto sound = p6plugin::encodeState(original);
        auto session = sound;
        const std::string name = "Org\xc3\xa1nico";
        p6plugin::appendSessionPreset(session, {"user-2", name, baseline});
        const auto meta = p6plugin::readSessionPreset(session);
        P6_CHECK(meta && meta->id == "user-2" && meta->name == name && meta->baseline == baseline);
        P6_CHECK(p6plugin::decodeState(session, b) && p6plugin::encodeState(b) == sound);
        for (std::size_t n=0; n<session.size(); ++n)
            P6_CHECK(!p6plugin::readSessionPreset({session.data(),n}));
        session[sound.size()+10] ^= 1;
        P6_CHECK(!p6plugin::readSessionPreset(session));
        P6_CHECK(p6plugin::decodeState(session,b) && p6plugin::encodeState(b) == sound);
    }

    std::cout << "p6 wrapper state/layout v0.17 tests passed\n";
    return 0;
}
