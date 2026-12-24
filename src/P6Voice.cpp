#include "p6/P6Voice.h"
#include "p6/SonicMixer.h"

#include <algorithm>
#include <cmath>

namespace p6 {

void P6Voice::prepare(double sampleRate, std::uint32_t seed, int oversampleFactor)
{
    hostSampleRate_ = std::max(8000.0, sampleRate);
    oversampleFactor_ = sanitizedOversampleFactor(oversampleFactor);
    sampleRate_ = hostSampleRate_ * static_cast<double>(oversampleFactor_);
    retriggerStep_ = 1.0 / (0.0004 * sampleRate_);
    controlAlpha_ = -std::expm1(-1.0 / (0.003 * sampleRate_));
    rng_ = seed ? seed : 1u;

    initialPhase1_ = phaseFromSeed(rng_ ^ 0x9e3779b9u);
    initialPhase2_ = phaseFromSeed(rng_ ^ 0x85ebca6bu);
    initialSubPhase_ = phaseFromSeed(rng_ ^ 0xc2b2ae35u);

    osc1_.prepare(sampleRate_);
    osc2_.prepare(sampleRate_);
    sub_.prepare(sampleRate_);
    sub_.setShape(0.0);
    sub_.setPulseWidth(0.5);
    slop1_.prepare(sampleRate_, rng_ ^ 0xa341316cu);
    slop2_.prepare(sampleRate_, rng_ ^ 0xc8013ea4u);
    ampEnv_.prepare(sampleRate_);
    filterEnv_.prepare(sampleRate_);
    lowPass_.prepare(sampleRate_);
    highPass_.prepare(sampleRate_);
    fixedOsc2ReferenceHz_ = midiToHz(60.0 + pitchBendSemitones_);
    basePitchCacheValid_ = false;
    configureDecimator();
    setParams(params_);
    reset();
}

void P6Voice::setParams(const VoiceParams& params)
{
    params_ = params;
    // Calibration can change even when both cutoff knobs stay still.
    hpCache_.valid = lpCache_.valid = false;
    if (!active_) {
        mixerBlend_ = params.sonicMixer02 ? 1. : 0.;
        osc1Shape_ = params.osc1.shape;
        osc2Shape_ = params.osc2.shape;
        lowPassControl_ = params.lowPass.cutoffControl;
        highPassControl_ = params.highPass.cutoffControl;
    }
    using Fall = ADSREnvelope::Fall;
    ampEnv_.setFall(params_.sonicAlpha01 ? Fall::SonicAmp : Fall::Standard);
    filterEnv_.setFall(params_.sonicAlpha01 ? Fall::SonicFilter : Fall::Standard);
    ampEnv_.setTimes(params_.ampAttack, params_.ampDecay, params_.ampRelease);
    ampEnv_.setSustain(params_.ampSustain);
    filterEnv_.setTimes(params_.filterAttack, params_.filterDecay, params_.filterRelease);
    filterEnv_.setSustain(params_.filterSustain);
    osc1_.setMeanNormalizationAmount(params_.osc1.meanNormalizationAmount);
    osc2_.setMeanNormalizationAmount(params_.osc2.meanNormalizationAmount);
    osc1_.setSyncResetPhase(params_.syncResetPhase);
    osc1_.setHardSyncCorrectionMode(params_.syncCorrectionMode);
}

void P6Voice::setPitchBendSemitones(double semitones)
{
    if (pitchBendSemitones_ == semitones)
        return;
    pitchBendSemitones_ = semitones;
    basePitchCacheValid_ = false;
    fixedOsc2ReferenceHz_ = midiToHz(60.0 + pitchBendSemitones_);
}

void P6Voice::noteOn(int midiNote, double velocity01,
                     bool retriggerEnvelope, bool resetEnvelopeFromZero,
                     std::optional<bool> keysOverlap)
{
    // A ringing release needs continuous gain but does not imply held keys.
    const bool ringing = active_ || !ampEnv_.isIdle();
    const bool legato = ringing && keysOverlap.value_or(ampEnv_.stage() != ADSREnvelope::Stage::Release);
    midiNote_ = midiNote;
    targetNote_ = static_cast<double>(midiNote);
    const bool glide = params_.glideOn &&
        ((params_.glideMode & 1u) ? legato : pitched_);
    if (!pitched_ || !glide) {
        glideNote_ = targetNote_;
        pitched_ = true;
    }
    const double seconds = std::max(params_.glideSeconds, 1.0e-6);
    glideStep_ = params_.glideMode >= 2
        ? std::abs(targetNote_ - glideNote_) / (seconds * sampleRate_)
        : 12.0 / (seconds * sampleRate_);
    cachedBasePitchNote_ = glideNote_ + pitchBendSemitones_;
    baseHz_ = midiToHz(cachedBasePitchNote_);
    basePitchCacheValid_ = true;
    velocity_ = std::clamp(velocity01, 0.0, 1.0);

    if (!ringing || retriggerEnvelope) {
        if (resetEnvelopeFromZero && ringing) {
            retriggerOrigin_ = previousDry_;
            // Simultaneous MIDI events before the first sample need no bridge.
            retriggerPhase_ = previousDry_ == 0.0 ? 1.0 : 0.0;
            ampEnv_.noteOnFromZero();
            filterEnv_.noteOnFromZero();
        } else {
            ampEnv_.noteOn();
            filterEnv_.noteOn();
        }
        lowPass_.start(params_.lowPass.resonance);
    }
    // A fresh attack takes the new velocity immediately. Only a ringing
    // envelope needs a continuous VCA gain when its voice is reassigned.
    if (ampEnv_.value() == 0.0)
        ampVelocityCurrent_ = velocity_;
    if (!ringing)
        openingPhase_ = (params_.lfo.amp || params_.aftertouch.amp) ? 0.0 : 1.0;
    active_ = true;
}

void P6Voice::noteOff()
{
    ampEnv_.noteOff();
    filterEnv_.noteOff();
}

void P6Voice::silence()
{
    // MIDI All Sound Off is a channel panic, not a synth lifecycle reset.
    // Kill only the audible envelope state. Oscillator/slop/filter history,
    // pitch/glide memory and decimator state continue running so the next note
    // does not acquire an artificial phase reset that the analog VCOs lack.
    ampEnv_.reset(0.0);
    filterEnv_.reset(0.0);
    openingPhase_ = 1.0;
    previousDry_ = 0.0;
    retriggerPhase_ = 1.0;
    active_ = false;
}

void P6Voice::reset()
{
    openingPhase_ = 1.0;
    previousDry_ = 0.0;
    retriggerPhase_ = 1.0;
    osc1_.reset(initialPhase1_);
    osc2_.reset(initialPhase2_);
    sub_.reset(initialSubPhase_);
    slop1_.reset();
    slop2_.reset();
    ampEnv_.reset(0.0);
    filterEnv_.reset(0.0);
    lowPass_.reset();
    mixerBlend_ = params_.sonicMixer02 ? 1. : 0.;
    highPass_.reset();
    active_ = false;
    pitched_ = false;
    glideNote_ = targetNote_ = static_cast<double>(midiNote_);
    glideStep_ = 0.0;
    basePitchCacheValid_ = false;
    fixedOsc2ReferenceHz_ = midiToHz(60.0 + pitchBendSemitones_);
    std::fill(decimatorHistory_.begin(), decimatorHistory_.end(), 0.0);
    decimatorWrite_ = 0;
    decimatorNonZeroSamples_ = 0;
}

double P6Voice::midiToHz(double note)
{
    return 440.0 * std::pow(2.0, (note - 69.0) / 12.0);
}

double P6Voice::phaseFromSeed(std::uint32_t seed)
{
    seed ^= seed >> 16;
    seed *= 0x7feb352du;
    seed ^= seed >> 15;
    seed *= 0x846ca68bu;
    seed ^= seed >> 16;
    return static_cast<double>(seed & 0x00ffffffu) / static_cast<double>(0x01000000u);
}

double P6Voice::PitchRatio::get(double octaves)
{
    if (octaves != exponent) {
        exponent = octaves;
        ratio = std::pow(2.0, octaves);
    }
    return ratio;
}

double P6Voice::filterBaseHz(double rawControl, bool highPass) const
{
    const double lawBaseHz = highPass && params_.highPassFilterBaseHz > 0.0
        ? params_.highPassFilterBaseHz : params_.filterBaseHz;
    const double lawSlope = highPass && params_.highPassFilterSemitonesPerRaw > 0.0
        ? params_.highPassFilterSemitonesPerRaw : params_.filterSemitonesPerRaw;
    double base = 0.0;
    if (highPass && params_.highPassFilterCurveExponent > 0.0 &&
        params_.highPassFilterTopHz > lawBaseHz) {
        const double control = std::clamp(rawControl, 0.0, 164.0) / 164.0;
        const double t = std::pow(control, params_.highPassFilterCurveExponent);
        base = lawBaseHz * std::pow(params_.highPassFilterTopHz / lawBaseHz, t);
    } else if (!highPass && params_.filterCurveExponent > 0.0 && params_.filterTopHz > lawBaseHz) {
        const double control = std::clamp(rawControl, 0.0, 164.0) / 164.0;
        const double t = std::pow(control, params_.filterCurveExponent);
        base = lawBaseHz * std::pow(params_.filterTopHz / lawBaseHz, t);
    } else if (!highPass && params_.filterHighSemitonesPerRaw > 0.0) {
        const double control = std::clamp(rawControl, 0.0, 164.0);
        const double knee = std::clamp(params_.filterKneeRaw, 0.0, 164.0);
        const double lowPart = std::min(control, knee) * lawSlope;
        const double highPart = std::max(0.0, control - knee) * params_.filterHighSemitonesPerRaw;
        base = lawBaseHz * std::pow(2.0, (lowPart + highPart) / 12.0);
    } else {
        base = lawBaseHz * std::pow(2.0, rawControl * lawSlope / 12.0);
    }
    return base;
}

inline double P6Voice::filterCutoffHz(const VoiceFilterParams& filter, double control, bool highPass,
                               double env, double polySource,
                               double controlOctaves)
{
    const double keyOct = filter.keyTrack * (static_cast<double>(midiNote_) - 60.0) / 12.0;
    const double velScale = filter.velocity ? velocity_ : 1.0;
    const double envOct = env * filter.envAmountOctaves * velScale;
    const double pmOct = polySource * filter.polyModAmountOctaves;
    auto& cache = highPass ? hpCache_ : lpCache_;
    if (!cache.valid || cache.control != control) {
        cache.control = control;
        cache.base = filterBaseHz(cache.control, highPass);
        cache.valid = true;
    }
    const double hz = cache.base * cache.modulation.get(keyOct + envOct + pmOct +
                                                       controlOctaves);
    return std::clamp(hz, 5.0, sampleRate_ * 0.45);
}

double P6Voice::noise()
{
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    const double u = static_cast<double>(rng_) / 4294967295.0;
    return u * 2.0 - 1.0;
}

int P6Voice::sanitizedOversampleFactor(int factor)
{
    return factor == 1 || factor == 2 || factor == 4 || factor == 8 ? factor : 2;
}

void P6Voice::configureDecimator()
{
    if (oversampleFactor_ == 1) {
        decimatorTaps_ = {1.0};
        decimatorHistory_ = {0.0};
        decimatorWrite_ = 0;
        decimatorNonZeroSamples_ = 0;
        return;
    }

    if (oversampleFactor_ == 2) {
        decimatorTaps_ = {
            -0.0045008481327892709, -3.9951677602018973e-06, 0.0070884249415108184,
             2.7819696099880195e-07, -0.012457607023340873, -7.5118250422239079e-06,
             0.020566233912965352, 5.6543610983244625e-06, -0.033089432751335759,
            -1.1055962468726037e-05, 0.054406576637674564, 4.3321895465555246e-06,
            -0.10059227382572718, -9.3020689158754156e-06, 0.31758521603022044,
             0.502030620974806, 0.31758521603022044, -9.3020689158754156e-06,
            -0.10059227382572718, 4.3321895465555246e-06, 0.054406576637674564,
            -1.1055962468726037e-05, -0.033089432751335759, 5.6543610983244625e-06,
             0.020566233912965352, -7.5118250422239079e-06, -0.012457607023340873,
             2.7819696099880195e-07, 0.0070884249415108184, -3.9951677602018973e-06,
            -0.0045008481327892709
        };
    } else {
        const std::size_t taps = static_cast<std::size_t>(oversampleFactor_ * 32 + 1);
        const double fc = 0.45 / static_cast<double>(oversampleFactor_);
        const double pi = 3.14159265358979323846;
        const double mid = static_cast<double>(taps - 1) * 0.5;
        decimatorTaps_.resize(taps);
        double sum = 0.0;
        for (std::size_t n = 0; n < taps; ++n) {
            const double x = static_cast<double>(n) - mid;
            const double sinc = std::abs(x) < 1.0e-12
                ? 2.0 * fc
                : std::sin(2.0 * pi * fc * x) / (pi * x);
            const double phase = 2.0 * pi * static_cast<double>(n) / static_cast<double>(taps - 1);
            const double window = 0.42 - 0.5 * std::cos(phase) + 0.08 * std::cos(2.0 * phase);
            decimatorTaps_[n] = sinc * window;
            sum += decimatorTaps_[n];
        }
        if (std::abs(sum) > 1.0e-12)
            for (auto& c : decimatorTaps_) c /= sum;
    }

    decimatorHistory_.assign(decimatorTaps_.size(), 0.0);
    decimatorWrite_ = 0;
    decimatorNonZeroSamples_ = 0;
}

inline void P6Voice::mixAndFilter(double a, double b, double sub, VoiceSample& out)
{
    const double hpHz = out.highPassCutoffHz;
    const double lpHz = out.lowPassCutoffHz;
    const double noiseSample = noise();
    switch (diagnostics_.mix) {
    case VoiceDiagnosticMix::OscillatorsOnly:
        out.preFilter = a * params_.osc1.level + b * params_.osc2.level * params_.osc2MixerPolarity;
        break;
    case VoiceDiagnosticMix::Osc1Only:
        out.preFilter = a;
        break;
    case VoiceDiagnosticMix::Osc2Only:
        out.preFilter = b;
        break;
    case VoiceDiagnosticMix::Full:
    default:
        out.preFilter = a * params_.osc1.level +
                        b * params_.osc2.level * params_.osc2MixerPolarity +
                        sub * params_.subLevel + noiseSample * params_.noiseLevel;
        break;
    }

    if (diagnostics_.bypassFilters) {
        out.highPass = out.preFilter;
        out.lowPass = out.preFilter;
    } else {
        // Asymmetric soft knee at the internal rate, before HPF to reject DC.
        // Trim the small-signal lift against the loss around nominal peaks.
        double input = out.preFilter;
        if (analog_.warmth > 0.) {
            const double x = input;
            const double square = x*x;
            const double shaped = (1.12*x + .095*square + .08*x*square)/(1.+.48*square);
            input += analog_.warmth*(shaped-x);
        }
        if (mixerBlend_ > 0.)
            input += .5 * mixerBlend_ * (sonicMixer(input) - input);
        out.highPass = highPass_.process(input, hpHz, params_.highPass.resonance);
        out.lowPass = lowPass_.process(out.highPass, lpHz, params_.lowPass.resonance, params_.filterDrive * analog_.drive);
    }
}

inline bool P6Voice::canReuseIdleControls() const noexcept
{
    return retriggerPhase_ >= 1.0 && decimatorNonZeroSamples_ == 0 &&
           ampEnv_.isIdle() && filterEnv_.isIdle() && glideNote_ == targetNote_ &&
           params_.slopDepthCents == 0.0 && params_.polyMod.osc2Amount == 0.0;
}

VoiceSample P6Voice::processIdle(double lfoSignal, double pressure, double hpOct, double lpOct)
{
    VoiceSample last{};
    // A silent VCA alone is insufficient: drain the restart bridge and FIR,
    // and require constant controls across this host sample. The first step
    // still picks up automation, pressure, LFO and analog offsets each time.
    processInternal(lfoSignal, pressure, hpOct, lpOct, last);
    for (int os = 1; os < oversampleFactor_; ++os) {
        // Preserve free-running state, including slop for later edits.
        slop1_.process();
        slop2_.process();
        const auto syncAt = (params_.sync || diagnostics_.forceSync)
            ? osc2_.nextPhaseCrossingFraction(params_.syncTriggerPhase) : std::nullopt;
        last.osc2 = osc2_.process();
        last.polyModSource = last.filterEnvelope * params_.polyMod.filterEnvAmount +
                             last.osc2 * params_.polyMod.osc2Amount;
        const double a = osc1_.process(syncAt);
        mixAndFilter(a, last.osc2, sub_.process(), last);
    }
    // Advancing over an all-zero FIR leaves its contents unchanged.
    decimatorWrite_ += oversampleFactor_;
    if (decimatorWrite_ >= decimatorHistory_.size())
        decimatorWrite_ -= decimatorHistory_.size();
    return last;
}

VoiceSample P6Voice::process(double lfoSignal, double pressure01)
{
    // LFO, pressure and shared supply are sampled at the host rate.
    // Envelope, Poly Mod and cutoff smoothing still run at the internal rate.
    const double pressure = std::clamp(pressure01, 0.0, 1.0) * params_.aftertouch.amount;
    const double lfo = lfoSignal * params_.lfo.filterRangeSemitones;
    const double at = pressure * params_.aftertouch.filterRangeSemitones;
    const double hpOct = ((params_.lfo.highPass ? lfo : 0.) +
                          (params_.aftertouch.highPass ? at : 0.)) / 12.;
    const double lpOct = ((params_.lfo.lowPass ? lfo : 0.) + analog_.cutoffSemitones +
                          (params_.aftertouch.lowPass ? at : 0.)) / 12.;
    // Only the final sub-sample's diagnostics leave the voice. Reuse
    // the output slot while advancing both filters at the full rate.
    VoiceSample last{};
    if (oversampleFactor_ == 1) {
        processInternal(lfoSignal, pressure, hpOct, lpOct, last);
        return last;
    }

    if (!active_ && canReuseIdleControls())
        return processIdle(lfoSignal, pressure, hpOct, lpOct);

    for (int os = 0; os < oversampleFactor_; ++os) {
        processInternal(lfoSignal, pressure, hpOct, lpOct, last);

        const double outgoing = decimatorHistory_[decimatorWrite_];
        if (outgoing != 0.0)
            --decimatorNonZeroSamples_;

        decimatorHistory_[decimatorWrite_] = last.dry;
        if (last.dry != 0.0)
            ++decimatorNonZeroSamples_;

        if (++decimatorWrite_ == decimatorHistory_.size())
            decimatorWrite_ = 0;
    }

    // This is an exact shortcut: convolution of an all-zero FIR history is
    // exactly zero. The full oversampled voice path above still runs, so VCO,
    // slop, sync and filter history remain free-running exactly as before.
    if (decimatorNonZeroSamples_ == 0) {
        last.dry = 0.0;
        return last;
    }

    // Traverse the ring in two contiguous runs. Keep the original tap order
    // and accumulator so rounding is unchanged, without division per tap.
    double y = 0.0;
    std::size_t k = 0;
    for (std::size_t i = decimatorWrite_; i > 0; --i)
        y += decimatorTaps_[k++] * decimatorHistory_[i - 1];
    for (std::size_t i = decimatorHistory_.size(); i > decimatorWrite_; --i)
        y += decimatorTaps_[k++] * decimatorHistory_[i - 1];
    last.dry = y;
    return last;
}

void P6Voice::processInternal(double lfoSignal, double pressure, double hpOct, double lpOct, VoiceSample& out)
{
    out.filterEnvelope = filterEnv_.process();
    out.ampEnvelope = ampEnv_.process();

    if (params_.glideOn && pitched_) {
        const double remaining = targetNote_ - glideNote_;
        if (std::abs(remaining) <= glideStep_ || glideStep_ <= 0.0)
            glideNote_ = targetNote_;
        else
            glideNote_ += std::copysign(glideStep_, remaining);
    } else if (pitched_) {
        glideNote_ = targetNote_;
    }

    const double effectiveBasePitch = glideNote_ + pitchBendSemitones_;
    if (!basePitchCacheValid_ || effectiveBasePitch != cachedBasePitchNote_) {
        cachedBasePitchNote_ = effectiveBasePitch;
        baseHz_ = midiToHz(effectiveBasePitch);
        basePitchCacheValid_ = true;
    }

    out.slop1Cents = slop1_.process() * params_.slopDepthCents;
    out.slop2Cents = slop2_.process() * params_.slopDepthCents;
    out.slop1Cents += analog_.centsA;
    out.slop2Cents += analog_.centsB;

    const double osc2Reference = params_.osc2KeyTrack ? baseHz_ : fixedOsc2ReferenceHz_;
    const double at2Semi = params_.aftertouch.osc2Freq ? pressure * params_.aftertouch.pitchRangeSemitones : 0.0;
    const double lfo2Semi = params_.lfo.osc2Freq ? lfoSignal * params_.lfo.pitchRangeSemitones : 0.0;
    double f2 = osc2Reference * osc2Ratio_.get(
        (params_.osc2.semitones + lfo2Semi + at2Semi) / 12.0 +
        (params_.osc2.fineCents + out.slop2Cents) / 1200.0);
    if (params_.osc2LowFrequency)
        f2 /= 64.0;
    f2 = std::max(0.01, f2);

    const auto smooth = [this](double current, double target) {
        return !active_ || std::abs(current - target) < 1.e-8
            ? target : current + controlAlpha_ * (target - current);
    };
    mixerBlend_ = smooth(mixerBlend_, params_.sonicMixer02 ? 1. : 0.);
    osc1Shape_ = smooth(osc1Shape_, params_.osc1.shape);
    osc2Shape_ = smooth(osc2Shape_, params_.osc2.shape);
    lowPassControl_ = smooth(lowPassControl_, params_.lowPass.cutoffControl);
    highPassControl_ = smooth(highPassControl_, params_.highPass.cutoffControl);
    osc2_.setFrequency(f2);
    osc2_.setShape(osc2Shape_);
    const double lfoPw = params_.lfo.pulseWidth ? lfoSignal * params_.lfo.pulseWidthRange : 0.0;
    osc2_.setPulseWidth(std::clamp(params_.osc2.pulseWidth + lfoPw, 0.04, 0.96));
    const bool syncEnabled = params_.sync || diagnostics_.forceSync;
    const auto syncAt = syncEnabled ? osc2_.nextPhaseCrossingFraction(params_.syncTriggerPhase) : std::nullopt;
    const double b = osc2_.process();
    out.osc2 = b;

    const double rawPolySource = out.filterEnvelope * params_.polyMod.filterEnvAmount +
                                 b * params_.polyMod.osc2Amount;
    out.polyModSource = rawPolySource;
    const double polySource = diagnostics_.bypassPolyMod ? 0.0 : rawPolySource;

    const double at1Semi = params_.aftertouch.osc1Freq ? pressure * params_.aftertouch.pitchRangeSemitones : 0.0;
    const double lfo1Semi = params_.lfo.osc1Freq ? lfoSignal * params_.lfo.pitchRangeSemitones : 0.0;
    const double f1Base = baseHz_ * osc1Ratio_.get(
        (params_.osc1.semitones + lfo1Semi + at1Semi) / 12.0 +
        (params_.osc1.fineCents + out.slop1Cents) / 1200.0);
    const double f1 = std::max(0.01,
        f1Base * polyRatio_.get(polySource * params_.polyMod.osc1FreqAmount));

    osc1_.setFrequency(f1);
    out.osc1Shape = std::clamp(osc1Shape_ + polySource * params_.polyMod.osc1ShapeAmount, 0.0, 1.0);
    osc1_.setShape(out.osc1Shape);
    out.osc1PulseWidth = std::clamp(params_.osc1.pulseWidth + lfoPw +
                                   polySource * params_.polyMod.osc1PulseWidthAmount, 0.04, 0.96);
    osc1_.setPulseWidth(out.osc1PulseWidth);
    const double a = osc1_.process(syncAt);

    sub_.setFrequency(std::max(0.01, f1 * 0.5));
    const double sub = sub_.process();

    const double hpHz = filterCutoffHz(params_.highPass, highPassControl_, true,
                                       out.filterEnvelope, polySource, hpOct);
    const double lpHz = filterCutoffHz(params_.lowPass, lowPassControl_, false,
                                       out.filterEnvelope, polySource, lpOct);
    out.highPassCutoffHz = hpHz;
    out.lowPassCutoffHz = lpHz;

    mixAndFilter(a, b, sub, out);

    // Use the existing 3 ms time constant at the internal sample rate.
    // Filter velocity still follows the incoming note directly.
    if (ampVelocityCurrent_ != velocity_)
        ampVelocityCurrent_ = smooth(ampVelocityCurrent_, velocity_);
    const double velocityGain = params_.ampVelocity ? ampVelocityCurrent_ : 1.0;
    double vca = out.ampEnvelope * params_.ampEnvAmount * velocityGain;
    const double envelopeGain = vca;
    if (params_.lfo.amp)
        vca += lfoSignal;
    if (params_.aftertouch.amp)
        vca += pressure;
    vca = std::clamp(vca, 0.0, 1.0);
    // The free-running filter may be far from zero on a fresh gate.
    // Ease only gain added above the envelope, preserving its attack and
    // negative modulation. A ringing voice already has a continuous VCA.
    if (openingPhase_ < 1.0) {
        const double t = openingPhase_;
        if (vca > envelopeGain)
            vca = std::lerp(envelopeGain, vca, t*t*(3.0 - 2.0*t));
        openingPhase_ += retriggerStep_;
    }
    out.dry = active_ ? out.lowPass * vca * params_.voiceGain : 0.0;

    // Bridge hard restarts and nonzero modulation tails before decimation. Keep both
    // envelopes and the filter running on their original timeline.
    if (retriggerPhase_ < 1.0) {
        const double t = retriggerPhase_;
        out.dry = std::lerp(retriggerOrigin_, out.dry, t*t*(3.0 - 2.0*t));
        retriggerPhase_ += retriggerStep_;
    }
    previousDry_ = out.dry;
    if (active_ && ampEnv_.isIdle()) {
        // An additive VCA destination can still be open at envelope end.
        // Reuse the 0.4 ms bridge without delaying voice allocation or
        // advancing the oscillator/filter a second time.
        if (vca > 0.0 && previousDry_ != 0.0 && retriggerPhase_ >= 1.0) {
            retriggerOrigin_ = previousDry_;
            retriggerPhase_ = 0.0;
        }
        active_ = false;
    }
}

} // namespace p6
