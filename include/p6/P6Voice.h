#pragma once
#include "p6/AnalogBehavior.h"

#include "p6/ADSREnvelope.h"
#include "p6/AnalogSlop.h"
#include "p6/CandidateFilters.h"
#include "p6/PolyBLEPOscillator.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>
#include <optional>

namespace p6 {

struct VoiceOscillatorParams {
    double semitones{};
    double fineCents{};
    double shape{0.5};
    double pulseWidth{0.5};
    double level{0.5};
    double meanNormalizationAmount{1.0};
};

struct VoicePolyModParams {
    double filterEnvAmount{}; // bipolar source gain
    double osc2Amount{};      // bipolar source gain
    double osc1FreqAmount{};  // octaves at full source
    double osc1ShapeAmount{};
    double osc1PulseWidthAmount{};
};

struct VoiceLfoRouting {
    bool osc1Freq{};
    bool osc2Freq{};
    bool pulseWidth{}; // both oscillators on the hardware
    bool amp{};
    bool lowPass{};
    bool highPass{};
    double pitchRangeSemitones{12.0};
    double filterRangeSemitones{60.0};
    double pulseWidthRange{0.5};
};

struct VoiceAftertouchRouting {
    double amount{}; // bipolar -1..+1
    bool osc1Freq{};
    bool osc2Freq{};
    bool lowPass{};
    bool highPass{};
    bool amp{};
    bool lfoAmount{}; // consumed by P6Engine because the LFO is global
    double pitchRangeSemitones{12.0};
    double filterRangeSemitones{48.0};
};

struct VoiceFilterParams {
    // Raw P6 cutoff domain (0..164) is kept until the final per-note mapping so
    // keyboard tracking and modulation can operate in pitch/octave space.
    double cutoffControl{};
    double resonance{};
    double keyTrack{};              // 0, 0.5, 1.0
    bool velocity{};
    double envAmountOctaves{};
    double polyModAmountOctaves{};
};

struct VoiceParams {
    VoiceOscillatorParams osc1{};
    VoiceOscillatorParams osc2{};
    VoicePolyModParams polyMod{};
    VoiceLfoRouting lfo{};
    VoiceAftertouchRouting aftertouch{};
    VoiceFilterParams lowPass{164.0, 0.0, 0.0, false, 0.0, 0.0};
    VoiceFilterParams highPass{0.0, 0.0, 0.0, false, 0.0, 0.0};
    double filterBaseHz{8.1757989156};
    double filterSemitonesPerRaw{1.0};
    // HPF control law can be calibrated independently. Negative values mean
    // "inherit the shared/legacy law" so existing defaults remain identical.
    double highPassFilterBaseHz{-1.0};
    double highPassFilterSemitonesPerRaw{-1.0};
    double highPassFilterCurveExponent{0.0};
    double highPassFilterTopHz{20000.0};
    double filterCurveExponent{0.0};
    double filterTopHz{20000.0};
    double filterKneeRaw{100.0};
    double filterHighSemitonesPerRaw{0.0};
    double filterDrive{1.0};
    double subLevel{};
    double noiseLevel{};
    bool sync{};
    double syncResetPhase{0.0};
    double syncTriggerPhase{0.0};
    HardSyncCorrectionMode syncCorrectionMode{HardSyncCorrectionMode::LegacyStepOnly};
    double osc2MixerPolarity{1.0};
    bool osc2LowFrequency{};
    bool osc2KeyTrack{true};
    bool glideOn{};
    std::uint8_t glideMode{}; // 0 FR, 1 FR-A, 2 FT, 3 FT-A
    double glideSeconds{0.001};
    double slopDepthCents{}; // slow per-oscillator random walk, not note-on offset
    double voiceGain{1.0};   // persistent per-voice tolerance hook for Vintage mode
    double ampEnvAmount{1.0};
    bool ampVelocity{};
    double ampAttack{0.01};
    double ampDecay{0.2};
    double ampSustain{0.8};
    double ampRelease{0.4};
    double filterAttack{0.01};
    double filterDecay{0.2};
    double filterSustain{0.0};
    double filterRelease{0.4};
    bool sonicAlpha01{false};
    bool sonicMixer02{false};
};

enum class VoiceDiagnosticMix : std::uint8_t {
    Full,
    OscillatorsOnly,
    Osc1Only,
    Osc2Only
};

struct VoiceDiagnostics {
    VoiceDiagnosticMix mix{VoiceDiagnosticMix::Full};
    bool bypassFilters{};
    bool bypassPolyMod{};
    bool forceSync{};
};

struct VoiceSample {
    double dry{};
    double preFilter{};
    double highPass{};
    double lowPass{};
    double filterEnvelope{};
    double ampEnvelope{};
    double osc2{};
    double polyModSource{};
    double slop1Cents{};
    double slop2Cents{};
    // Control diagnostics at the final internal oversample, before audio
    // decimation. These are applied DSP controls, not measured audio features.
    double lowPassCutoffHz{};
    double highPassCutoffHz{};
    double osc1Shape{};
    double osc1PulseWidth{};
};

// Per-voice analog path: Osc2 (sync master) -> audio-rate Poly Mod -> Osc1
// (sync slave) -> triangle sub/noise mixer -> resonant HPF -> resonant 4-pole
// LPF -> VCA. Oscillators continue to free-run when the VCA is silent.
class P6Voice {
public:
    void prepare(double sampleRate, std::uint32_t seed = 1, int oversampleFactor = 2);
    void setParams(const VoiceParams& params);
    void setDiagnostics(const VoiceDiagnostics& diagnostics) { diagnostics_ = diagnostics; }
    void setPitchBendSemitones(double semitones);
    void noteOn(int midiNote, double velocity01 = 1.0,
                bool retriggerEnvelope = true, bool resetEnvelopeFromZero = false,
                std::optional<bool> keysOverlap = std::nullopt);
    void noteOff();
    // MIDI All Sound Off closes the envelopes immediately but deliberately
    // leaves oscillator/slop/filter phase history running. reset() is a much
    // stronger lifecycle operation and must not be used as a channel panic.
    void silence();
    void reset();
    double analogLoad() const noexcept {
        return active_ ? ampEnv_.value()*params_.ampEnvAmount*(params_.ampVelocity ? ampVelocityCurrent_ : 1.) : 0.;
    }
    void setAnalogOffsets(AnalogOffsets value) noexcept { analog_ = value; }
    VoiceSample process(double lfoSignal = 0.0, double pressure01 = 0.0);

