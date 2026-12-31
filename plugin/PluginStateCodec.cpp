#include "PluginStateCodec.h"

#include "p6/NrpnCodec.h"
#include "p6/ProgramLayout.h"
#include "p6/SysexCodec.h"

#include <algorithm>
#include <cstddef>
#include <cmath>

namespace p6plugin {
namespace {

void putU16(std::vector<std::uint8_t>& out, std::uint16_t value)
{
    out.push_back(static_cast<std::uint8_t>(value & 0xffu));
    out.push_back(static_cast<std::uint8_t>((value >> 8u) & 0xffu));
}

std::uint16_t getU16(std::span<const std::uint8_t> bytes, std::size_t& offset)
{
    const auto lo = static_cast<std::uint16_t>(bytes[offset++]);
    const auto hi = static_cast<std::uint16_t>(bytes[offset++]);
    return static_cast<std::uint16_t>(lo | (hi << 8u));
}

void populateName(p6::P6PatchState& patch)
{
    patch.name.clear();
    patch.name.reserve(p6::SysexCodec::kPatchNameLength);
    for (std::size_t i = 0; i < p6::SysexCodec::kPatchNameLength; ++i) {
        const auto c = patch.rawPayload[p6::SysexCodec::kPatchNameOffset + i];
        patch.name.push_back(c >= 32 && c <= 126 ? static_cast<char>(c) : ' ');
    }
    while (!patch.name.empty() && patch.name.back() == ' ')
        patch.name.pop_back();
}

} // namespace

std::vector<std::uint8_t> encodeState(const WrapperState& state)
{
    std::vector<std::uint8_t> out;
    out.reserve(kEncodedStateBytes);
    out.insert(out.end(), kStateMagic.begin(), kStateMagic.end());
    // Quantize before checking defaults to tolerate host normalization.
    std::array<std::uint16_t,Behavior::Count> analog{};
    bool extended = state.character.matchedLevel; // v14 to v17 retain the v13 layout.
    for (std::size_t i=0; i<analog.size(); ++i) {
        float value = std::isfinite(state.analog[i]) ? state.analog[i] : Behavior::defaults[i];
        if (i==Behavior::Enabled) value = value>=.5f ? 1.f : 0.f;
        analog[i] = static_cast<std::uint16_t>(std::lround(1000.f*std::clamp(value,0.f,1.f)));
        extended |= analog[i] != std::lround(1000.f*Behavior::defaults[i]);
    }
    const bool needsTrim = state.presetAttenuation != 0;
    const auto& fx = state.character;
    const auto version = !fx.matchedLevel ? (extended ? 13 : needsTrim ? 12 : 11)
                       : !fx.tubeHeadroom ? 14
                       : !fx.tubeAttack ? 15
                       : !fx.tubeVintage ? 16 : kStateVersion;
    putU16(out, static_cast<std::uint16_t>(version));
    putU16(out, static_cast<std::uint16_t>(static_cast<std::int16_t>(state.patch.bank)));
    putU16(out, static_cast<std::uint16_t>(static_cast<std::int16_t>(state.patch.program)));
    out.insert(out.end(), state.patch.rawPayload.begin(), state.patch.rawPayload.end());
    for (const auto value : state.sequenceControls)
        putU16(out, value);
    out.insert(out.end(), state.extras.begin(), state.extras.end());
    out.push_back(static_cast<std::uint8_t>(std::clamp(state.character.type,0,kCharacterTypes-1)));
    out.push_back(static_cast<std::uint8_t>(std::clamp(state.character.position,0,1)));
    out.push_back(static_cast<std::uint8_t>(state.character.bypass));
    for(std::size_t i=0;i<state.character.tube.size();++i) {
        const float v=state.character.tube[i];
        putU16(out,static_cast<std::uint16_t>(std::lround(1000.f*(std::isfinite(v)?std::clamp(v,0.f,1.f):kTubeDefaults[i]))));
    }
    const float db=std::isfinite(state.masterOutputDb)?std::clamp(state.masterOutputDb,-60.f,0.f):0.f;
    putU16(out,static_cast<std::uint16_t>(static_cast<std::int16_t>(std::lround(db*10.f))));
    for(std::size_t d=0;d<4;++d)for(std::size_t i=0;i<7;++i) {
        const float v=state.character.custom[d][i];
        putU16(out,static_cast<std::uint16_t>(std::lround(1000.f*(std::isfinite(v)?std::clamp(v,0.f,1.f):kCustomDefaults[d][i]))));
    }
    out.push_back(static_cast<std::uint8_t>(std::clamp(state.character.type<2?state.character.type:state.character.legacyType,0,1)));
    out.push_back(static_cast<std::uint8_t>(std::min<int>(state.midiInputChannel,16)));
    out.push_back(static_cast<std::uint8_t>(std::clamp(state.character.plasmaMode,0,1)));
    out.push_back(static_cast<std::uint8_t>(state.arpCharacterEnabled));
    out.push_back(static_cast<std::uint8_t>(state.arpCharacterFreeze));
    out.push_back(state.arpCharacterMask);
    out.push_back(std::min<std::uint8_t>(state.arpCharacterRhythm,8));
    putU16(out,static_cast<std::uint16_t>(std::lround(1000.f*(std::isfinite(state.arpCharacterMotion)?std::clamp(state.arpCharacterMotion,0.f,1.f):0.f))));
    putU16(out,static_cast<std::uint16_t>(state.arpVariationSeed&0xffffu));
    putU16(out,static_cast<std::uint16_t>(state.arpVariationSeed>>16u));
    for(size_t i=0;i<5;++i){float v=state.character.rotary[i];putU16(out,static_cast<std::uint16_t>(std::lround(1000.f*(std::isfinite(v)?std::clamp(v,0.f,1.f):kRotaryDefaults[i]))));}
    out.push_back(static_cast<std::uint8_t>(state.character.autoLevel));
    const float tension=std::isfinite(state.arpTension)?std::clamp(state.arpTension,0.f,1.f):0.f;
    putU16(out,static_cast<std::uint16_t>(std::lround(1000.f*tension)));
    out.push_back(std::min<std::uint8_t>(3,state.arpStyle));
    out.push_back(std::min<std::uint8_t>(24,state.arpKey));
    out.push_back(std::min<std::uint8_t>(2,state.arpLength));
    if (needsTrim || extended) out.push_back(std::min<std::uint8_t>(120, state.presetAttenuation));
    if (extended) for (auto v : analog) putU16(out,v);
    return out;
}

bool decodeState(std::span<const std::uint8_t> bytes, WrapperState& state)
{
    if (bytes.size() < kV1StateBytes
        || !std::equal(kStateMagic.begin(), kStateMagic.end(), bytes.begin()))
        return false;

    std::size_t offset = kStateMagic.size();
    const auto version=getU16(bytes, offset);
    constexpr std::array<std::size_t, kStateVersion> sizes{
        kV1StateBytes, kV2StateBytes, kV3StateBytes, kV4StateBytes,
        kV5StateBytes, kV6StateBytes, kV7StateBytes, kV8StateBytes,
        kV9StateBytes, kV10StateBytes, kV11StateBytes, kV12StateBytes, kEncodedStateBytes, kEncodedStateBytes, kEncodedStateBytes, kEncodedStateBytes, kEncodedStateBytes};
    if (version < 1 || version > kStateVersion || bytes.size() < sizes[version - 1])
        return false;

    WrapperState decoded;
    decoded.character.matchedLevel=version>=14;
    decoded.character.tubeHeadroom=version>=15;
    decoded.character.tubeAttack=version>=16;
    decoded.character.tubeVintage=version>=17;
    decoded.character.plasmaMode=0; // Historical Plasma sessions retain Legacy DSP.
    decoded.masterOutputDb=0.f; // v1/v2 must retain the historical unity output

    decoded.patch.bank = static_cast<std::int16_t>(getU16(bytes, offset));
    decoded.patch.program = static_cast<std::int16_t>(getU16(bytes, offset));

    std::copy_n(bytes.begin() + static_cast<std::ptrdiff_t>(offset),
                decoded.patch.rawPayload.size(), decoded.patch.rawPayload.begin());
    offset += decoded.patch.rawPayload.size();

    p6::populateRawParametersFromPayload(decoded.patch);
    populateName(decoded.patch);

    for (std::size_t i = 0; i < decoded.sequenceControls.size(); ++i) {
        decoded.sequenceControls[i] = getU16(bytes, offset);
        p6::applyRawNrpn(decoded.patch,
                         { static_cast<std::uint16_t>(168 + i), decoded.sequenceControls[i] });
    }
    for (auto& value : decoded.extras)
        value = bytes[offset++];
    if(version>=2) {
        decoded.character.type=bytes[offset++];
        decoded.character.position=bytes[offset++];
        const auto bypass=bytes[offset++];
        if(decoded.character.type>(version>=8?6:version>=4?5:1) || decoded.character.position>1 || bypass>1) return false;
        decoded.character.bypass=bypass!=0;
        for(auto& v:decoded.character.tube) {
            const auto raw=getU16(bytes,offset);
            if(raw>1000) return false;
            v=static_cast<float>(raw)/1000.f;
        }
    }

    if(version>=3) {
        const auto raw=static_cast<std::int16_t>(getU16(bytes,offset));
        if(raw>0 || raw < -600)return false;
        decoded.masterOutputDb=static_cast<float>(raw)/10.f;
    }
    if(version>=4)for(auto& device:decoded.character.custom)for(auto& v:device) {
        const auto raw=getU16(bytes,offset);if(raw>1000)return false;v=static_cast<float>(raw)/1000.f;
    }
    decoded.character.legacyType=decoded.character.type<2?decoded.character.type:0;
    if(version>=4){const auto legacy=bytes[offset++];if(legacy>1)return false;decoded.character.legacyType=legacy;}
    if(version>=5){decoded.midiInputChannel=bytes[offset++];if(decoded.midiInputChannel>16)return false;}
    if(version>=6){decoded.character.plasmaMode=bytes[offset++];if(decoded.character.plasmaMode>1)return false;}
    if(version>=7) {
        const auto enabled=bytes[offset++],freeze=bytes[offset++];
        decoded.arpCharacterMask=bytes[offset++];decoded.arpCharacterRhythm=bytes[offset++];
        const auto motion=getU16(bytes,offset);
        if(enabled>1||freeze>1||decoded.arpCharacterRhythm>8||motion>1000)return false;
        decoded.arpCharacterEnabled=enabled!=0;decoded.arpCharacterFreeze=freeze!=0;
        decoded.arpCharacterMotion=static_cast<float>(motion)/1000.f;
        const auto seedLow=getU16(bytes,offset),seedHigh=getU16(bytes,offset);
        decoded.arpVariationSeed=static_cast<std::uint32_t>(seedLow)|(static_cast<std::uint32_t>(seedHigh)<<16u);
    }
    if(version>=8)for(auto& v:decoded.character.rotary){auto raw=getU16(bytes,offset);if(raw>1000)return false;v=static_cast<float>(raw)/1000.f;}
    if(version>=9) {
        const auto autoLevel=bytes[offset++];
        if(autoLevel>1)return false;
        decoded.character.autoLevel=autoLevel!=0;
    }
    if(version>=10) {
        const auto tension=getU16(bytes,offset);
        if(tension>1000)return false;
        decoded.arpTension=static_cast<float>(tension)/1000.f;
    }
    if(version>=11) {
        decoded.arpStyle=bytes[offset++];
        decoded.arpKey=bytes[offset++];
        decoded.arpLength=bytes[offset++];
        if(decoded.arpStyle>3 || decoded.arpKey>24 || decoded.arpLength>2)return false;
    }
    if (version >= 12) {
        decoded.presetAttenuation = bytes[offset++];
        if (decoded.presetAttenuation > 120) return false;
    }
    if (version >= 13) {
        for (auto& value : decoded.analog) {
            const auto raw = getU16(bytes,offset);
            if (raw>1000) return false;
            value = raw/1000.f;
        }
        const auto enabled = decoded.analog[Behavior::Enabled];
        if (enabled!=0.f && enabled!=1.f) return false;
    }
    state = std::move(decoded);
    return true;
}

namespace {
constexpr std::array<std::uint8_t, 4> presetTag{'P','I','D',1};
constexpr std::size_t maxText = 4096;

// Detect accidental damage to either the sound or its associated reference.
std::uint32_t checksum(std::span<const std::uint8_t> bytes)
{
    std::uint32_t hash = 2166136261u;
    for (auto byte : bytes) hash = (hash ^ byte) * 16777619u;
    return hash;
}
}

void appendSessionPreset(std::vector<std::uint8_t>& sound, const SessionPreset& preset)
{
    if (preset.id.size() > maxText || preset.name.size() > maxText ||
        preset.baseline.empty() || preset.baseline.size() > kEncodedStateBytes) return;
    sound.insert(sound.end(), presetTag.begin(), presetTag.end());
    for (auto size : {preset.id.size(), preset.name.size(), preset.baseline.size()})
        putU16(sound, static_cast<std::uint16_t>(size));
    sound.insert(sound.end(), preset.id.begin(), preset.id.end());
    sound.insert(sound.end(), preset.name.begin(), preset.name.end());
    sound.insert(sound.end(), preset.baseline.begin(), preset.baseline.end());
    const auto hash = checksum(sound);
    putU16(sound, static_cast<std::uint16_t>(hash));
    putU16(sound, static_cast<std::uint16_t>(hash >> 16));
}

std::optional<SessionPreset> readSessionPreset(std::span<const std::uint8_t> session)
{
    // Called after decodeState. Old sessions and damaged trailers fall back
    // to an unlinked snapshot without sacrificing the independently valid sound.
    if (session.size() < 6) return {};
    std::size_t pos = 4;
    const auto version = getU16(session, pos);
    if (version < 11 || version > kStateVersion) return {};
    pos = version == 11 ? kV11StateBytes : version == 12 ? kV12StateBytes : kEncodedStateBytes;
    if (session.size() < pos + presetTag.size() + 6 + 4 ||
        !std::equal(presetTag.begin(), presetTag.end(), session.begin() + pos)) return {};
    pos += presetTag.size();
    const auto idSize = getU16(session, pos);
    const auto nameSize = getU16(session, pos);
    const auto baseSize = getU16(session, pos);
    if (idSize > maxText || nameSize > maxText || baseSize > kEncodedStateBytes ||
        session.size() != pos + idSize + nameSize + baseSize + 4) return {};
    auto end = session.size() - 4;
    const auto hash = checksum(session.first(end));
    if (getU16(session, end) != (hash & 0xffffu) || getU16(session, end) != (hash >> 16)) return {};
    const auto* text = reinterpret_cast<const char*>(session.data() + pos);
    if (std::find(text, text + idSize + nameSize, '\0') != text + idSize + nameSize) return {};
    const auto base = session.subspan(pos + idSize + nameSize, baseSize);
    WrapperState checked;
    if (!decodeState(base, checked)) return {};
    return SessionPreset{std::string(text, idSize), std::string(text + idSize, nameSize),
                         std::vector<std::uint8_t>(base.begin(), base.end())};
}

} // namespace p6plugin
