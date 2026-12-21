#pragma once

// Offline only. Warp the HP knob in semitone space, before modulation.
// Preserve the original curve up to 36 and at the top. Match first
// derivatives at all joins to avoid abrupt changes during automation.
inline double hybridHighPass(double raw)
{
    if (raw <= 36.0 || raw >= 164.0) return raw;
    if (raw < 44.0) {
        const double x = raw - 36.0;
        return raw - 0.6 * x * x / 16.0;
    }
    if (raw <= 96.0) return raw - 0.6 * (raw - 40.0);
    // Hermite interpolation of the offset from the stock law.
    const double t = (raw - 96.0) / 68.0;
    const double u = 1.0 - t;
    return raw - u * u * (33.6 * (1.0 + 2.0 * t) + 40.8 * t);
}