    bool hasOutputTail() const noexcept {
        return retriggerPhase_ < 1.0 || decimatorNonZeroSamples_ != 0;
    }
    bool active() const noexcept { return active_; }
    // Diagnostic/calibration accessor: current per-voice pitch after glide,
    // before oscillator coarse/fine/slop/modulation.
    double currentPitchNote() const noexcept { return glideNote_; }
    double effectiveBasePitchNote() const noexcept { return glideNote_ + pitchBendSemitones_; }

private:
    AnalogOffsets analog_{};
    bool canReuseIdleControls() const noexcept;
    VoiceSample processIdle(double lfoSignal, double pressure, double hpOct, double lpOct);
    void mixAndFilter(double a, double b, double sub, VoiceSample& out);
    void processInternal(double lfoSignal, double pressure, double hpOct, double lpOct, VoiceSample& out);
    static double midiToHz(double note);
    static double phaseFromSeed(std::uint32_t seed);
    double filterCutoffHz(const VoiceFilterParams& filter, double control, bool highPass,
                          double env, double polySource,
                          double controlOctaves);
    double filterBaseHz(double control, bool highPass) const;

    // Exact last-value reuse. A changed exponent always runs the original law.
    struct PitchRatio {
        double exponent{}, ratio{1.0};
        double get(double octaves);
    };
    struct CutoffCache {
        double control{}, base{};
        bool valid{};
        PitchRatio modulation;
    };
    CutoffCache hpCache_, lpCache_;
    PitchRatio osc1Ratio_, osc2Ratio_, polyRatio_;
    double noise();
    void configureDecimator();
    static int sanitizedOversampleFactor(int factor);

    double hostSampleRate_{48000.0};
    double sampleRate_{96000.0};
    VoiceParams params_{};
    double controlAlpha_{};
    double mixerBlend_{};
    double osc1Shape_{.5}, osc2Shape_{.5};
    double lowPassControl_{164.}, highPassControl_{};
    VoiceDiagnostics diagnostics_{};
    int oversampleFactor_{2};
    PolyBLEPOscillator osc1_{};
    PolyBLEPOscillator osc2_{};
    PolyBLEPOscillator sub_{};
    AnalogSlop slop1_{};
    AnalogSlop slop2_{};
    ADSREnvelope ampEnv_{};
    ADSREnvelope filterEnv_{};
    CandidateLowPass4Pole lowPass_{};
    CandidateHighPass2Pole highPass_{};
    double baseHz_{440.0};
    double cachedBasePitchNote_{69.0};
    bool basePitchCacheValid_{};
    double fixedOsc2ReferenceHz_{261.6255653005986};
    double glideNote_{69.0};
    double targetNote_{69.0};
    double glideStep_{0.0};
    double pitchBendSemitones_{};
    bool pitched_{};
    double velocity_{1.0};
    double ampVelocityCurrent_{1.0};
    int midiNote_{69};
    bool active_{};
    double openingPhase_{1.0};
    double previousDry_{};
    double retriggerOrigin_{};
    double retriggerPhase_{1.0};
    double retriggerStep_{};
    std::uint32_t rng_{1};
    double initialPhase1_{};
    double initialPhase2_{};
    double initialSubPhase_{};
    std::vector<double> decimatorTaps_{};
    std::vector<double> decimatorHistory_{};
    std::size_t decimatorWrite_{};
    std::size_t decimatorNonZeroSamples_{};
};

} // namespace p6
