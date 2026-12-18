#pragma once
#include <cmath>

namespace p6 {
// Symmetric, monotone soft saturation with unity gain through the knee.
// Applied to the sum, once per internal sample, before the high-pass filter.
inline double sonicMixer(double x) noexcept
{
    constexpr double knee = .65;
    const double excess = std::abs(x) - knee;
    if (excess <= 0.) return x;
    return std::copysign(knee + excess / std::sqrt(1. + .85 * excess * excess), x);
}
}
