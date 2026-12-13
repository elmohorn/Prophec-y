#pragma once
#include <cstdint>
#include <algorithm>
#include <array>
#include <cmath>

namespace p6 {
struct AnalogOffsets {
    double centsA{}, centsB{}, cutoffSemitones{}, drive{1.0}, warmth{};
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
        thermalPole_ = pole(2.8);
        oscillatorPole_ = pole(.85);
        random_ = 0xb5297a4du;
    }
    void reset() noexcept {
        shared_ = 0;
        local_.fill(0);
        current_[Enabled] = 0;
        thermal_.fill(0);
        goals_.fill(0);
        untilUpdate_ = 0;
        thermalTick_ = 0;
    }
    void set(Settings next) noexcept {
        for (std::size_t i=0; i<Count; ++i)
            next[i] = std::isfinite(next[i]) ? std::clamp(next[i],0.f,1.f) : defaults[i];
        if (target_[Recovery] != next[Recovery])
            release_ = pole(.1 + .8 * next[Recovery]);
        // Recall an inactive patch without briefly applying the previous tone.
        if (!active()) {
            current_ = next;
            current_[Enabled] = 0;
        }
        target_ = next;
    }
    bool active() const noexcept { return target_[Enabled] || current_[Enabled]; }

    void advance(const std::array<double,N>& levels) noexcept {
        for (auto i : {Enabled, Drift, Coupling, Sag, Warmth}) {
            const double diff = target_[i] - current_[i];
            current_[i] = std::abs(diff)<1.e-5 ? target_[i] : current_[i]+smooth_*diff;
        }
        // A common thermal mass and independent oscillator tolerances.
        // Hold targets for a second, with a new common target every four.
        if (untilUpdate_ <= 0) {
            untilUpdate_ += rate_;
            if (thermalTick_++ % 4 == 0) goals_[0] = nextTarget();
            for (std::size_t i=1; i<goals_.size(); ++i) goals_[i] = nextTarget();
        }
        --untilUpdate_;
        for (std::size_t i=0; i<goals_.size(); ++i)
            thermal_[i] += (i ? oscillatorPole_ : thermalPole_)*(goals_[i]-thermal_[i]);
        double sum = 0;
        for (std::size_t i=0; i<N; ++i) {
            const double level = std::clamp(levels[i],0.,1.);
            sum += level;
            follow(local_[i],level);
        }
        follow(shared_,sum/N);
        if (!active()) reset();
    }
    double supplyDrop() const noexcept {
        double peak = 0;
        for (double demand : local_) peak = std::max(peak,demand);
        return drop(peak);
    }
    AnalogOffsets offsets(std::size_t i) const noexcept {
        const double sag = drop(local_[i]);
        const double drift = current_[Enabled]*current_[Drift]*4.;
        const double common = drift*.35*thermal_[0] - 3.*sag;
        const double warmth = current_[Enabled]*current_[Warmth];
        return {common + drift*.65*thermal_[2*i+1],
                common + drift*.65*thermal_[2*i+2],
                -1.44*sag, 1.+.14*sag+.12*warmth, warmth};
    }
private:
    double drop(double demand) const noexcept {
        const double local = demand/N;
        const double load = local + current_[Coupling]*(shared_-local);
        const double extra = std::max(0.,2.*current_[Sag]-1.);
        return current_[Enabled]*(current_[Sag]+.5*extra*extra)*load;
    }
    double nextTarget() noexcept {
        random_ ^= random_ << 13;
        random_ ^= random_ >> 17;
        random_ ^= random_ << 5;
        return static_cast<double>(random_)/2147483648. - 1.;
    }
    double pole(double seconds) const noexcept { return -std::expm1(-1./(rate_*seconds)); }
    void follow(double& value, double demand) const noexcept {
        value += (demand>value ? attack_ : release_)*(demand-value);
        if (value<1.e-12) value=0;
    }
    double rate_{48000}, attack_{}, release_{}, smooth_{}, shared_{};
    Settings target_{defaults}, current_{defaults};
    std::array<double,N> local_{};
    std::array<double,1+N*2> thermal_{}, goals_{};
    double thermalPole_{}, oscillatorPole_{}, untilUpdate_{};
    std::uint32_t random_{}, thermalTick_{};
};
} // namespace p6
