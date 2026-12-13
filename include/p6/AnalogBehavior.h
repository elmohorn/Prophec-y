#pragma once
#include "p6/AnalogSlop.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace p6 {
struct AnalogOffsets {
    double centsA{}, centsB{}, cutoffSemitones{}, drive{1.0};
};

// All supply time constants run at the host rate, independent of oversampling.
template<std::size_t N>
class AnalogBehavior {
public:
    enum Control : std::size_t { Enabled, Drift, Coupling, Sag, Recovery, Warmth, Count };
    using Settings = std::array<float, Count>;
    static constexpr Settings defaults{0, .35f, .75f, .5f, .5f, .25f};

    void prepare(double rate) noexcept {
        rate_ = rate;
        attack_ = pole(.080);
        smooth_ = pole(.010);
        release_ = pole(.500);
        target_ = current_ = defaults;
        reset();
        for (std::size_t i=0; i<noise_.size(); ++i)
            noise_[i].prepare(rate, 0xb5297a4du * static_cast<unsigned>(i+1));
    }
    void reset() noexcept {
        shared_ = 0;
        local_.fill(0);
        current_[Enabled] = 0;
        for (auto& source : noise_) source.reset();
    }
    void set(Settings next) noexcept {
        for (std::size_t i=0; i<Count; ++i)
            next[i] = std::isfinite(next[i]) ? std::clamp(next[i],0.f,1.f) : defaults[i];
        if (target_[Recovery] != next[Recovery])
            release_ = pole(.1 + .8 * next[Recovery]);
        target_ = next;
    }
    bool active() const noexcept { return target_[Enabled] || current_[Enabled]; }

    void advance(const std::array<double,N>& levels) noexcept {
        for (auto i : {Enabled, Drift, Coupling, Sag, Warmth}) {
            const double diff = target_[i] - current_[i];
            current_[i] = std::abs(diff)<1.e-5 ? target_[i] : current_[i]+smooth_*diff;
        }
        double sum = 0;
        for (std::size_t i=0; i<N; ++i) {
            const double level = std::clamp(levels[i],0.,1.);
            sum += level;
            follow(local_[i],level);
        }
        follow(shared_,sum/N);
        if (!active()) reset();
    }
    AnalogOffsets offsets(std::size_t i) noexcept {
        const double mix = current_[Enabled];
        const double load = local_[i]/N + current_[Coupling]*(shared_-local_[i]/N);
        const double sag = mix*current_[Sag]*load;
        const double drift = mix*current_[Drift]*4.;
        return {drift*noise_[2*i].process()-3.*sag,
                drift*noise_[2*i+1].process()-3.*sag,
                -1.44*sag, 1.+.35*sag+.5*mix*current_[Warmth]};
    }
private:
    double pole(double seconds) const noexcept { return -std::expm1(-1./(rate_*seconds)); }
    void follow(double& value, double demand) const noexcept {
        value += (demand>value ? attack_ : release_)*(demand-value);
        if (value<1.e-12) value=0;
    }
    double rate_{48000}, attack_{}, release_{}, smooth_{}, shared_{};
    Settings target_{defaults}, current_{defaults};
    std::array<double,N> local_{};
    std::array<AnalogSlop,N*2> noise_{};
};
} // namespace p6
