#pragma once
#include "p6/ParameterMapper.h"
#include <algorithm>
#include <stdexcept>
#include <string_view>

namespace son01 {
// Offline only. The interpolated maximum is evaluated once per static patch.
inline double maximum(std::string_view profile, unsigned raw, double target)
{
    if (profile=="default") return 10.;
    if (profile=="full") return target;
    if (profile!="tail80" && profile!="tail96")
        throw std::invalid_argument("Unknown VCA profile");
    const double knee=profile=="tail80"?80.:96.;
    const double x=std::clamp((double(raw)-knee)/(127.-knee),0.,1.);
    return 10.+(target-10.)*x*x*(3.-2.*x);
}

inline void setProfile(p6::MapperCalibration& c, std::string_view profile,
                       unsigned attack, unsigned decay, unsigned release)
{
    c.ampAttackMaxSeconds=maximum(profile,attack,22.);
    c.ampDecayMaxSeconds=maximum(profile,decay,22.);
    c.ampReleaseMaxSeconds=maximum(profile,release,14.);
}

inline void apply(p6::MapperCalibration& c, std::string_view profile, const p6::P6PatchState& patch)
{
    const auto raw=[&](unsigned id) -> unsigned {
        for (const auto& p:patch.rawParameters) if (p.id==id) return p.raw;
        throw std::invalid_argument("Missing VCA control");
    };
    setProfile(c,profile,raw(67),raw(68),raw(70));
}
}
