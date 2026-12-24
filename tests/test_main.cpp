#include "p6/ADSREnvelope.h"
#include "p6/SonicMixer.h"
#include "p6/AnalogSlop.h"
#include "p6/CandidateFilters.h"
#include "p6/P6Voice.h"
#include "p6/P6LFO.h"
#include "p6/P6Engine.h"
#include "p6/P6Sequence.h"
#include "p6/P6Clock.h"
#include "p6/P6Arpeggiator.h"
#include "p6/P6SequencerPlayer.h"
#include "p6/P6PerformanceScheduler.h"
#include "p6/P6MidiRouter.h"
#include "p6/NrpnCodec.h"
#include "p6/ParameterRegistry.h"
#include "p6/ParameterMapper.h"
#include "p6/ProgramLayout.h"
#include "p6/PolyBLEPOscillator.h"
#include "p6/SysexCodec.h"
#include "p6/SysexStream.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

#ifdef NDEBUG
#error "p6core_tests requires assertions to be enabled"
#endif

using namespace p6;

static P6PatchState makePatch(const std::string& name)
{
    P6PatchState patch;
    patch.name = name;
    for (std::size_t i = 0; i < patch.rawPayload.size(); ++i)
        patch.rawPayload[i] = static_cast<std::uint8_t>((i * 37u + 11u) & 0xFFu);
    std::fill(patch.rawPayload.begin() + SysexCodec::kPatchNameOffset,
              patch.rawPayload.begin() + SysexCodec::kPatchNameOffset + SysexCodec::kPatchNameLength,
              static_cast<std::uint8_t>(' '));
    std::copy_n(name.begin(), std::min(name.size(), SysexCodec::kPatchNameLength),
                patch.rawPayload.begin() + SysexCodec::kPatchNameOffset);
    return patch;
}

static void testPackingRoundTrip()
{
    std::vector<std::uint8_t> input(1024);
    for (std::size_t i = 0; i < input.size(); ++i)
        input[i] = static_cast<std::uint8_t>((i * 73u + 19u) & 0xFFu);

    const auto packed = SysexCodec::pack7Bit(input);
    assert(packed.size() == SysexCodec::kPackedPayloadSize);
    const auto output = SysexCodec::unpack7Bit(packed);
    assert(output == input);
}

static void testProgramAndEditBufferAreDistinct()
{
    const auto patch = makePatch("P6 CODEC TEST");

    const auto program = SysexCodec::encodeProgramDump(patch, 3, 42);
    assert(program.size() == SysexCodec::kProgramDumpSize);
    assert(program[3] == SysexCodec::kProgramDataCommand);
    auto decoded = SysexCodec::decode(program);
    assert(decoded.ok);
    assert(decoded.kind == SysexKind::ProgramDump);
    assert(decoded.patch.bank == 3);
    assert(decoded.patch.program == 42);
    assert(decoded.patch.name == "P6 CODEC TEST");
    assert(decoded.patch.rawPayload == patch.rawPayload);

    const auto edit = SysexCodec::encodeEditBuffer(patch);
    assert(edit.size() == SysexCodec::kEditBufferSize);
    assert(edit[3] == SysexCodec::kEditBufferDataCommand);
    decoded = SysexCodec::decode(edit);
    assert(decoded.ok);
    assert(decoded.kind == SysexKind::EditBuffer);
    assert(decoded.patch.bank == -1);
    assert(decoded.patch.program == -1);
    assert(decoded.patch.rawPayload == patch.rawPayload);

    // Regression test for the earlier bug: command and length cannot be mixed.
    auto badProgramAsEdit = program;
    badProgramAsEdit[3] = SysexCodec::kEditBufferDataCommand;
    assert(!SysexCodec::decode(badProgramAsEdit).ok);

    auto badEditAsProgram = edit;
    badEditAsProgram[3] = SysexCodec::kProgramDataCommand;
    assert(!SysexCodec::decode(badEditAsProgram).ok);
}

static void testOscillatorFinite()
{
    PolyBLEPOscillator osc;
    osc.prepare(48000.0);
    osc.setFrequency(440.0);
    osc.setPulseWidth(0.37);

    for (double shape : {0.0, 0.25, 0.5, 0.75, 1.0}) {
        osc.setShape(shape);
        for (int i = 0; i < 5000; ++i) {
            const auto y = osc.process();
            assert(std::isfinite(y));
            assert(std::abs(y) < 2.5);
        }
    }
}

static void testPulseMeanNormalizationCalibration()
{
    // The calibration hook must leave a centered square unchanged because its
    // DC mean is zero, while relaxing the legacy normalization must increase
    // the AC level of a narrow pulse.
    PolyBLEPOscillator squareA, squareB;
    for (auto* o : {&squareA, &squareB}) {
        o->prepare(48000.0);
        o->reset(0.173);
        o->setFrequency(440.0);
        o->setShape(1.0);
        o->setPulseWidth(0.5);
    }
    squareA.setMeanNormalizationAmount(1.0);
    squareB.setMeanNormalizationAmount(0.0);
    double squareDiff = 0.0;
    for (int i = 0; i < 4096; ++i)
        squareDiff += std::abs(squareA.process() - squareB.process());
    assert(squareDiff < 1.0e-9);

    PolyBLEPOscillator narrowLegacy, narrowRelaxed;
    for (auto* o : {&narrowLegacy, &narrowRelaxed}) {
        o->prepare(48000.0);
        o->reset(0.173);
        o->setFrequency(440.0);
        o->setShape(1.0);
        o->setPulseWidth(0.04);
    }
    narrowLegacy.setMeanNormalizationAmount(1.0);
    narrowRelaxed.setMeanNormalizationAmount(0.0);
    double legacyEnergy = 0.0, relaxedEnergy = 0.0;
    for (int i = 0; i < 8192; ++i) {
        const double a = narrowLegacy.process();
        const double b = narrowRelaxed.process();
        legacyEnergy += a * a;
        relaxedEnergy += b * b;
    }
    assert(relaxedEnergy > legacyEnergy * 2.5);
}

static void testMorphAndSubSampleSync()
{
    PolyBLEPOscillator master;
    PolyBLEPOscillator slave;
    master.prepare(48000.0);
    slave.prepare(48000.0);
    master.reset(0.93);
    slave.reset(0.31);
    master.setFrequency(6000.0);
    slave.setFrequency(9500.0);
    master.setShape(0.5);
    slave.setShape(0.83);
    slave.setPulseWidth(0.33);

    bool sawSyncEvent = false;
    double energy = 0.0;
    for (int i = 0; i < 4000; ++i) {
        const auto syncAt = master.nextWrapFraction();
        const auto m = master.process();
        const auto y = slave.process(syncAt);
        (void)m;
        if (syncAt)
            sawSyncEvent = true;
        assert(std::isfinite(y));
        assert(std::abs(y) < 3.0);
        energy += y * y;
    }
    assert(sawSyncEvent);
    assert(energy > 100.0);

    // The continuous morph should not collapse in level between labelled
    // shapes, which was a weakness of a straight waveform crossfade.
    for (double shape : {0.0, 0.25, 0.5, 0.75, 1.0}) {
        PolyBLEPOscillator o;
        o.prepare(48000.0);
        o.setFrequency(440.0);
        o.setShape(shape);
        o.setPulseWidth(0.5);
        double e = 0.0;
        for (int i = 0; i < 4800; ++i) {
            const double y = o.process();
            e += y * y;
        }
        const double rms = std::sqrt(e / 4800.0);
        assert(rms > 0.20);
        assert(rms < 1.20);
    }
}

static void testSyncCalibrationHooks()
{
    PolyBLEPOscillator masterA, masterB, slaveLegacy, slaveExplicit, slaveShifted;
    for (auto* o : {&masterA, &masterB, &slaveLegacy, &slaveExplicit, &slaveShifted}) {
        o->prepare(48000.0);
        o->setFrequency(o == &masterA || o == &masterB ? 1800.0 : 7300.0);
        o->setShape(0.61);
        o->setPulseWidth(0.37);
    }
    masterA.reset(0.173);
    masterB.reset(0.173);
    slaveLegacy.reset(0.411);
    slaveExplicit.reset(0.411);
    slaveShifted.reset(0.411);
    slaveExplicit.setSyncResetPhase(0.0);
    slaveShifted.setSyncResetPhase(0.31);

    bool sawWrap = false;
    bool sawQuarterCrossing = false;
    double shiftedDifference = 0.0;
    for (int i = 0; i < 12000; ++i) {
        const auto wrapA = masterA.nextWrapFraction();
        const auto wrapB = masterB.nextPhaseCrossingFraction(0.0);
        assert(bool(wrapA) == bool(wrapB));
        if (wrapA && wrapB) {
            sawWrap = true;
            assert(std::abs(*wrapA - *wrapB) < 1.0e-12);
        }
        if (masterA.nextPhaseCrossingFraction(0.25))
            sawQuarterCrossing = true;

        const double yLegacy = slaveLegacy.process(wrapA);
        const double yExplicit = slaveExplicit.process(wrapB);
        const double yShifted = slaveShifted.process(wrapA);
        assert(std::isfinite(yLegacy));
        assert(std::isfinite(yExplicit));
        assert(std::isfinite(yShifted));
        assert(std::abs(yLegacy - yExplicit) < 1.0e-12);
        shiftedDifference += std::abs(yLegacy - yShifted);
        (void)masterA.process();
        (void)masterB.process();
    }
    assert(sawWrap);
    assert(sawQuarterCrossing);
    assert(shiftedDifference > 1.0);
}

static void testHardSyncTraceAndSlopeCandidate()
{
    PolyBLEPOscillator master, legacy, candidate;
    for (auto* o : {&master, &legacy, &candidate}) {
        o->prepare(96000.0);
        o->setShape(0.0); // triangle: reset can flip first derivative
        o->setPulseWidth(0.5);
    }
    master.setFrequency(1800.0);
    legacy.setFrequency(7310.0);
    candidate.setFrequency(7310.0);
    master.reset(0.173);
    legacy.reset(0.411);
    candidate.reset(0.411);
    legacy.setSyncResetPhase(0.0);
    candidate.setSyncResetPhase(0.0);
    candidate.setHardSyncCorrectionMode(HardSyncCorrectionMode::StepAndSlope);

    bool sawTrace = false;
    bool sawSlopeCorrection = false;
    double difference = 0.0;
    for (int i = 0; i < 20000; ++i) {
        const auto syncAt = master.nextWrapFraction();
        (void)master.process();
        const double a = legacy.process(syncAt);
        const double b = candidate.process(syncAt);
        difference += std::abs(a - b);
        if (syncAt) {
            const auto& la = legacy.lastHardSyncTrace();
            const auto& cb = candidate.lastHardSyncTrace();
            assert(la.occurred && cb.occurred);
            assert(std::abs(la.valueJump - cb.valueJump) < 1.0e-12);
            assert(std::abs(la.slopeJumpPerSample - cb.slopeJumpPerSample) < 1.0e-12);
            assert(std::abs(la.slopeCorrectionBefore) < 1.0e-15);
            assert(std::abs(la.slopeCorrectionAfter) < 1.0e-15);
            if (std::abs(cb.slopeCorrectionBefore) + std::abs(cb.slopeCorrectionAfter) > 1.0e-12)
                sawSlopeCorrection = true;
            sawTrace = true;
            assert(!candidate.wrappedLastSample() && candidate.lastWrapOvershoot() == 0.);
        } else {
            const auto& trace = candidate.lastHardSyncTrace();
            assert(!trace.occurred && trace.valueJump == 0. && trace.endPhase == 0.);
            assert(trace.totalCorrectionBefore == 0. && trace.totalCorrectionAfter == 0.);
            assert(candidate.lastWrapOvershoot() == (candidate.wrappedLastSample() ? candidate.phase() : 0.));
        }
        assert(std::isfinite(a) && std::isfinite(b));
    }
    assert(sawTrace);
    assert(sawSlopeCorrection);
    assert(difference > 1.0e-4);
}

static void testHardSyncUnresolvedEdgeRemainsBounded()
{
    // A reset at the pulse edge must not inject the infinite geometric
    // derivative of an edge narrower than the sample interval into BLAMP.
    for (const auto frequency : {110.0, 440.0, 1373.0, 5000.0, 12000.0}) {
        PolyBLEPOscillator master, slave;
        master.prepare(96000.0); slave.prepare(96000.0);
        master.setFrequency(997.3); master.reset(0.314);
        slave.setFrequency(frequency); slave.setShape(1.0);
        slave.setPulseWidth(0.43); slave.reset(0.123);
        slave.setHardSyncCorrectionMode(HardSyncCorrectionMode::StepAndSlope);
        for (int i = 0; i < 50000; ++i) {
            const auto sync = master.nextWrapFraction();
            (void)master.process();
            const double sample = slave.process(sync);
            assert(std::isfinite(sample));
            assert(std::abs(sample) < 3.0);
        }
    }
}

static void testGlideModes()
{
    auto params = [] {
        VoiceParams p;
        p.osc1.level = 1.0;
        p.osc2.level = 0.0;
        p.subLevel = 0.0;
        p.noiseLevel = 0.0;
        p.lowPass.cutoffControl = 164.0;
        p.highPass.cutoffControl = 0.0;
        p.ampAttack = 0.0;
        p.ampDecay = 0.001;
        p.ampSustain = 1.0;
        p.ampRelease = 0.001;
        p.glideOn = true;
        p.glideSeconds = 0.1;
        return p;
    };

    // Fixed-rate: one octave per glideSeconds, so a two-octave jump takes
    // twice as long. Fixed-time: the whole interval takes glideSeconds.
    P6Voice fixedRate, fixedTime;
    fixedRate.prepare(48000.0, 0x1111u);
    fixedTime.prepare(48000.0, 0x2222u);
    auto fr = params(); fr.glideMode = 0;
    auto ft = params(); ft.glideMode = 2;
    fixedRate.setParams(fr);
    fixedTime.setParams(ft);
    fixedRate.noteOn(48, 1.0);
    fixedTime.noteOn(48, 1.0);
    fixedRate.noteOn(72, 1.0);
    fixedTime.noteOn(72, 1.0);
    assert(std::abs(fixedRate.currentPitchNote() - 48.0) < 1.0e-12);
    assert(std::abs(fixedTime.currentPitchNote() - 48.0) < 1.0e-12);
    for (int i = 0; i < 2400; ++i) { // 50 ms at host rate
        fixedRate.process();
        fixedTime.process();
    }
    assert(fixedRate.currentPitchNote() > 53.8 && fixedRate.currentPitchNote() < 54.2);
    assert(fixedTime.currentPitchNote() > 59.8 && fixedTime.currentPitchNote() < 60.2);
    for (int i = 0; i < 2400; ++i)
        fixedTime.process();
    assert(std::abs(fixedTime.currentPitchNote() - 72.0) < 0.02);
    assert(fixedRate.currentPitchNote() < 61.0);

    // A release tail is not legato. In continuous modes glide keeps its origin.
    for (int mode=0;mode<4;++mode) {
        P6Voice tail;
        tail.prepare(48000, 123);
        auto p=params();
        p.glideMode=mode;
        p.ampRelease=1.;
        tail.setParams(p);
        tail.noteOn(48);
        for(int i=0;i<4800;++i) tail.process();
        tail.noteOff();
        for(int i=0;i<2400;++i) tail.process();
        assert(tail.active());
        tail.noteOn(72);
        assert(tail.currentPitchNote()==((mode&1)?72.:48.));
    }
    // A pedal can keep a voice gated after the last physical key is up.
    auto renderTransition = [&](int mode, bool enabled, bool overlap, bool pedal) {
        P6Engine engine;
        engine.prepare(48000, 2);
        auto p = params();
        p.ampRelease = 1.0;
        p.glideOn = enabled;
        p.glideMode = mode;
        engine.setVoiceParams(p);
        engine.setUnison(true, 0, 1);
        engine.setKeyMode(2);
        engine.setSustainPedal(pedal);
        engine.noteOn(48, 1.0);
        for (int i = 0; i < 4800; ++i) engine.process();
        if (!overlap) engine.noteOff(48);
        for (int i = 0; i < 2400; ++i) engine.process();
        engine.noteOn(72, 1.0);
        std::array<double, 1024> samples{};
        for (auto& sample : samples) sample = engine.process().left;
        return samples;
    };
    for (int mode : {1, 3}) {
        for (bool pedal : {false, true}) {
            assert(renderTransition(mode, true, false, pedal) ==
                   renderTransition(mode, false, false, pedal));
            const auto connected = renderTransition(mode, true, true, pedal);
            assert(connected == renderTransition(mode - 1, true, true, pedal));
            assert(connected != renderTransition(mode, false, true, pedal));
        }
    }
    P6Voice alwaysGlide, legatoOnly;
    alwaysGlide.prepare(48000.0, 0x3333u);
    legatoOnly.prepare(48000.0, 0x4444u);
    auto a0 = params(); a0.glideMode = 0; a0.ampRelease = 0.0005;
    auto a1 = params(); a1.glideMode = 1; a1.ampRelease = 0.0005;
    alwaysGlide.setParams(a0);
    legatoOnly.setParams(a1);
    alwaysGlide.noteOn(60, 1.0);
    legatoOnly.noteOn(60, 1.0);
    alwaysGlide.noteOff();
    legatoOnly.noteOff();
    for (int i = 0; i < 400; ++i) {
        alwaysGlide.process();
        legatoOnly.process();
    }
    assert(!alwaysGlide.active() && !legatoOnly.active());
    alwaysGlide.noteOn(72, 1.0);
    legatoOnly.noteOn(72, 1.0);
    assert(alwaysGlide.currentPitchNote() < 61.0);
    assert(std::abs(legatoOnly.currentPitchNote() - 72.0) < 1.0e-12);
}

static void testFreeRunningOscillators()
{
    VoiceParams p;
    p.osc1.level = 1.0;
    p.osc2.level = 0.0;
    p.subLevel = 0.0;
    p.noiseLevel = 0.0;
    p.lowPass.cutoffControl = 164.0;
    p.highPass.cutoffControl = 0.0;
    p.ampAttack = 0.0;
    p.ampDecay = 0.001;
    p.ampSustain = 1.0;
    p.ampRelease = 0.001;

    P6Voice immediate;
    P6Voice delayed;
    immediate.prepare(48000.0, 0x1234u);
    delayed.prepare(48000.0, 0x1234u);
    immediate.setParams(p);
    delayed.setParams(p);

    for (int i = 0; i < 137; ++i)
        delayed.process(); // VCO must advance even while inactive

    immediate.noteOn(60, 1.0);
    delayed.noteOn(60, 1.0);
    const auto a = immediate.process().preFilter;
    const auto b = delayed.process().preFilter;
    assert(std::abs(a - b) > 1.0e-4);
}

static void testDynamicSlop()
{
    P6Voice voice;
    voice.prepare(48000.0, 0x5eedu);
    VoiceParams p;
    p.osc1.level = 0.5;
    p.osc2.level = 0.5;
    p.slopDepthCents = 25.0;
    p.ampSustain = 1.0;
    p.lowPass.cutoffControl = 164.0;
    voice.setParams(p);
    voice.noteOn(60, 1.0);

    double lo = 1e9, hi = -1e9;
    for (int i = 0; i < 96000; ++i) {
        const auto sample = voice.process();
        lo = std::min(lo, sample.slop1Cents);
        hi = std::max(hi, sample.slop1Cents);
    }
    assert(hi - lo > 0.25);
}

static void testSsmCandidateSelfOscillation()
{
    CandidateLowPass4Pole filter;
    filter.prepare(48000.0);
    filter.start(1.0);
    double energy = 0.0;
    for (int i = 0; i < 12000; ++i) {
        const double y = filter.process(0.0, 440.0, 1.0, 1.0);
        assert(std::isfinite(y));
        energy += y * y;
    }
    assert(energy > 1.0e-4);

    // Once excited, the same resonance should ring or decay at each
    // internal rate. The old delayed loop rang at 96 kHz and decayed at
    // 192 kHz for 4 kHz cutoff and resonance 0.8.
    for (const int rate : {96000, 192000}) {
        for (const double cutoff : {1000.0, 4000.0, 8000.0}) {
            for (const double resonance : {0.8, 0.9}) {
                filter.prepare(rate);
                double lateEnergy = 0.0;
                int upwardCrossings = 0;
                double previous = 0.0;
                for (int i = 0; i < rate / 2; ++i) {
                    const double y = filter.process(i == 0 ? 0.05 : 0.0, cutoff, resonance, 1.0);
                    assert(std::isfinite(y));
                    if (i >= rate / 4) {
                        lateEnergy += y * y;
                        upwardCrossings += previous <= 0.0 && y > 0.0;
                    }
                    previous = y;
                }
                const double rms = std::sqrt(lateEnergy / (rate / 4));
                if (resonance < 0.85) {
                    assert(rms < 1.0e-5);
                } else {
                    assert(rms > 0.01);
                    const double frequency = 4.0 * upwardCrossings;
                    assert(std::abs(frequency - cutoff) < 0.025 * cutoff);
                }
            }
        }
    }
}

static void testSawLfoWrapCorrection()
{
    for (const auto shape : {P6LFO::Shape::Saw, P6LFO::Shape::ReverseSaw}) {
        P6LFO lfo;
        lfo.prepare(8000.0); lfo.setRate(1000.0); lfo.setShape(shape);
        double value = 0.0;
        for (int i = 0; i < 8; ++i) value = lfo.process();
        // At the wrap a two-sided BLEP crosses the midpoint. The opposite
        // sign instead gets clamped to an endpoint, leaving a hard step.
        assert(std::abs(value - 0.5) < 1.0e-12);
    }
}

static void testGlobalLfoShapesAndRouting()
{
    P6LFO lfo;
    lfo.prepare(48000.0);
    lfo.setRate(5.0);

    lfo.setShape(P6LFO::Shape::Triangle);
    double triMin = 1e9, triMax = -1e9;
    for (int i = 0; i < 12000; ++i) {
        const double y = lfo.process();
        triMin = std::min(triMin, y);
        triMax = std::max(triMax, y);
    }
    assert(triMin < -0.8 && triMax > 0.8);

    lfo.reset();
    lfo.setShape(P6LFO::Shape::Saw);
    for (int i = 0; i < 12000; ++i) {
        const double y = lfo.process();
        assert(y >= -1.0e-9 && y <= 1.0 + 1.0e-9);
    }

    // Same-seed voices should diverge when global LFO pitch routing is enabled.
    VoiceParams p;
    p.osc1.level = 1.0;
    p.osc2.level = 0.0;
    p.lowPass.cutoffControl = 164.0;
    p.ampAttack = 0.0;
    p.ampDecay = 0.001;
    p.ampSustain = 1.0;
    p.lfo.osc1Freq = true;

    P6Voice dry, mod;
    dry.prepare(48000.0, 123u);
    mod.prepare(48000.0, 123u);
    dry.setParams(p);
    mod.setParams(p);
    dry.noteOn(60, 1.0);
    mod.noteOn(60, 1.0);

    double difference = 0.0;
    for (int i = 0; i < 4000; ++i) {
        const double a = dry.process(0.0).preFilter;
        const double b = mod.process(0.5).preFilter;
        difference += std::abs(a - b);
    }
    assert(difference > 10.0);

    assert(rawLfoHz(0) < rawLfoHz(127));
    assert(rawLfoHz(127) < rawLfoHz(254));
}

static void testAftertouchRouting()
{
    VoiceParams p;
    p.osc1.level = 1.0;
    p.osc2.level = 0.0;
    p.lowPass.cutoffControl = 164.0;
    p.ampAttack = 0.0;
    p.ampDecay = 0.001;
    p.ampSustain = 1.0;
    p.aftertouch.amount = 1.0;
    p.aftertouch.osc1Freq = true;

    P6Voice a, b;
    a.prepare(48000.0, 0x99u);
    b.prepare(48000.0, 0x99u);
    a.setParams(p);
    b.setParams(p);
    a.noteOn(60, 1.0);
    b.noteOn(60, 1.0);

    double diff = 0.0;
    for (int i = 0; i < 4000; ++i)
        diff += std::abs(a.process(0.0, 0.0).preFilter - b.process(0.0, 1.0).preFilter);
    assert(diff > 10.0);
}

static void testEnvelopeLifecycle()
{
    ADSREnvelope env;
    env.prepare(48000.0);
    env.setTimes(0.005, 0.02, 0.03);
    env.setSustain(0.4);
    env.noteOn();
    double peak = 0.0;
    for (int i = 0; i < 10000; ++i)
        peak = std::max(peak, env.process());
    assert(peak > 0.99);
    assert(std::abs(env.value() - 0.4) < 1.0e-3);
    env.noteOff();
    for (int i = 0; i < 10000; ++i)
        env.process();
    assert(env.isIdle());
}

static void testParameterRegistry()
{
    const auto* osc1 = findProgramParameter(0);
    const auto* lp = findProgramParameter(45);
    const auto* fx = findProgramParameter(135);
    assert(osc1 && osc1->maximum == 60);
    assert(lp && lp->maximum == 164);
    assert(fx && fx->maximum == 1);
    assert(findProgramParameter(999) == nullptr);
}

static void testVoiceAudioRatePath()
{
    P6Voice voice;
    voice.prepare(48000.0, 0x12345678u);
    VoiceParams p;
    p.osc1.shape = 0.55;
    p.osc1.level = 0.5;
    p.osc2.shape = 0.25;
    p.osc2.level = 0.35;
    p.osc2.semitones = 7.0;
    p.subLevel = 0.15;
    p.noiseLevel = 0.01;
    p.sync = true;
    p.polyMod.filterEnvAmount = 0.5;
    p.polyMod.osc2Amount = 0.6;
    p.polyMod.osc1FreqAmount = 0.3;
    p.polyMod.osc1ShapeAmount = 0.1;
    p.polyMod.osc1PulseWidthAmount = 0.08;
    p.ampAttack = 0.002;
    p.ampDecay = 0.02;
    p.ampSustain = 0.7;
    p.ampRelease = 0.02;
    voice.setParams(p);
    voice.noteOn(60, 0.8);

    double energy = 0.0;
    double pmMovement = 0.0;
    double lastPm = 0.0;
    for (int i = 0; i < 12000; ++i) {
        const auto s = voice.process();
        assert(std::isfinite(s.dry));
        energy += s.dry * s.dry;
        pmMovement += std::abs(s.polyModSource - lastPm);
        lastPm = s.polyModSource;
    }
    assert(energy > 1.0);
    assert(pmMovement > 1.0);

    voice.noteOff();
    for (int i = 0; i < 12000; ++i)
        voice.process();
    assert(!voice.active());
}

static void testSerializedLayoutMapping()
{
    auto patch = makePatch("LAYOUT TEST");
    patch.rawPayload.fill(0);
    patch.rawPayload[0] = 12;   // Osc1Freq
    patch.rawPayload[7] = 101;  // Osc1Level
    patch.rawPayload[19] = 77;  // LP cutoff raw
    patch.rawPayload[77] = 200; // PolyMod filter env raw signed-centered
    std::fill(patch.rawPayload.begin() + SysexCodec::kPatchNameOffset,
              patch.rawPayload.begin() + SysexCodec::kPatchNameOffset + SysexCodec::kPatchNameLength,
              static_cast<std::uint8_t>(' '));
    const std::string name = "LAYOUT TEST";
    std::copy(name.begin(), name.end(), patch.rawPayload.begin() + SysexCodec::kPatchNameOffset);

    const auto syx = SysexCodec::encodeEditBuffer(patch);
    const auto decoded = SysexCodec::decode(syx);
    assert(decoded.ok);
    assert(decoded.patch.rawParameters.size() == serializedParameterLayout().size());

    auto findRaw = [&](std::uint16_t nrpn) -> std::uint16_t {
        for (const auto& rp : decoded.patch.rawParameters)
            if (rp.id == nrpn) return rp.raw;
        return 0xffff;
    };
    assert(findRaw(0) == 12);
    assert(findRaw(2) == 101);
    assert(findRaw(45) == 77);
    assert(findRaw(143) == 200);

    const auto* p = findSerializedByNrpn(143);
    assert(p && p->sysexOffset == 77);
    assert(p->type == SerializedValueType::SignedCentered);

    // Factory-bank correlations show two serialized aftertouch destination bytes
    // are swapped relative to the printed NRPN ordering.  Keep the NRPN identity
    // correct while mapping it to the byte the hardware actually stores.
    const auto* atHp = findSerializedByNrpn(113);
    const auto* atAmp = findSerializedByNrpn(114);
    assert(atHp && atHp->sysexOffset == 75);
    assert(atAmp && atAmp->sysexOffset == 74);

    // Effect type domains in the 2015 factory payload are A=0..5, B=0..9.
    const auto* fxA = findSerializedByNrpn(119);
    const auto* fxB = findSerializedByNrpn(127);
    assert(fxA && fxA->maximum == 5);
    assert(fxB && fxB->maximum == 9);
}

static void testNrpnDecoder()
{
    NrpnDecoder d;
    assert(!d.processCC(99, 0));
    assert(!d.processCC(98, 45));
    assert(!d.processCC(6, 1));
    const auto u = d.processCC(38, 10); // 138, within LP cutoff 0..164
    assert(u);
    assert(u->parameter == 45);
    assert(u->value == 138);

    // Preserve the currently supported fine-only update until hardware
    // evidence justifies a different NRPN transaction policy.
    const auto fine = d.processCC(38, 11);
    assert(fine && fine->parameter == 45 && fine->value == 139);

    P6PatchState patch;
    applyRawNrpn(patch, *u);
    assert(patch.rawParameters.size() == 1);
    assert(patch.rawParameters[0].raw == 138);
    assert(patch.rawParameters[0].normalized > 0.8f);

    // Clamp through official registry.
    applyRawNrpn(patch, NrpnUpdate{45, 500});
    assert(patch.rawParameters[0].raw == 164);
    assert(patch.rawParameters[0].normalized == 1.0f);

    // Sequence notes have a nonzero lower bound; out-of-range MIDI is clamped.
    applyRawNrpn(patch, NrpnUpdate{256, 0});
    const auto sequence = std::find_if(patch.rawParameters.begin(), patch.rawParameters.end(),
                                       [](const auto& parameter) { return parameter.id == 256; });
    assert(sequence != patch.rawParameters.end() && sequence->raw == 12 && sequence->normalized == 0.0f);
}

static void testVelocityReassignment()
{
    // At 1x the VCA can be checked directly, without decimator history.
    for (int rate : {44100, 48000, 96000}) {
        P6Voice voice;
        voice.prepare(rate, 1, 1);
        VoiceParams p;
        p.ampVelocity = true;
        p.ampSustain = 1.;
        voice.setParams(p);
        auto checkGain = [&](double expected) {
            const auto y = voice.process();
            const double unscaled = y.lowPass * y.ampEnvelope;
            assert(std::abs(y.dry - unscaled * expected) < 1.e-8);
            return std::abs(unscaled);
        };
        voice.noteOn(60, .9);
        voice.noteOn(61, .2); // Same sample, still silent.
        double energy = 0.;
        for (int i = 0; i < rate / 10; ++i)
            energy += checkGain(.2);
        assert(energy > .01);

        double gain = .2;
        for (double target : {1., .1, .7}) {
            voice.noteOn(65, target, target != .1); // Include legato.
            for (int i = 0; i < rate / 500; ++i) {
                gain = target + (gain - target) * std::exp(-1. / (.003 * rate));
                checkGain(gain);
            }
        }
        for (int i = 0; i < rate / 10; ++i)
            voice.process();
        checkGain(.7);
        const double origin = voice.process().dry;
        voice.noteOn(57, .15, true, true);
        // New velocity applies immediately to the new signal. Only the
        // output mixes in the preceding sample during the 0.4 ms bridge.
        for (int i = 0; i < rate / 100; ++i) {
            auto y = voice.process();
            const double t = std::min(1., i / (.0004 * rate));
            const double target = y.lowPass * y.ampEnvelope * .15;
            const double expected = origin + (target-origin)*t*t*(3.-2.*t);
            assert(std::abs(y.dry - expected) < 1.e-8);
        }
        voice.silence();
        voice.noteOn(60, .8);
        for (int i = 0; i < rate / 100; ++i)
            checkGain(.8);
    }

    // Exercise the actual seventh-note allocator with a held chord.
    for (bool rising : {false, true}) {
        P6Engine engine;
        engine.prepare(48000, 2);
        VoiceParams p;
        p.osc1.shape = 0.;
        p.osc2.level = 0.;
        p.lowPass.cutoffControl = 92.;
        p.ampVelocity = true;
        p.ampSustain = 1.;
        engine.setVoiceParams(p);
        for (int note : {45, 49, 52, 57, 61, 64})
            engine.noteOn(note, rising ? .1 : 1.);
        double previous = 0., worst = 0.;
        // Phase 2 of the audit produced the largest downward step.
        for (int i = -6109; i < 960; ++i) {
            if (i == 0)
                engine.noteOn(69, rising ? 1. : .1);
            const double y = engine.process().left;
            assert(std::isfinite(y));
            if (i >= 0)
                worst = std::max(worst, std::abs(y - previous));
            previous = y;
        }
        assert(worst > 0. && worst < .05);
    }
}

static void testSingleVoiceUnisonPan()
{
    for (int rate : {44100, 48000, 96000}) {
        for (int factor : {1, 2, 4, 8}) {
            P6Engine e;
            e.prepare(rate, factor);
            VoiceParams params;
            params.osc1.level = 0.8;
            params.osc2.level = 0.0;
            params.ampAttack = 0.001;
            params.ampSustain = 1.0;
            e.setVoiceParams(params);
            e.setUnison(true, 0., 1);
            e.setPanSpread(1.);
            e.noteOn(60, 1.);
            double energy = 0.;
            for (int i = 0; i < rate/25; ++i) {
                const auto y = e.process();
                assert(std::abs(y.left-y.right) < 1.e-10);
                energy += y.left*y.left;
            }
            assert(energy > .01);

            // Leave unison on a held key. Moving slot zero back to the left
            // must be gradual and repeated parameter updates must not stall it.
            e.setUnison(false);
            auto first = e.process();
            assert(std::abs(first.left-first.right) < 0.01);
            for (int i = 0; i < rate/4; ++i) {
                if (i%64 == 0) e.setUnison(false);
                auto y = e.process();
                if (i > rate/5) assert(std::abs(y.right) < .0001);
            }
            e.setUnison(true, 0., 1);
            for (int i = 0; i < rate/4; ++i) {
                auto y = e.process();
                if (i > rate/5) assert(std::abs(y.left-y.right) < .0001);
            }
            e.setChordMode(true);
            double side = 0.;
            for (int i = 0; i < rate/16; ++i) {
                auto y = e.process();
                side += std::abs(y.left-y.right);
            }
            assert(side > .01);
        }
    }
}

static void testIdleVoiceRotation()
{
    for (int factor : {1, 2, 4, 8}) {
        for (int mode : {-2, -1, 0, 1, 2, 3}) {
            P6Engine e;
            e.prepare(48000, factor);
            VoiceParams p;
            p.ampRelease = .002;
            p.ampSustain = 1.;
            p.glideOn = mode >= 0;
            p.glideMode = std::max(mode, 0);
            p.glideSeconds = .1;
            e.setVoiceParams(p);
            e.setPanSpread(mode == -2 ? 0. : 1.);
            for (int i = 0; i < 12; ++i) {
                const int note = i%2 ? 60 : 48;
                e.noteOn(note, 1.);
                const int slot = mode == -1 ? i%6 : 0;
                assert(e.soundingNotes()[slot] == note);
                for (int n = 0; n < 400; ++n) e.process();
                e.noteOff(note);
                for (int n = 0; n < 400; ++n) e.process();
                assert(e.activeVoiceCount() == 0);
            }
        }
    }

    P6Engine e;
    e.prepare(48000, 2);
    VoiceParams p;
    p.ampSustain = 1.;
    p.ampRelease = .1;
    e.setVoiceParams(p);
    e.setPanSpread(1.);
    e.noteOn(48, 1.);
    for (int n = 0; n < 1000; ++n) e.process();
    e.setSustainPedal(true);
    e.noteOff(48);
    assert(e.sustainedVoiceCount() == 1);
    e.noteOn(55, 1.);
    assert(e.soundingNotes()[0] == 48 && e.soundingNotes()[1] == 55);
    e.setSustainPedal(false);
    for (int n = 0; n < 100; ++n) e.process();
    e.noteOn(60, 1.);
    assert(e.soundingNotes()[0] == 48 && e.soundingNotes()[2] == 60);
    for (int n = 0; n < 6000; ++n) e.process();
    assert(!e.analogVoiceActive(0));
    // Unused slots precede the recently released slot zero.
    for (int n = 3; n < 6; ++n) {
        e.noteOn(60+n, 1.);
        assert(e.soundingNotes()[n] == 60+n);
    }
    e.noteOn(67, 1.);
    assert(e.soundingNotes()[0] == 67);
    // All held. The oldest held key, not the first slot, must be stolen.
    e.noteOn(69, 1.);
    assert(e.soundingNotes()[1] == 69 && e.soundingNotes()[0] == 67);
}

static void testSixVoiceAllocator()
{
    P6Engine engine;
    engine.prepare(48000.0);
    VoiceParams p;
    p.osc1.level = 0.4;
    p.osc2.level = 0.2;
    p.ampAttack = 0.001;
    p.ampRelease = 0.01;
    engine.setVoiceParams(p);
    engine.setPanSpread(1.0);

    for (int n = 60; n < 66; ++n)
        engine.noteOn(n, 0.8);
    assert(engine.activeVoiceCount() == 6);

    double energyL = 0.0, energyR = 0.0;
    for (int i = 0; i < 2000; ++i) {
        const auto s = engine.process();
        energyL += s.left * s.left;
        energyR += s.right * s.right;
    }
    assert(energyL > 0.1 && energyR > 0.1);

    // Seventh note must steal rather than exceed hardware polyphony.
    engine.noteOn(72, 0.8);
    assert(engine.activeVoiceCount() == 6);
    engine.allNotesOff();
    for (int i = 0; i < 6000; ++i)
        engine.process();
    assert(engine.activeVoiceCount() == 0);

    engine.setUnison(true, 10.0);
    engine.noteOn(60, 1.0);
    assert(engine.activeVoiceCount() == 6);
    engine.noteOff(60);
}

static void testParameterMapper()
{
    P6PatchState patch;
    patch.rawPayload.fill(0);
    patch.rawPayload[0] = 24;    // Osc1 unison reference (factory-bank evidence)
    patch.rawPayload[1] = 31;    // Osc2 +7 semitones
    patch.rawPayload[2] = 254;   // Osc2 fine +50 cents
    patch.rawPayload[3] = 127;   // Osc1 saw midpoint
    patch.rawPayload[4] = 254;   // Osc2 pulse end
    patch.rawPayload[5] = 127;   // PW near square
    patch.rawPayload[6] = 127;
    patch.rawPayload[7] = 127;
    patch.rawPayload[8] = 64;
    patch.rawPayload[9] = 32;
    patch.rawPayload[10] = 0;
    patch.rawPayload[11] = 1;    // sync
    patch.rawPayload[12] = 1;    // Osc2 keyboard
    patch.rawPayload[17] = 24;   // legacy NRPN metadata allows 24; hardware/manual cap is 12
    patch.rawPayload[18] = 64;   // vintage/slop
    patch.rawPayload[19] = 100;  // LP cutoff
    patch.rawPayload[20] = 128;  // LP resonance
    patch.rawPayload[21] = 2;    // full key tracking
    patch.rawPayload[23] = 12;   // HP cutoff
    patch.rawPayload[29] = 127;  // neutral LP env amount
    patch.rawPayload[30] = 127;  // neutral HP env amount
    patch.rawPayload[31] = 127;  // VCA env amount
    patch.rawPayload[36] = 0;
    patch.rawPayload[38] = 20;
    patch.rawPayload[40] = 100;
    patch.rawPayload[42] = 20;
    patch.rawPayload[43] = 1;    // amp velocity
    patch.rawPayload[77] = 254;  // Poly Mod filter env full positive
    patch.rawPayload[78] = 127;  // Poly Mod Osc2 neutral
    patch.rawPayload[79] = 1;    // Osc1 freq destination
    patch.rawPayload[82] = 1;    // LP destination
    patch.rawPayload[59] = 127;  // LFO frequency
    patch.rawPayload[63] = 200;  // LFO initial amount
    patch.rawPayload[62] = 3;    // LFO square
    patch.rawPayload[64] = 1;    // LFO -> Osc1
    patch.rawPayload[67] = 1;    // LFO -> LPF
    patch.rawPayload[70] = 200;  // aftertouch amount positive
    patch.rawPayload[71] = 1;    // aftertouch -> Osc1
    patch.rawPayload[74] = 1;    // aftertouch -> amp (serialized byte order differs from NRPN order)
    patch.rawPayload[84] = 1;    // unison on
    patch.rawPayload[85] = 2;    // 3 unison voices
    patch.rawPayload[86] = 5;    // last-note retrigger
    populateRawParametersFromPayload(patch);

    const auto m = mapPatchToDSP(patch);
    assert(std::abs(m.voice.osc1.semitones) < 1.0e-9);
    assert(std::abs(m.voice.osc2.semitones - 7.0) < 1.0e-9);
    assert(std::abs(m.voice.osc2.fineCents - 50.0) < 1.0e-6);
    assert(std::abs(m.voice.osc1.shape - 0.5) < 0.01);
    assert(m.voice.sync);
    assert(m.voice.osc2KeyTrack);
    assert(std::abs(m.voice.lowPass.keyTrack - 1.0) < 1.0e-9);
    assert(std::abs(m.voice.lowPass.envAmountOctaves) < 1.0e-9);
    assert(m.voice.polyMod.filterEnvAmount > 0.99);
    assert(m.voice.polyMod.osc1FreqAmount > 0.0);
    assert(m.voice.lowPass.polyModAmountOctaves > 0.0);
    assert(m.lfo.rateHz > 1.0);
    assert(m.lfo.shape == 3);
    assert(m.lfo.initialAmount > 0.7);
    assert(m.voice.lfo.osc1Freq && m.voice.lfo.lowPass);
    assert(m.voice.aftertouch.amount > 0.5);
    assert(m.voice.aftertouch.osc1Freq && m.voice.aftertouch.amp);
    assert(m.unison && m.unisonMode == 2);
    assert(m.keyMode == 5);
    assert(std::abs(m.pitchBendRangeSemitones - 12.0) < 1.0e-12);
    assert(!m.chordMode);
    assert(m.slopAmount > 0.49 && m.slopAmount < 0.52);
    assert(m.slopMode == SlopMode::Standard);

    assert(rawEnvelopeTime(0, 22.0) < rawEnvelopeTime(64, 22.0));
    assert(rawEnvelopeTime(64, 22.0) < rawEnvelopeTime(127, 22.0));
    assert(rawFilterCutoffHz(120, 48000.0) > rawFilterCutoffHz(60, 48000.0));

    // Calibration hooks must alter DSP-domain mapping only, never raw state.
    MapperCalibration c;
    c.filterSemitonesPerRaw = 0.5;
    c.lowPassResonanceScale = 0.5;
    const auto mc = mapPatchToDSP(patch, c);
    assert(mc.voice.lowPass.resonance > 0.24 && mc.voice.lowPass.resonance < 0.26);
    assert(rawFilterCutoffHz(100, 48000.0, c) < rawFilterCutoffHz(100, 48000.0));

    // Optional nonlinear cutoff law must preserve endpoints and monotonicity.
    MapperCalibration curved;
    curved.filterBaseHz = 80.0;
    curved.filterTopHz = 18000.0;
    curved.filterCurveExponent = 1.5;
    const double c0 = rawFilterCutoffHz(0, 48000.0, curved);
    const double c82 = rawFilterCutoffHz(82, 48000.0, curved);
    const double c164 = rawFilterCutoffHz(164, 48000.0, curved);
    assert(std::abs(c0 - 80.0) < 1.0e-6);
    assert(c82 > c0 && c164 > c82);
    assert(std::abs(c164 - 18000.0) < 1.0);
    const auto mcurved = mapPatchToDSP(patch, curved);
    assert(std::abs(mcurved.voice.filterCurveExponent - 1.5) < 1.0e-9);
    assert(std::abs(mcurved.voice.filterTopHz - 18000.0) < 1.0e-9);

    MapperCalibration piecewise;
    piecewise.filterBaseHz = 90.0;
    piecewise.filterSemitonesPerRaw = 0.37;
    piecewise.filterKneeRaw = 100.0;
    piecewise.filterHighSemitonesPerRaw = 0.9;
    const double p90 = rawFilterCutoffHz(90, 48000.0, piecewise);
    const double p100 = rawFilterCutoffHz(100, 48000.0, piecewise);
    const double p140 = rawFilterCutoffHz(140, 48000.0, piecewise);
    assert(p100 > p90 && p140 > p100);
    const auto mpiece = mapPatchToDSP(patch, piecewise);
    assert(std::abs(mpiece.voice.filterKneeRaw - 100.0) < 1.0e-9);
    assert(std::abs(mpiece.voice.filterHighSemitonesPerRaw - 0.9) < 1.0e-9);

    const auto refA = referenceACandidateV07();
    assert(std::abs(refA.filterBaseHz - 88.97694831931565) < 1.0e-9);
    assert(std::abs(refA.filterSemitonesPerRaw - 0.37) < 1.0e-12);
    assert(std::abs(refA.filterEnvelopeCurveExponent - 3.0) < 1.0e-12);
    assert(std::abs(refA.filterAttackMaxSeconds - 2.5) < 1.0e-12);
    assert(std::abs(refA.lowPassResonanceScale - 0.7) < 1.0e-12);

    const auto refA8 = referenceACandidateV08();
    assert(std::abs(refA8.filterBaseHz - refA.filterBaseHz) < 1.0e-12);
    assert(std::abs(refA8.highPassFilterBaseHz - 40.0) < 1.0e-12);
    assert(std::abs(refA8.highPassFilterCurveExponent - 4.0) < 1.0e-12);
    assert(std::abs(refA8.highPassFilterTopHz - 20000.0) < 1.0e-9);
    const auto refA8Mapped = mapPatchToDSP(patch, refA8);
    assert(std::abs(refA8Mapped.voice.highPassFilterBaseHz - 40.0) < 1.0e-12);
    assert(std::abs(refA8Mapped.voice.highPassFilterCurveExponent - 4.0) < 1.0e-12);

    const auto refA9 = referenceACandidateV09();
    assert(std::abs(refA9.polyModOscPitchRangeOctaves - 4.0) < 1.0e-12);
    assert(std::abs(refA9.polyModShapeRange - 1.0) < 1.0e-12);
    assert(std::abs(refA9.polyModPulseWidthRange - 0.5) < 1.0e-12);
    assert(std::abs(refA9.polyModFilterRangeOctaves - 7.0) < 1.0e-12);
    assert(std::abs(refA9.syncResetPhase) < 1.0e-12);
    assert(std::abs(refA9.syncTriggerPhase) < 1.0e-12);
    assert(std::abs(refA9.osc2MixerPolarity - 1.0) < 1.0e-12);
    const auto refA9Mapped = mapPatchToDSP(patch, refA9);
    assert(std::abs(refA9Mapped.voice.polyMod.osc1FreqAmount - 4.0) < 1.0e-12);
    assert(std::abs(refA9Mapped.voice.lowPass.polyModAmountOctaves - 7.0) < 1.0e-12);

    auto resonancePatch = patch;
    double previousResonance = -1.0;
    for (std::uint16_t raw = 0; raw <= 255; ++raw) {
        applyRawNrpn(resonancePatch, {46, raw});
        const double resonance = mapPatchToDSP(resonancePatch, refA9).voice.lowPass.resonance;
        assert(resonance >= previousResonance);
        if (raw <= 178)
            assert(std::abs(resonance - 0.7 * raw / 255.0) < 1.0e-12);
        if (raw == 238)
            assert(resonance > 4.0 / 4.6);
        previousResonance = resonance;
    }
    assert(std::abs(previousResonance - 1.0) < 1.0e-12);

    // Glide lives at raw offsets 14..16 / NRPN 30,28,29.
    auto glidePatch = patch;
    glidePatch.rawPayload[14] = 70;
    glidePatch.rawPayload[15] = 3;
    glidePatch.rawPayload[16] = 1;
    populateRawParametersFromPayload(glidePatch);
    const auto mg = mapPatchToDSP(glidePatch);
    assert(mg.voice.glideOn);
    assert(mg.voice.glideMode == 3);
    assert(mg.voice.glideSeconds > 0.1 && mg.voice.glideSeconds < 0.2);

    assert(patch.rawPayload[19] == 100 && patch.rawPayload[20] == 128);
}

static void testPatchToEnginePath()
{
    P6PatchState patch;
    patch.rawPayload.fill(0);
    patch.rawPayload[0] = 24;
    patch.rawPayload[1] = 24;
    patch.rawPayload[3] = 127;
    patch.rawPayload[4] = 127;
    patch.rawPayload[5] = 127;
    patch.rawPayload[6] = 127;
    patch.rawPayload[7] = 100;
    patch.rawPayload[8] = 50;
    patch.rawPayload[19] = 135;  // mostly open LP candidate
    patch.rawPayload[23] = 0;
    patch.rawPayload[27] = 127;  // program volume
    patch.rawPayload[31] = 127;  // amp env amount
    patch.rawPayload[36] = 0;
    patch.rawPayload[38] = 10;
    patch.rawPayload[40] = 110;
    patch.rawPayload[42] = 10;
    patch.rawPayload[84] = 1;
    patch.rawPayload[85] = 2;    // three voices
    populateRawParametersFromPayload(patch);

    P6Engine engine;
    engine.prepare(48000.0);
    engine.loadPatch(patch);
    assert(engine.unisonVoiceCount() == 3);
    engine.noteOn(60, 1.0);
    assert(engine.activeVoiceCount() == 3);

    double energy = 0.0;
    for (int i = 0; i < 6000; ++i) {
        const auto s = engine.process();
        assert(std::isfinite(s.left) && std::isfinite(s.right));
        energy += s.left * s.left + s.right * s.right;
    }
    assert(energy > 0.001);
    engine.noteOff(60);
}

static void testSysexStreamBankDecode()
{
    auto a = makePatch("BANK A");
    auto b = makePatch("BANK B");
    auto c = makePatch("EDIT C");
    const auto sa = SysexCodec::encodeProgramDump(a, 5, 0);
    const auto sb = SysexCodec::encodeProgramDump(b, 5, 1);
    const auto sc = SysexCodec::encodeEditBuffer(c);
    std::vector<std::uint8_t> bank{0x7e, 0x00}; // harmless junk before stream
    bank.insert(bank.end(), sa.begin(), sa.end());
    bank.insert(bank.end(), sb.begin(), sb.end());
    bank.insert(bank.end(), sc.begin(), sc.end());
    bank.push_back(0x00);

    const auto decoded = decodeP6SysexStream(bank);
    assert(decoded.errors.empty());
    assert(decoded.entries.size() == 3);
    assert(decoded.skippedBytes == 3);
    assert(decoded.entries[0].patch.bank == 5 && decoded.entries[0].patch.program == 0);
    assert(decoded.entries[1].patch.name == "BANK B");
    assert(decoded.entries[2].kind == SysexKind::EditBuffer);

    // A packed SysEx payload is seven-bit clean. Do not silently strip the
    // high bit from corrupt data; still recover the following valid message.
    for (std::uint8_t bad : {std::uint8_t{0x80}, std::uint8_t{0xf0}, std::uint8_t{0xf7}}) {
        auto corrupt = sa;
        corrupt[20] = bad;
        assert(!SysexCodec::decode(corrupt).ok);
        corrupt.insert(corrupt.end(), sb.begin(), sb.end());
        const auto recovered = decodeP6SysexStream(corrupt);
        assert(!recovered.errors.empty());
        assert(recovered.entries.size() == 1);
        assert(recovered.entries[0].patch.program == 1);
    }
}

static void testSequenceCodecAndNrpnMapping()
{
    P6PatchState patch;
    patch.rawPayload.fill(0);

    // Track 1, step 1. The stored velocity high bit must survive decode/edit.
    patch.rawPayload[P6Sequence::kPayloadOffset + 0] = 69;
    patch.rawPayload[P6Sequence::kPayloadOffset + 64] = static_cast<std::uint8_t>(0x80u | 71u);
    // Track 2, step 3 proves the 128-byte stride.
    patch.rawPayload[P6Sequence::kPayloadOffset + 128 + 2] = 48;
    patch.rawPayload[P6Sequence::kPayloadOffset + 128 + 64 + 2] = 96;

    const auto seq = decodeSequence(patch);
    assert(seq.tracks[0][0].noteRaw == 69);
    assert(seq.tracks[0][0].velocity == 71);
    assert(seq.tracks[0][0].highBitFlag);
    assert(seq.tracks[1][2].noteRaw == 48);
    assert(seq.tracks[1][2].velocity == 96);

    auto edited = patch;
    applyRawNrpn(edited, NrpnUpdate{256, 72});      // track1 note1
    applyRawNrpn(edited, NrpnUpdate{320, 55});      // track1 velocity1
    applyRawNrpn(edited, NrpnUpdate{384 + 2, 64});  // track2 note3
    assert(edited.rawPayload[P6Sequence::kPayloadOffset] == 72);
    // High-bit metadata is preserved while low seven velocity bits change.
    assert(edited.rawPayload[P6Sequence::kPayloadOffset + 64] == (0x80u | 55u));
    assert(edited.rawPayload[P6Sequence::kPayloadOffset + 128 + 2] == 64);

    SequenceNrpnAddress a{};
    assert(sequenceAddressForNrpn(1023, a));
    assert(a.track == 5 && a.step == 63 && a.velocity);
    assert(!sequenceAddressForNrpn(1024, a));

    auto seq2 = decodeSequence(edited);
    P6PatchState roundTrip;
    roundTrip.rawPayload.fill(0x5a);
    encodeSequence(roundTrip, seq2);
    for (std::size_t i = 0; i < P6Sequence::kPayloadSize; ++i)
        assert(roundTrip.rawPayload[P6Sequence::kPayloadOffset + i] ==
               edited.rawPayload[P6Sequence::kPayloadOffset + i]);
    assert(roundTrip.rawPayload[0] == 0x5a); // encoder touches sequence only
}

static void testNrpnEditsCanonicalPayload()
{
    P6PatchState patch;
    patch.rawPayload.fill(0);
    populateRawParametersFromPayload(patch);

    applyRawNrpn(patch, NrpnUpdate{45, 123});
    assert(patch.rawPayload[19] == 123);

    for (std::size_t i = 0; i < SysexCodec::kPatchNameLength; ++i)
        patch.rawPayload[SysexCodec::kPatchNameOffset + i] = ' ';
    applyRawNrpn(patch, NrpnUpdate{236, static_cast<std::uint16_t>('P')});
    applyRawNrpn(patch, NrpnUpdate{237, static_cast<std::uint16_t>('6')});
    assert(patch.name == "P6");

    const auto encoded = SysexCodec::encodeEditBuffer(patch);
    const auto decoded = SysexCodec::decode(encoded);
    assert(decoded.ok);
    assert(decoded.patch.rawPayload[19] == 123);
    assert(decoded.patch.name == "P6");
}


static void testOversamplingControlChanges()
{
    // Reusing a filter at another rate must recompute its coefficients,
    // even with the same cutoff. Change resonance independently as well.
    CandidateHighPass2Pole hp, freshHp;
    CandidateLowPass4Pole lp, freshLp;
    hp.prepare(48000.);
    lp.prepare(48000.);
    hp.process(.1, 1200., .3);
    lp.process(.1, 1200., .3, 1.);
    for (auto* filter : {&hp, &freshHp}) filter->prepare(192000.);
    for (auto* filter : {&lp, &freshLp}) filter->prepare(192000.);
    for (double x : {.3, -.7, .1, 0.}) {
        assert(hp.process(x, 1200., .8) == freshHp.process(x, 1200., .8));
        assert(lp.process(x, 1200., .3, 1.) == freshLp.process(x, 1200., .3, 1.));
    }

    // Change the calibration while both cutoff controls remain stationary.
    P6Voice v;
    v.prepare(96000., 1, 8);
    VoiceParams p;
    p.lowPass.cutoffControl = 100.;
    p.highPass.cutoffControl = 37.;
    v.setParams(p);
    v.noteOn(60);
    const auto before = v.process();
    p.filterBaseHz *= 2.;
    v.setParams(p);
    const auto after = v.process();
    assert(after.lowPassCutoffHz == 2. * before.lowPassCutoffHz);
    assert(after.highPassCutoffHz == 2. * before.highPassCutoffHz);

    // Match the last internal sample against a full-rate voice before
    // decimation, including host-rate controls and audio-rate modulation.
    for (int factor : {2, 4, 8}) {
        P6Voice oversampled, reference;
        oversampled.prepare(96000., 17, factor);
        reference.prepare(96000. * factor, 17, 1);
        VoiceParams mod;
        mod.lfo.lowPass = mod.lfo.highPass = true;
        mod.aftertouch.amount = -.65;
        mod.aftertouch.lowPass = true;
        mod.aftertouch.osc2Freq = true;
        mod.lowPass = {81., .91, .5, true, 2., .45};
        mod.highPass = {33., .2, .5, false, -.25, .1};
        mod.polyMod.osc2Amount = .6;
        for (auto* voice : {&oversampled, &reference}) {
            voice->setParams(mod);
            voice->noteOn(65, .8);
        }
        for (int i = 0; i < 1024; ++i) {
            if (i == 512) {
                mod.aftertouch.highPass = true;
                mod.lfo.lowPass = false;
                mod.lowPass.cutoffControl = 60.;
                oversampled.setParams(mod);
                reference.setParams(mod);
            }
            const double lfo = .3 * std::sin(i * .03);
            const double pressure = i / 800.;
            AnalogOffsets offsets;
            offsets.cutoffSemitones = -.7 * pressure;
            oversampled.setAnalogOffsets(offsets);
            reference.setAnalogOffsets(offsets);
            const auto actual = oversampled.process(lfo, pressure);
            VoiceSample expected{};
            for (int j = 0; j < factor; ++j) expected = reference.process(lfo, pressure);
            assert(actual.highPassCutoffHz == expected.highPassCutoffHz);
            assert(actual.lowPassCutoffHz == expected.lowPassCutoffHz);
            assert(actual.highPass == expected.highPass);
            assert(actual.lowPass == expected.lowPass);
        }
    }

    // Warm the geometry, then change just one input and compare against a
    // fresh oscillator through multiple wraps and fractional sync resets.
    for (int changed = 0; changed < 3; ++changed) {
        PolyBLEPOscillator warm, fresh;
        warm.prepare(192000.);
        warm.setShape(.8);
        warm.setPulseWidth(.2);
        warm.setMeanNormalizationAmount(1.);
        warm.process();
        for (auto* osc : {&warm, &fresh}) {
            osc->prepare(192000.);
            osc->reset(.97);
            osc->setFrequency(7200.);
            osc->setShape(changed == 0 ? .7 : .8);
            osc->setPulseWidth(changed == 1 ? .35 : .2);
            osc->setMeanNormalizationAmount(changed == 2 ? .25 : 1.);
        }
        for (int i = 0; i < 128; ++i) {
            if (i == 37) assert(warm.process(.4) == fresh.process(.4));
            else assert(warm.process() == fresh.process());
        }
    }
}

static void testDiagnosticOversamplingAndBypasses()
{
    VoiceParams p;
    p.osc1.shape = 0.58;
    p.osc1.pulseWidth = 0.41;
    p.osc1.level = 0.7;
    p.osc2.shape = 0.42;
    p.osc2.pulseWidth = 0.55;
    p.osc2.level = 0.6;
    p.osc2.semitones = -12.0;
    p.subLevel = 0.25;
    p.noiseLevel = 0.03;
    p.sync = false;
    p.polyMod.filterEnvAmount = 0.7;
    p.polyMod.osc2Amount = 0.8;
    p.polyMod.osc1FreqAmount = 1.5;
    p.polyMod.osc1ShapeAmount = 0.5;
    p.polyMod.osc1PulseWidthAmount = 0.2;
    p.lowPass.cutoffControl = 30.0;
    p.highPass.cutoffControl = 80.0;
    p.ampAttack = 0.0;
    p.ampDecay = 0.001;
    p.ampSustain = 1.0;
    p.ampRelease = 0.001;
    p.filterAttack = 0.0;
    p.filterDecay = 0.01;
    p.filterSustain = 1.0;
    p.filterRelease = 0.01;

    // All supported oversampling factors must remain finite and produce
    // non-trivial audio. This is a diagnostic capability, not a new default.
    for (int factor : {1, 2, 4, 8}) {
        P6Voice v;
        v.prepare(48000.0, 0x55aa11u, factor);
        v.setParams(p);
        VoiceDiagnostics d;
        d.mix = VoiceDiagnosticMix::Osc1Only;
        d.bypassFilters = true;
        d.bypassPolyMod = true;
        v.setDiagnostics(d);
        v.noteOn(60, 1.0);
        double energy = 0.0;
        for (int i = 0; i < 4096; ++i) {
            const auto x = v.process();
            assert(std::isfinite(x.dry));
            energy += x.dry * x.dry;
        }
        assert(energy > 10.0);
    }

    // Poly-Mod bypass must make the audible result independent of destination
    // depths while retaining the raw source in VoiceSample for inspection.
    P6Voice a, b;
    a.prepare(48000.0, 0x123abc, 2);
    b.prepare(48000.0, 0x123abc, 2);
    auto p2 = p;
    p2.polyMod.osc1FreqAmount = 4.0;
    p2.polyMod.osc1ShapeAmount = 1.0;
    p2.polyMod.osc1PulseWidthAmount = 0.5;
    a.setParams(p);
    b.setParams(p2);
    VoiceDiagnostics bypass;
    bypass.mix = VoiceDiagnosticMix::Osc1Only;
    bypass.bypassFilters = true;
    bypass.bypassPolyMod = true;
    a.setDiagnostics(bypass);
    b.setDiagnostics(bypass);
    a.noteOn(60, 1.0);
    b.noteOn(60, 1.0);
    double diff = 0.0;
    double sourceMovement = 0.0;
    for (int i = 0; i < 4096; ++i) {
        const auto xa = a.process();
        const auto xb = b.process();
        diff += std::abs(xa.dry - xb.dry);
        sourceMovement += std::abs(xa.polyModSource);
    }
    assert(diff < 1.0e-9);
    assert(sourceMovement > 1.0);

    // Force-sync is deliberately separate from the patch bit so a dry sync
    // corpus can be generated without mutating canonical hardware state.
    P6Voice freeRun, forced;
    freeRun.prepare(48000.0, 0x778899u, 4);
    forced.prepare(48000.0, 0x778899u, 4);
    auto ps = p;
    ps.osc1.semitones = 19.0;
    ps.osc2.semitones = 0.0;
    ps.polyMod = {};
    ps.sync = false;
    freeRun.setParams(ps);
    forced.setParams(ps);
    VoiceDiagnostics dfree;
    dfree.mix = VoiceDiagnosticMix::Osc1Only;
    dfree.bypassFilters = true;
    dfree.bypassPolyMod = true;
    VoiceDiagnostics dsync = dfree;
    dsync.forceSync = true;
    freeRun.setDiagnostics(dfree);
    forced.setDiagnostics(dsync);
    freeRun.noteOn(48, 1.0);
    forced.noteOn(48, 1.0);
    double syncDifference = 0.0;
    for (int i = 0; i < 6000; ++i)
        syncDifference += std::abs(freeRun.process().dry - forced.process().dry);
    assert(syncDifference > 10.0);
}


static VoiceParams performanceTestVoiceParams()
{
    VoiceParams p;
    p.osc1.level = 1.0;
    p.osc2.level = 0.0;
    p.subLevel = 0.0;
    p.noiseLevel = 0.0;
    p.ampAttack = 0.001;
    p.ampDecay = 0.005;
    p.ampSustain = 1.0;
    p.ampRelease = 0.01;
    p.filterAttack = 0.001;
    p.filterDecay = 0.005;
    p.filterSustain = 1.0;
    p.filterRelease = 0.01;
    p.lowPass.cutoffControl = 164.0;
    p.highPass.cutoffControl = 0.0;
    return p;
}

static void testPitchBendAndModWheelPerformance()
{
    P6PatchState patch;
    patch.rawPayload.fill(0);
    patch.rawPayload[0] = 24;
    patch.rawPayload[1] = 24;
    patch.rawPayload[7] = 127;
    patch.rawPayload[17] = 24; // preserve raw, clamp DSP behavior to documented 12
    patch.rawPayload[19] = 164;
    patch.rawPayload[27] = 127;
    patch.rawPayload[31] = 127;
    patch.rawPayload[40] = 127;
    patch.rawPayload[63] = 64; // LFO initial amount ~= 0.251
    populateRawParametersFromPayload(patch);

    P6Engine engine;
    engine.prepare(48000.0);
    engine.loadPatch(patch);
    assert(std::abs(engine.pitchBendRangeSemitones() - 12.0) < 1.0e-12);
    engine.setPitchBend(0.5);
    assert(std::abs(engine.pitchBendSemitones() - 6.0) < 1.0e-12);
    engine.setPitchBend(-2.0); // clamp host input
    assert(std::abs(engine.pitchBendSemitones() + 12.0) < 1.0e-12);

    const double initial = 64.0 / 255.0;
    engine.setModWheel(0.0);
    assert(std::abs(engine.effectiveLfoDepth() - initial) < 1.0e-12);
    engine.setModWheel(0.5);
    assert(std::abs(engine.effectiveLfoDepth() - (initial + 0.5 * (1.0 - initial))) < 1.0e-12);
    engine.setModWheel(1.0);
    assert(std::abs(engine.effectiveLfoDepth() - 1.0) < 1.0e-12);

    P6Voice voice;
    voice.prepare(48000.0, 0x1234u);
    voice.setParams(performanceTestVoiceParams());
    voice.noteOn(60, 1.0);
    voice.setPitchBendSemitones(7.0);
    assert(std::abs(voice.effectiveBasePitchNote() - 67.0) < 1.0e-12);
}

static void testUnisonKeyModesAndRetrigger()
{
    // A hard retrigger resets the ADSR immediately while keeping audio
    // continuous, including a second restart inside the short transition.
    for (int rate : {44100, 48000, 96000}) {
        P6Voice voice;
        voice.prepare(rate, 123, 1);
        auto params = performanceTestVoiceParams();
        params.ampAttack = 0.02;
        params.ampSustain = 1.0;
        params.ampVelocity = false;
        voice.setParams(params);
        VoiceDiagnostics d;
        d.bypassFilters = true;
        voice.setDiagnostics(d);
        voice.noteOn(48);
        for (int i = 0; i < rate/10; ++i) voice.process();
        auto before = voice.process();
        assert(std::abs(before.dry) > 1e-6);
        for (int n : {60, 64}) {
            voice.noteOn(n, 1.0, true, true);
            auto first = voice.process();
            assert(first.dry == before.dry);
            assert(first.ampEnvelope < 0.05);
            before = voice.process();
        }
        for (int i = 0; i < rate/2000; ++i) voice.process();
        auto after = voice.process();
        assert(std::abs(after.dry - after.lowPass * after.ampEnvelope *
                        params.ampEnvAmount * params.voiceGain) < 1e-10);
        voice.noteOn(72, 1.0, true, true);
        voice.process();
        voice.silence();
        assert(voice.process().dry == 0.0);
    }

    const int expected[3] = {60, 72, 72};
    for (std::uint8_t mode = 0; mode < 3; ++mode) {
        P6Engine engine;
        engine.prepare(48000.0);
        engine.setVoiceParams(performanceTestVoiceParams());
        engine.setUnison(true, 0.0, 3);
        engine.setKeyMode(mode);
        engine.noteOn(60, 0.7);
        engine.noteOn(72, 0.9);
        const auto notes = engine.soundingNotes();
        for (int i = 0; i < 3; ++i)
            assert(notes[static_cast<std::size_t>(i)] == expected[mode]);
        if (mode == 2) {
            engine.noteOff(72);
            const auto fallback = engine.soundingNotes();
            for (int i = 0; i < 3; ++i)
                assert(fallback[static_cast<std::size_t>(i)] == 60);
        }
    }

    // Low-retrigger leaves the winning pitch at the low key when a higher key
    // is pressed, but restarts the envelopes from zero. Plain low priority does not.
    auto build = [](std::uint8_t mode) {
        P6Engine e;
        e.prepare(48000.0);
        auto p = performanceTestVoiceParams();
        p.ampAttack = 0.05;
        p.filterAttack = 0.05;
        e.setVoiceParams(p);
        VoiceDiagnostics d;
        d.mix = VoiceDiagnosticMix::Osc1Only;
        d.bypassFilters = true;
        e.setVoiceDiagnostics(d);
        e.setUnison(true, 0.0, 1);
        e.setKeyMode(mode);
        return e;
    };
    auto plain = build(0);
    auto retrig = build(3);
    plain.noteOn(60, 1.0);
    retrig.noteOn(60, 1.0);
    for (int i = 0; i < 12000; ++i) {
        plain.process();
        retrig.process();
    }
    plain.noteOn(72, 1.0);
    retrig.noteOn(72, 1.0);
    assert(plain.soundingNotes()[0] == 60 && retrig.soundingNotes()[0] == 60);
    double plainEnergy = 0.0, retrigEnergy = 0.0;
    for (int i = 0; i < 256; ++i) {
        const auto a = plain.process();
        const auto b = retrig.process();
        plainEnergy += a.left * a.left + a.right * a.right;
        retrigEnergy += b.left * b.left + b.right * b.right;
    }
    assert(retrigEnergy < plainEnergy * 0.15);
}

static void testUnisonNewPhraseReattacksReleaseTail()
{
    for (std::uint8_t mode = 0; mode < 6; ++mode) {
        for (const int gapSamples : {0, 960}) {
            P6Engine e;
            e.prepare(48000.0);
            auto p = performanceTestVoiceParams();
            p.ampAttack = 0.001;
            p.ampSustain = 1.0;
            p.ampRelease = 0.08;
            e.setVoiceParams(p);
            VoiceDiagnostics d;
            d.mix = VoiceDiagnosticMix::Osc1Only;
            d.bypassFilters = true;
            e.setVoiceDiagnostics(d);
            e.setUnison(true, 0.0, 1);
            e.setKeyMode(mode);
            e.noteOn(60, 1.0);
            for (int i = 0; i < 9600; ++i) e.process();
            e.noteOff(60);
            for (int i = 0; i < gapSamples; ++i) e.process();
            e.noteOn(62, 1.0);
            // A first key after all physical keys were released starts a new
            // phrase, even while the old voice's release remains audible.
            for (int i = 0; i < 9600; ++i) e.process();
            double energy = 0.0;
            for (int i = 0; i < 1024; ++i) {
                const auto x = e.process();
                energy += x.left*x.left + x.right*x.right;
            }
            assert(e.activeVoiceCount() == 1);
            assert(e.soundingNotes()[0] == 62);
            assert(energy > 0.01);
        }
    }
}

static void testChordMemoryRuntime()
{
    P6Engine engine;
    engine.prepare(48000.0);
    engine.setVoiceParams(performanceTestVoiceParams());

    // Capture C major as intervals from the lowest held note.
    engine.noteOn(60, 0.8);
    engine.noteOn(64, 0.8);
    engine.noteOn(67, 0.8);
    assert(engine.captureChordMemoryFromHeld());
    assert(engine.chordMode());
    assert(engine.chordMemorySize() == 3);
    assert(engine.chordInterval(0) == 0);
    assert(engine.chordInterval(1) == 4);
    assert(engine.chordInterval(2) == 7);
    engine.allNotesOff();

    engine.setKeyMode(0); // low-note anchor: played key is chord's lowest note
    engine.noteOn(72, 1.0);
    auto notes = engine.soundingNotes();
    const int lowExpected[6] = {72, 76, 79, 72, 76, 79};
    for (std::size_t i = 0; i < notes.size(); ++i)
        assert(notes[i] == lowExpected[i]);
    engine.allNotesOff();

    engine.setKeyMode(1); // high-note anchor: played key is chord's highest note
    engine.noteOn(72, 1.0);
    notes = engine.soundingNotes();
    const int highExpected[6] = {65, 69, 72, 65, 69, 72};
    for (std::size_t i = 0; i < notes.size(); ++i)
        assert(notes[i] == highExpected[i]);
    engine.allNotesOff();
}


static void testLivePatchUpdatePreservesRuntimeChordMemory()
{
    P6PatchState patch;
    patch.rawPayload.fill(0);
    patch.rawPayload[84] = 1; // Unison on
    patch.rawPayload[85] = 6; // chord mode
    patch.rawPayload[86] = 0; // low priority
    patch.rawPayload[19] = 100;
    populateRawParametersFromPayload(patch);

    P6Engine engine;
    engine.prepare(48000.0);
    engine.loadPatch(patch);
    engine.noteOn(60, 0.8);
    engine.noteOn(64, 0.8);
    engine.noteOn(67, 0.8);
    assert(engine.captureChordMemoryFromHeld());
    assert(engine.chordMemorySize() == 3);

    // A host automation/editor refresh must not look like loading a new
    // Prophet program and therefore must not erase runtime chord memory.
    patch.rawPayload[19] = 120;
    populateRawParametersFromPayload(patch);
    engine.updatePatch(patch);
    assert(engine.chordMemorySize() == 3);
    assert(engine.chordInterval(1) == 4);
    assert(engine.chordInterval(2) == 7);

    // A true program load still clears it because chord-memory serialization
    // has not been proven in the hardware payload.
    engine.loadPatch(patch);
    assert(engine.chordMemorySize() == 0);
}

static void testMappedPerformanceModes()
{
    P6PatchState patch;
    patch.rawPayload.fill(0);
    patch.rawPayload[17] = 24;
    patch.rawPayload[84] = 1;
    patch.rawPayload[85] = 6;
    patch.rawPayload[86] = 5;
    populateRawParametersFromPayload(patch);
    const auto mapped = mapPatchToDSP(patch);
    assert(mapped.unison);
    assert(mapped.unisonMode == 6);
    assert(mapped.chordMode);
    assert(mapped.keyMode == 5);
    assert(std::abs(mapped.pitchBendRangeSemitones - 12.0) < 1.0e-12);
}


static void testSwingTiming()
{
    for (auto division : {ClockDivision::EighthSwing, ClockDivision::SixteenthSwing}) {
        const int pair = division == ClockDivision::EighthSwing ? 24 : 12;
        const int late = pair * 2 / 3;
        const double pairQn = pair / 24.0;
        P6Clock clock;
        clock.prepare(48000);
        clock.setDivision(division);
        clock.setRunning(true);
        for (int i = 0; i < 4 * pair * 1000; ++i) {
            const int phase = i % (pair * 1000);
            const bool edge = clock.tick();
            assert(edge == (phase == 0 || phase == late * 1000));
            if (edge) assert(clock.lastIntervalClocks() == unsigned(phase ? pair-late : late));
        }

        // The first note has already sounded when free-running key-on restarts.
        clock.restart(false);
        for (int i = 0; i <= pair * 1000; ++i) {
            const bool edge = clock.tick();
            assert(edge == (i == late * 1000 || i == pair * 1000));
        }

        // Halve the tempo midway through the long interval, then double it
        // halfway through the short one. Neither change should restart a pair.
        clock.restart(true);
        const int delayed = late * 1500;
        const int downbeat = delayed + (pair-late) * 1500;
        for (int i=0; i<=downbeat; ++i) {
            if (i==late*500) clock.setBpm(60);
            if (i==delayed+(pair-late)*1000) clock.setBpm(120);
            assert(clock.tick()==(i==0 || i==delayed || i==downbeat));
        }

        // Exact F8 boundaries, including a stop within the long interval.
        clock.setSyncMode(ClockSyncMode::MidiClock);
        clock.midiStart();
        for (int i = 0; i < 3 * pair; ++i) {
            if (i == 4) {
                clock.midiStop();
                clock.midiTimingClock();
                assert(!clock.tick());
                clock.midiContinue();
            }
            clock.midiTimingClock();
            assert(clock.tick() == (i % pair == 0 || i % pair == late));
            assert(!clock.tick());
        }

        // A seek, negative pre-roll and re-entry at a delayed boundary must
        // select the correct half of the pair, independent of previous ticks.
        const double off = late / 24.0;
        for (double start : {8.0, -2.0, 0.0, 8.0}) {
            assert(std::abs(clock.alignToHostPpq(start + pairQn/2,120,true) - start - off) < 1e-9);
            assert(!clock.tick());
            assert(std::abs(clock.alignToHostPpq(start + off,120,true) - start - off) < 1e-9);
            assert(clock.tick() && clock.lastIntervalClocks() == unsigned(pair-late));
            assert(std::abs(clock.alignToHostPpq(start + off + .01,120,true) - start - pairQn) < 1e-9);
        }

        // Compare both clocks to absolute musical positions at fractional
        // sample tempos, with blocks that straddle the delayed edge.
        for (double rate : {44100.,48000.,96000.})
            for (int block : {32,127,512}) {
                constexpr double bpm = 137.;
                const double samplesPerPulse = rate * 60. / (24. * bpm);
                P6Clock internal, host;
                for (auto* c : {&internal,&host}) {
                    c->prepare(rate);
                    c->setDivision(division);
                    c->setBpm(bpm);
                    c->setRunning(true);
                }
                int count = 0;
                const int end = static_cast<int>(16 * pair * samplesPerPulse);
                for (int i=0; i<end; ++i) {
                    if (i % block == 0)
                        host.alignToHostPpq(i * bpm / (60. * rate),bpm,true);
                    const bool a=internal.tick(), b=host.tick();
                    assert(a==b);
                    if (!a) continue;
                    const int pulse=(count/2)*pair + (count%2 ? late : 0);
                    assert(std::abs(i-std::ceil(pulse*samplesPerPulse-1e-8))<=1.);
                    ++count;
                }
                assert(count==32);
            }
    }
}

static void testSwingPlayers()
{
    P6Engine engine;
    engine.prepare(48000.);
    P6PerformanceScheduler player(engine);
    player.prepare(48000.);
    player.setClockDivision(ClockDivision::SixteenthSwing);
    player.setClockBpm(120.);
    player.setArpBeatSync(true);
    player.setArpeggiatorEnabled(true);
    player.noteOn(60,1.);
    for (int i=0; i<=12000; ++i) {
        (void)player.process();
        assert(player.arpCharacterStep()==(i<8000 ? 0 : i<12000 ? 1 : 2));
    }
    player.setSequenceLength(8);
    player.setSequencePlaying(true);
    for (int i=0; i<=12000; ++i) {
        (void)player.process();
        assert(player.sequenceStep()==(i<8000 ? 1u : i<12000 ? 2u : 3u));
    }
    // Switching players after pulse 3 must retain the MIDI offbeat at pulse 8.
    player.setSequencePlaying(false);
    player.setClockSyncMode(ClockSyncMode::MidiClock);
    player.midiClockStart();
    for(int i=0; i<=12; ++i) {
        if(i==4)player.setSequencePlaying(true);
        player.midiTimingClock();
        (void)player.process();
        if(i>=4)assert(player.sequenceStep()==(i<8 ? 0u : i<12 ? 1u : 2u));
    }
}

static void testClockDivisionAndSampleTiming()
{
    P6Clock clock;
    clock.prepare(48000.0);
    clock.setBpm(120.0);

    struct Case { ClockDivision d; double samples; bool swing; };
    const Case cases[] = {
        {ClockDivision::Half, 48000.0, false},
        {ClockDivision::Quarter, 24000.0, false},
        {ClockDivision::Eighth, 12000.0, false},
        {ClockDivision::EighthDotted, 18000.0, false},
        {ClockDivision::EighthSwing, 12000.0, true},
        {ClockDivision::EighthTriplet, 8000.0, false},
        {ClockDivision::Sixteenth, 6000.0, false},
        {ClockDivision::SixteenthSwing, 6000.0, true},
        {ClockDivision::SixteenthTriplet, 4000.0, false},
        {ClockDivision::ThirtySecond, 3000.0, false},
    };
    for (const auto& c : cases) {
        clock.setDivision(c.d);
        assert(std::abs(clock.nominalStepSamples() - c.samples) < 1.0e-9);
        assert(clockDivisionInfo(c.d).swing == c.swing);
    }

    clock.setDivision(ClockDivision::Sixteenth);
    clock.restart(true);
    clock.setRunning(true, false);
    std::vector<int> boundaries;
    for (int sample = 0; sample <= 18000; ++sample)
        if (clock.tick()) boundaries.push_back(sample);
    assert((boundaries == std::vector<int>{0, 6000, 12000, 18000}));

    // A host PPQ anchor at half-way through a 16th (0.125 QN into a 0.25-QN
    // step) must schedule the next boundary 3000 samples later at 120 BPM.
    clock.setDivision(ClockDivision::Sixteenth);
    clock.alignToHostPpq(4.125, 120.0, true);
    int hostBoundary = -1;
    for (int sample = 0; sample < 6001; ++sample) {
        if (clock.tick()) { hostBoundary = sample; break; }
    }
    assert(hostBoundary == 3000);

    // A fractional overshoot belongs to this sample. A full sample of
    // overshoot belongs to the previous block, including during pre-roll.
    for (double edge : {-2.0, 0.0, 6.0, 1024.0}) {
        constexpr double sampleQn = 1.0 / 24000.0;
        const double current = clock.alignToHostPpq(edge + 0.5 * sampleQn, 120.0, true);
        assert(std::abs(current - edge) < 1.0e-9);
        assert(clock.tick());
        const double next = clock.alignToHostPpq(edge + sampleQn, 120.0, true);
        assert(std::abs(next - (edge + 0.25)) < 1.0e-9);
        assert(!clock.tick());
    }

    // The DAW supplies PPQ only at block boundaries. Fractional sample grid
    // edges must be emitted at the first available sample even when they
    // fall immediately before the next block begins.
    for (double rate : {44100.0, 48000.0, 96000.0})
        for (double tempo : {73.0, 120.0, 187.0})
            for (int block : {32, 64, 127, 512}) {
                P6Clock host;
                host.prepare(rate);
                host.setDivision(ClockDivision::Sixteenth);
                host.setSyncMode(ClockSyncMode::HostPpq);
                const int total = static_cast<int>(rate * 2.0);
                const double stepSamples = rate * 60.0 / tempo * 0.25;
                double ppq = 0.0;
                std::vector<int> edges;
                for (int start = 0; start < total; start += block) {
                    const int n = std::min(block, total - start);
                    host.alignToHostPpq(ppq, tempo, true);
                    for (int i = 0; i < n; ++i)
                        if (host.tick()) edges.push_back(start + i);
                    ppq += n * tempo / (60.0 * rate);
                }
                const int expected = static_cast<int>(std::floor((total - 1) / stepSamples)) + 1;
                assert(static_cast<int>(edges.size()) == expected);
                for (int i = 0; i < expected; ++i)
                    assert(std::abs(edges[static_cast<std::size_t>(i)]
                                    - std::ceil(i * stepSamples - 1.0e-8)) <= 1.0);
            }

    // Tempo automation at host block boundaries must not invent or lose grid
    // edges as the number of samples per sixteenth changes.
    for (double rate : {44100.0, 48000.0, 96000.0})
        for (int block : {32, 64, 128, 512}) {
            P6Clock host;
            host.prepare(rate);
            host.setDivision(ClockDivision::Sixteenth);
            host.setSyncMode(ClockSyncMode::HostPpq);
            double ppq = 0.0;
            int sample = 0, lastGrid = -1;
            std::vector<int> actual, expected;
            for (int chunk = 0; chunk < 240; ++chunk) {
                const double tempos[] = {79.0, 126.0, 201.0};
                const double tempo = tempos[(chunk / 7) % 3];
                host.alignToHostPpq(ppq, tempo, true);
                for (int i = 0; i < block; ++i) {
                    const double position = ppq + i * tempo / (60.0 * rate);
                    const int grid = static_cast<int>(std::floor(position / 0.25 + 1.0e-10));
                    if (grid > lastGrid) { expected.push_back(sample + i); lastGrid = grid; }
                    if (host.tick()) actual.push_back(sample + i);
                }
                sample += block;
                ppq += block * tempo / (60.0 * rate);
            }
            assert(actual.size() == expected.size());
            for (std::size_t i = 0; i < actual.size(); ++i)
                assert(std::abs(actual[i] - expected[i]) <= 1);
        }

    // MIDI Timing Clock is 24 PPQN. A 16th is therefore exactly six F8 pulses.
    clock.setSyncMode(ClockSyncMode::MidiClock);
    clock.setDivision(ClockDivision::Sixteenth);
    assert(clock.midiClocksPerStep() == 6);
    clock.midiStart();
    std::vector<int> midiEdges;
    for (int pulse = 0; pulse < 19; ++pulse) {
        clock.midiTimingClock();
        if (clock.tick()) midiEdges.push_back(pulse);
    }
    assert((midiEdges == std::vector<int>{0, 6, 12, 18}));
    clock.midiStop();
    clock.midiTimingClock();
    assert(!clock.tick());
    clock.midiContinue();
    // Continue preserves pulse phase rather than restarting at pulse zero.
    for (int i = 0; i < 5; ++i) { clock.midiTimingClock(); assert(!clock.tick()); }
    clock.midiTimingClock();
    assert(clock.tick());
}

static std::vector<int> collectArp(P6Arpeggiator& arp, int n)
{
    std::vector<int> out;
    for (int i = 0; i < n; ++i) {
        const auto note = arp.next();
        assert(note.has_value());
        out.push_back(note->note);
    }
    return out;
}

static void testArpeggiatorModesAndHold()
{
    P6Arpeggiator arp;
    arp.noteOn(67, 0.7);
    arp.noteOn(60, 0.6);
    arp.noteOn(64, 0.8);

    arp.setMode(ArpMode::Up);
    assert((collectArp(arp, 4) == std::vector<int>{60, 64, 67, 60}));
    arp.setMode(ArpMode::Down);
    assert((collectArp(arp, 4) == std::vector<int>{67, 64, 60, 67}));
    arp.setMode(ArpMode::UpDown);
    assert((collectArp(arp, 7) == std::vector<int>{60, 64, 67, 64, 60, 64, 67}));
    arp.setMode(ArpMode::Assign);
    assert((collectArp(arp, 4) == std::vector<int>{67, 60, 64, 67}));

    arp.setMode(ArpMode::Up);
    arp.setOctaves(2);
    assert((collectArp(arp, 7) == std::vector<int>{60, 64, 67, 72, 76, 79, 60}));

    // HOLD keeps the latched chord after all physical keys are released, then
    // the next newly played chord replaces it instead of accumulating forever.
    arp.clear();
    arp.setOctaves(1);
    arp.setHold(true);
    arp.noteOn(60, 1.0);
    arp.noteOn(64, 1.0);
    arp.noteOff(60);
    arp.noteOff(64);
    assert((collectArp(arp, 2) == std::vector<int>{60, 64}));
    arp.noteOn(67, 1.0);
    assert(arp.keyCount() == 1);
    assert((collectArp(arp, 2) == std::vector<int>{67, 67}));

    // Prophet-6 Assign behaves as a press-event scratchpad under HOLD, not a
    // mathematical set. Repeated pitches must survive in their entered order.
    arp.clear();
    arp.setHold(true);
    arp.setMode(ArpMode::Assign);
    arp.noteOn(60, 1.0);             // keep C physically held as latch anchor
    arp.noteOn(64, 1.0); arp.noteOff(64);
    arp.noteOn(67, 1.0); arp.noteOff(67);
    arp.noteOn(64, 1.0); arp.noteOff(64);
    assert(arp.assignEventCount() == 4);
    assert((collectArp(arp, 5) == std::vector<int>{60, 64, 67, 64, 60}));
}

static void testSequencerPlayerConservativePlayback()
{
    P6PatchState patch;
    patch.rawPayload.fill(0);
    P6Sequence seq;
    seq.tracks[0][0].noteRaw = 60;
    seq.tracks[0][0].velocityRaw = 100;
    seq.tracks[0][0].velocity = 100;
    seq.tracks[1][0].noteRaw = 64;
    seq.tracks[1][0].velocityRaw = 0x80 | 90;
    seq.tracks[1][0].velocity = 90;
    seq.tracks[1][0].highBitFlag = true;
    seq.tracks[0][2].noteRaw = 67;
    seq.tracks[0][2].velocityRaw = 110;
    seq.tracks[0][2].velocity = 110;
    encodeSequence(patch, seq);
    patch.rawParameters.push_back({169, 2, 2.0f / 63.0f, false}); // length raw => 3 steps
    patch.rawParameters.push_back({170, 1, 1.0f, false});
    patch.rawParameters.push_back({171, 1, 1.0f, false});

    P6SequencerPlayer player;
    player.loadPatch(patch);
    assert(player.length() == 3);
    assert(player.seqModeRaw() == 1);
    assert(player.seqPlayModeRaw() == 1);
    assert(player.hasOpaqueHighBits());

    player.setTransposeKey(72); // +12 from middle-C reference
    const auto a = player.nextStep();
    assert(a.step == 0 && a.count == 2 && a.opaqueHighBitPresent);
    assert(a.notes[0] == 72 && a.notes[1] == 76);
    assert(std::abs(a.velocities[0] - 100.0 / 127.0) < 1e-12);
    const auto b = player.nextStep();
    assert(b.step == 1 && b.count == 0);
    const auto c = player.nextStep();
    assert(c.step == 2 && c.count == 1 && c.notes[0] == 79);
    assert(player.currentStep() == 0);
    player.setTrackMask(2);
    const auto solo = player.nextStep();
    assert(solo.count == 1 && solo.notes[0] == 76 && solo.opaqueHighBitPresent);
    player.setTrackMask(0);
    assert(player.nextStep().count == 0);
    assert(player.nextStep().count == 0);
    player.setTrackMask(63);
    assert(player.nextStep().count == 2);
}

static void testImportedSequencePitch()
{
    P6Sequence seq;
    seq.tracks[0][0] = {188, 0, 0, false};
    seq.tracks[1][0] = {255, 255, 127, true};
    seq.tracks[2][0] = {108, 96, 96, false};
    assert(seq.tracks[0][0].editorPitch() == 60);
    assert(seq.tracks[1][0].editorPitch() == 60);
    assert(SequenceCell{}.editorPitch() == 60);
    P6PatchState patch;
    encodeSequence(patch, seq);
    P6SequencerPlayer player;
    player.loadPatch(patch);
    const auto step = player.nextStep();
    assert(step.count == 1 && step.notes[0] == 108);
    const auto original = patch.rawPayload;
    encodeSequence(patch, decodeSequence(patch));
    assert(patch.rawPayload == original);
}

static void testOwnedGeneratedNotesDoNotKillLiveNotes()
{
    P6Engine engine;
    engine.prepare(48000.0);
    auto p = performanceTestVoiceParams();
    p.ampAttack = 0.001;
    p.ampRelease = 0.002;
    engine.setVoiceParams(p);

    constexpr std::uint32_t seqOwner = 0x53455131u;
    engine.noteOnOwned(60, 1.0, 0);
    engine.noteOnOwned(60, 0.8, seqOwner);
    assert(engine.activeVoiceCount() >= 2);
    engine.noteOffOwned(60, seqOwner);
    for (int i = 0; i < 1000; ++i) engine.process();

    // One C must still be sustained by the live owner. Releasing the keyboard
    // owner then lets the last C decay fully.
    bool hasC = false;
    for (int n : engine.soundingNotes()) hasC = hasC || n == 60;
    assert(hasC);
    engine.noteOffOwned(60, 0);
    for (int i = 0; i < 5000; ++i) engine.process();
    assert(engine.activeVoiceCount() == 0);
}


static void testPerformanceSchedulerTimingAndPriority()
{
    P6Engine engine;
    engine.prepare(48000.0);
    auto params = performanceTestVoiceParams();
    params.ampAttack = 0.0001;
    params.ampRelease = 0.0001;
    engine.setVoiceParams(params);

    P6PerformanceScheduler scheduler(engine);
    scheduler.prepare(48000.0);
    scheduler.setClockBpm(120.0);
    scheduler.setClockDivision(ClockDivision::Sixteenth);
    scheduler.setArpBeatSync(true);
    scheduler.setArpeggiatorEnabled(true);
    scheduler.setArpMode(ArpMode::Up);
    scheduler.noteOn(67, 1.0);
    scheduler.noteOn(60, 1.0);
    scheduler.noteOn(64, 1.0);

    // Beat Sync waits for the grid. First process sample is the aligned edge.
    (void)scheduler.process();
    for (int i = 0; i < 100; ++i) (void)scheduler.process();
    auto notes = engine.soundingNotes();
    assert(std::find(notes.begin(), notes.end(), 60) != notes.end());

    // 6000 samples per 16th at 120 BPM. At the next edge Up advances to E.
    for (int i = 101; i <= 6100; ++i) (void)scheduler.process();
    notes = engine.soundingNotes();
    assert(std::find(notes.begin(), notes.end(), 64) != notes.end());

    // Starting the sequencer suppresses arp generation but does not erase its
    // latch; stopping can return to the same arp later.
    scheduler.setSequencePlaying(true);
    assert(scheduler.sequencePlaying());
    assert(scheduler.arpeggiatorEnabled());
    scheduler.setSequencePlaying(false);
    assert(!scheduler.sequencePlaying());
}


static void testSequenceRestPreservesLiveUnison()
{
    P6Engine e;
    e.prepare(48000);
    auto p = performanceTestVoiceParams();
    p.ampAttack = p.ampRelease = 0.0001;
    p.ampSustain = 1.0;
    e.setVoiceParams(p);
    e.setUnison(true, 0, 1);
    P6PerformanceScheduler s(e);
    s.prepare(48000);
    P6PatchState patch;
    P6Sequence pattern{};
    auto& cell = pattern.tracks[0][0];
    cell.noteRaw = 60;
    cell.velocityRaw = cell.velocity = 100;
    encodeSequence(patch, pattern);
    s.updateSequence(patch);
    s.setSequenceLength(2);
    s.setClockBpm(120);
    s.setClockDivision(ClockDivision::Sixteenth);
    s.noteOn(60);
    s.setSequencePlaying(true);
    for (int i=0; i<7000; ++i) (void)s.process();
    assert(s.sequenceStep() == 0); // Playing the rest on step two.
    double energy = 0;
    for (int i=0; i<1024; ++i) {
        const auto x = s.process();
        energy += x.left*x.left + x.right*x.right;
    }
    assert(energy > 1.e-8);
    s.noteOff(60);
    for (int i=0; i<512; ++i) (void)s.process();
    assert(e.activeVoiceCount() == 0);
}

static void testSharedPitch(bool unison, bool pedal, bool keyboardFirst, int priority)
{
    P6Engine e;
    e.prepare(48000);
    auto p = performanceTestVoiceParams();
    p.ampAttack = p.ampRelease = 0.0001;
    e.setVoiceParams(p);
    e.setUnison(unison, 0, 1);
    e.setKeyMode(priority);
    auto settle = [&] { for (int i=0; i<512; ++i) (void)e.process(); };
    e.setSustainPedal(pedal);
    e.noteOn(60, .8);
    e.noteOnOwned(60, .5, 42);
    settle();
    if (keyboardFirst) e.noteOff(60);
    else e.noteOffOwned(60, 42);
    settle();
    assert(e.activeVoiceCount() >= 1);
    if (keyboardFirst) e.noteOffOwned(60, 42);
    else e.noteOff(60);
    // A duplicate generated release must not cancel the keyboard pedal.
    e.noteOffOwned(60, 42);
    settle();
    assert(e.activeVoiceCount() == (pedal ? 1u : 0u));
    assert(e.sustainedVoiceCount() == (pedal ? 1u : 0u));
    e.setSustainPedal(false);
    settle();
    assert(e.activeVoiceCount() == 0);
}

static void testPedalDuringArpRouting(bool unison)
{
    P6Engine e;
    e.prepare(48000);
    auto p = performanceTestVoiceParams();
    p.ampRelease = 0.0001;
    e.setVoiceParams(p);
    e.setUnison(unison, 0, 1);
    P6PerformanceScheduler s(e);
    s.prepare(48000);
    s.setSustainPedal(true);
    s.noteOn(60);
    s.setArpeggiatorEnabled(true);
    s.noteOff(60);
    for (int i=0; i<512; ++i) (void)s.process();
    assert(e.sustainPedal());
    assert(e.sustainedVoiceCount() == 0);
    assert(e.activeVoiceCount() == 0);
}

static void testPedalFallbackAndCapture()
{
    P6Engine e;
    e.prepare(48000);
    auto p = performanceTestVoiceParams();
    p.ampRelease = 0.0001;
    e.setVoiceParams(p);
    e.setUnison(true, 0, 1);
    e.setKeyMode(2);
    e.setSustainPedal(true);
    e.noteOn(60);
    e.noteOnOwned(67, .8, 42);
    e.noteOff(60);
    assert(e.soundingNotes()[0] == 67);
    e.noteOffOwned(67, 42);
    assert(e.soundingNotes()[0] == 60);
    assert(!e.captureChordMemoryFromHeld());
    e.setSustainPedal(false);
    for (int i=0; i<512; ++i) (void)e.process();
    assert(e.activeVoiceCount() == 0);

    e.noteOnOwned(51, .8, 42);
    assert(!e.captureChordMemoryFromHeld());
    e.noteOn(60);
    e.noteOn(67);
    assert(e.captureChordMemoryFromHeld());
    assert(e.chordMemorySize() == 2 && e.chordInterval(1) == 7);
    e.midiAllSoundOff();
    assert(e.activeVoiceCount() == 0);
}

static void testArpHarmony()
{
    using Q = ChordQuality;
    struct Example { Q quality; std::vector<int> notes; };
    const Example examples[] = {
        {Q::Major,{0,4,7}}, {Q::Minor,{0,3,7}}, {Q::Diminished,{0,3,6}},
        {Q::Augmented,{0,4,8}}, {Q::Sus2,{0,2,7}}, {Q::Sus4,{0,5,7}},
        {Q::Dominant7,{0,4,7,10}}, {Q::Major7,{0,4,7,11}},
        {Q::Minor7,{0,3,7,10}}, {Q::HalfDiminished7,{0,3,6,10}},
        {Q::Diminished7,{0,3,6,9}}, {Q::MinorMajor7,{0,3,7,11}},
        {Q::Major6,{0,4,7,9}}, {Q::Minor6,{0,3,7,9}}
    };
    // Build the inverse lookup independently by transposing the examples.
    std::vector<std::vector<ChordMatch>> expected(4096);
    for (const auto& example : examples) {
        for (int root=0; root<12; ++root) {
            unsigned bits = 0;
            for (int interval : example.notes) bits |= 1u << ((root+interval)%12);
            expected[bits].push_back({root, example.quality});
            for (std::size_t inversion=0; inversion<example.notes.size(); ++inversion) {
                P6Arpeggiator arp;
                for (std::size_t i=0; i<example.notes.size(); ++i)
                    arp.noteOn(48+root+example.notes[i]+(i<inversion ? 12 : 0), .8);
                arp.noteOn(84+root, .6); // doubled root
                arp.setOctaves(3);
                const auto chord = arp.analyzeChord();
                assert(chord.bass == 48+root+example.notes[inversion]);
                bool found = false;
                for (std::size_t i=0; i<chord.count; ++i)
                    found |= chord.matches[i].root == root && chord.matches[i].quality == example.quality;
                assert(found);
            }
        }
    }
    for (unsigned bits=0; bits<expected.size(); ++bits) {
        P6Arpeggiator input;
        for (int pc=0; pc<12; ++pc)
            if (bits & (1u << pc)) input.noteOn(60+pc, 1);
        const auto result = input.analyzeChord();
        assert(result.count == expected[bits].size());
        for (const auto& match : expected[bits]) {
            assert(std::any_of(result.matches.begin(), result.matches.begin()+result.count,
                [&](const auto& m) { return m.root == match.root && m.quality == match.quality; }));
        }
    }
    P6Arpeggiator arp;
    assert(arp.analyzeChord().bass == -1);
    arp.setHold(true);
    arp.noteOn(60,1);
    arp.noteOn(64,1);
    assert(arp.analyzeChord().count == 0);
    arp.noteOn(67,1);
    arp.noteOn(69,1);
    for (int note : {60,64,67,69}) arp.noteOff(note);
    assert(arp.next()->note == 60);
    const auto ambiguous = arp.analyzeChord();
    assert(ambiguous.count == 2);
    assert(ambiguous.matches[0].root == 0 && ambiguous.matches[0].quality == Q::Major6);
    assert(ambiguous.matches[1].root == 9 && ambiguous.matches[1].quality == Q::Minor7);
    assert(arp.next()->note == 64);
    arp.noteOn(61,1);
    assert(arp.analyzeChord().count == 0);
    arp.noteOff(61);
    arp.setHold(false);
    assert(arp.analyzeChord().bass == -1);
}

enum class Handoff { Unlatch, ReturnToArp, HeldChord, Internal, Midi, Host };

static void testArpTransportHandoff(Handoff scenario)
{
    P6Engine engine;
    engine.prepare(48000.0);
    auto params = performanceTestVoiceParams();
    params.ampAttack = params.ampRelease = 0.0001;
    engine.setVoiceParams(params);
    P6PerformanceScheduler s(engine);
    s.prepare(48000.0);
    s.setClockBpm(120);
    s.setClockDivision(ClockDivision::Sixteenth);
    const auto render = [&](int frames) {
        while (frames-- > 0) (void)s.process();
    };

    if (scenario == Handoff::Unlatch) {
        // No more F8 pulses arrive after the player turns HOLD off.
        s.setClockSyncMode(ClockSyncMode::MidiClock);
        s.setArpBeatSync(true);
        s.setArpHold(true);
        s.setArpeggiatorEnabled(true);
        s.noteOn(60);
        s.midiClockStart();
        s.midiTimingClock();
        render(256);
        s.noteOff(60);
        assert(engine.activeVoiceCount() == 1);
        s.setArpHold(false);
        render(512);
        assert(engine.activeVoiceCount() == 0);
    } else if (scenario == Handoff::ReturnToArp) {
        // A live note played over SEQ must not survive the return to ARP.
        s.setArpeggiatorEnabled(true);
        s.setSequencePlaying(true);
        s.noteOn(64);
        render(256);
        s.setSequencePlaying(false);
        render(256);
        s.noteOff(64);
        render(512);
        assert(engine.activeVoiceCount() == 0);
    } else if (scenario == Handoff::HeldChord) {
        // A held chord becomes playable directly while SEQ takes priority.
        s.setArpeggiatorEnabled(true);
        s.noteOn(60);
        s.noteOn(67);
        s.setSequencePlaying(true);
        render(512);
        assert(engine.activeVoiceCount() == 2);
        s.noteOff(60);
        s.noteOff(67);
        render(512);
        assert(engine.activeVoiceCount() == 0);
    } else {
        // Toggling the dormant arp must leave live keys and SEQ timing alone.
        const bool midi = scenario == Handoff::Midi;
        if (midi) s.setClockSyncMode(ClockSyncMode::MidiClock);
        s.setSequenceLength(16);
        s.setSequencePlaying(true);
        if (scenario == Handoff::Host) s.alignToHostPpq(8.0, 120.0, true);
        s.noteOn(65);
        if (midi) {
            s.midiClockStart();
            for (int i = 0; i < 3; ++i) { s.midiTimingClock(); render(1); }
        }
        render(3000);
        assert(s.sequenceStep() == 1);
        s.setArpeggiatorEnabled(true);
        render(256);
        assert(engine.activeVoiceCount() == 1);
        s.setArpeggiatorEnabled(false);
        if (midi) {
            for (int i = 0; i < 3; ++i) { s.midiTimingClock(); render(1); }
            assert(s.sequenceStep() == 1);
            s.midiTimingClock();
        } else {
            render(2744);
            assert(s.sequenceStep() == 1);
        }
        render(1);
        assert(s.sequenceStep() == 2);
        s.noteOff(65);
        render(512);
        assert(engine.activeVoiceCount() == 0);
    }
}

static void testSchedulerMidiClockGlobalPolicies()
{
    auto configure = []() {
        P6Engine e;
        e.prepare(48000.0);
        auto p = performanceTestVoiceParams();
        p.ampAttack = 0.0001;
        p.ampRelease = 0.0001;
        e.setVoiceParams(p);
        return e;
    };

    // Prophet MIDI Clock "In": timing clocks alone do not run the arp until
    // Start/Continue has enabled transport.
    auto engine = configure();
    P6PerformanceScheduler s(engine);
    s.prepare(48000.0);
    s.setClockSyncMode(ClockSyncMode::MidiClock);
    s.setMidiStartStopEnabled(true);
    s.setArpeggiatorEnabled(true);
    s.noteOn(60, 1.0);
    assert(engine.activeVoiceCount() == 0);
    s.midiTimingClock();
    (void)s.process();
    assert(engine.activeVoiceCount() == 0);
    s.midiClockStart();
    s.midiTimingClock();
    (void)s.process();
    assert(engine.activeVoiceCount() != 0);
    s.setArpBeatSync(true);
    s.midiClockStop();
    s.noteOff(60);
    for (int i = 0; i < 48000; ++i)
        (void)s.process();
    assert(engine.activeVoiceCount() == 0);

    // Stop silences generated notes without erasing the HOLD latch.
    auto engineHold = configure();
    P6PerformanceScheduler held(engineHold);
    held.prepare(48000.0);
    held.setClockSyncMode(ClockSyncMode::MidiClock);
    held.setMidiStartStopEnabled(true);
    held.setArpBeatSync(true);
    held.setArpHold(true);
    held.setArpeggiatorEnabled(true);
    held.noteOn(64, 1.0);
    held.midiClockStart();
    held.midiTimingClock();
    (void)held.process();
    held.midiClockStop();
    held.noteOff(64);
    for (int i = 0; i < 48000; ++i)
        (void)held.process();
    assert(engineHold.activeVoiceCount() == 0);
    assert(!held.arpeggiator().empty());
    held.midiClockContinue();
    for (int i = 0; i < 6; ++i) {
        held.midiTimingClock();
        (void)held.process();
    }
    assert(engineHold.activeVoiceCount() != 0);

    // "In, No Start/Stop": F8 is sufficient; FA/FC are intentionally ignored.
    auto engine2 = configure();
    P6PerformanceScheduler s2(engine2);
    s2.prepare(48000.0);
    s2.setClockSyncMode(ClockSyncMode::MidiClock);
    s2.setMidiStartStopEnabled(false);
    s2.setArpeggiatorEnabled(true);
    s2.noteOn(60, 1.0);
    assert(engine2.activeVoiceCount() == 0);
    s2.midiTimingClock();
    (void)s2.process();
    assert(engine2.activeVoiceCount() != 0);
    s2.midiClockStop(); // ignored under no-start/stop policy
    for (int i = 0; i < 6; ++i) {
        s2.midiTimingClock();
        (void)s2.process();
    }
    assert(s2.clock().running());
}

static void testArpGridAndLastKeyRelease()
{
    P6Arpeggiator arp;
    arp.noteOn(60, 1.0);
    assert(arp.next()->note == 60);
    arp.noteOn(64, 1.0);
    arp.setMode(ArpMode::Up);       // an unrelated patch update is a no-op
    arp.setOctaves(1);
    assert(arp.next()->note == 64);

    P6Engine engine;
    engine.prepare(48000.0);
    auto params = performanceTestVoiceParams();
    params.ampRelease = 0.0001;
    engine.setVoiceParams(params);
    P6PerformanceScheduler scheduler(engine);
    scheduler.prepare(48000.0);
    scheduler.setClockSyncMode(ClockSyncMode::MidiClock);
    scheduler.setArpBeatSync(false);
    scheduler.setArpeggiatorEnabled(true);
    scheduler.midiClockStart();
    for (int pulse = 0; pulse < 3; ++pulse) {
        scheduler.midiTimingClock();
        (void)scheduler.process();
    }
    scheduler.noteOn(60, 1.0);
    assert(scheduler.clock().stepIndex() == 1);
    for (int pulse = 3; pulse < 6; ++pulse) {
        scheduler.midiTimingClock();
        (void)scheduler.process();
    }
    scheduler.midiTimingClock();
    (void)scheduler.process();
    assert(scheduler.clock().stepIndex() == 2);

    scheduler.setArpBeatSync(true);
    scheduler.noteOff(60);
    for (int i = 0; i < 100; ++i) (void)scheduler.process();
    assert(engine.activeVoiceCount() == 0);
}


static void testNrpnSelectionIncrementAndMidiRouter()
{
    NrpnDecoder decoder;
    assert(!decoder.selectedParameter());
    assert(!decoder.processCC(99, 0));
    assert(!decoder.processCC(98, 45));
    assert(decoder.selectedParameter() && *decoder.selectedParameter() == 45);
    // RPN/NRPN reset is the documented 127/127 pair, not either CC alone.
    assert(!decoder.processCC(100, 127));
    assert(decoder.selectedParameter() && *decoder.selectedParameter() == 45);
    assert(!decoder.processCC(101, 127));
    assert(decoder.selectedParameter() && *decoder.selectedParameter() == 45);
    assert(!decoder.processCC(100, 127));
    assert(!decoder.selectedParameter());

    P6PatchState patch;
    patch.rawPayload.fill(0);
    populateRawParametersFromPayload(patch);

    P6Engine engine;
    engine.prepare(48000.0);
    P6PerformanceScheduler scheduler(engine);
    scheduler.prepare(48000.0);
    scheduler.loadPatch(patch);
    P6MidiRouter router;

    const std::array<std::uint8_t, 3> pMsb {0xB0, 99, 0};
    const std::array<std::uint8_t, 3> pLsb {0xB0, 98, 45};
    const std::array<std::uint8_t, 3> vMsb {0xB0, 6, 1};
    const std::array<std::uint8_t, 3> vLsb {0xB0, 38, 10};
    assert(router.process(pMsb, patch, scheduler).consumed);
    assert(router.process(pLsb, patch, scheduler).consumed);
    assert(router.process(vMsb, patch, scheduler).consumed);
    const auto update = router.process(vLsb, patch, scheduler);
    assert(update.patchChanged && update.nrpnUpdate);
    assert(update.nrpnUpdate->parameter == 45);
    assert(update.nrpnUpdate->value == 138);
    assert(patch.rawPayload[19] == 138);

    // Prophet-6 Appendix C explicitly accepts NRPN Data Increment/Decrement.
    const std::array<std::uint8_t, 3> inc {0xB0, 96, 0};
    const auto incResult = router.process(inc, patch, scheduler);
    assert(incResult.patchChanged && incResult.nrpnUpdate->value == 139);
    assert(patch.rawPayload[19] == 139);
    const std::array<std::uint8_t, 3> dec {0xB0, 97, 0};
    const auto decResult = router.process(dec, patch, scheduler);
    assert(decResult.patchChanged && decResult.nrpnUpdate->value == 138);
    assert(patch.rawPayload[19] == 138);

    // Ordinary performance MIDI also uses the same JUCE-independent router.
    const std::array<std::uint8_t, 3> wheel {0xB0, 1, 127};
    router.process(wheel, patch, scheduler);
    assert(std::abs(engine.modWheel() - 1.0) < 1e-12);
    const std::array<std::uint8_t, 3> bendUp {0xE0, 0x7f, 0x7f};
    router.process(bendUp, patch, scheduler);
    assert(engine.pitchBendSemitones() >= 0.0);

    // Control NRPN 1088 is documented as Seq Play/Stop and must remain
    // runtime-only: it changes the scheduler without inventing a program byte.
    const std::array<std::uint8_t, 3> seqParamMsb {0xB0, 99, 8};
    const std::array<std::uint8_t, 3> seqParamLsb {0xB0, 98, 64};
    const std::array<std::uint8_t, 3> seqValueMsb {0xB0, 6, 0};
    const std::array<std::uint8_t, 3> seqValueOn  {0xB0, 38, 1};
    router.process(seqParamMsb, patch, scheduler);
    router.process(seqParamLsb, patch, scheduler);
    router.process(seqValueMsb, patch, scheduler);
    const auto seqOn = router.process(seqValueOn, patch, scheduler);
    assert(seqOn.sequencePlay && *seqOn.sequencePlay);
    assert(scheduler.sequencePlaying());
    assert(std::none_of(patch.rawParameters.begin(), patch.rawParameters.end(),
        [](const RawParameter& p) { return p.id == 1088; }));
    const auto seqOff = router.process(dec, patch, scheduler);
    assert(seqOff.sequencePlay && !*seqOff.sequencePlay);
    assert(!scheduler.sequencePlaying());

    const auto rawCountBeforeUnknown = patch.rawParameters.size();
    const std::array<std::uint8_t, 3> unknownParamMsb {0xB0, 99, 15};
    const std::array<std::uint8_t, 3> unknownParamLsb {0xB0, 98, 0};
    router.process(unknownParamMsb, patch, scheduler);
    router.process(unknownParamLsb, patch, scheduler);
    router.process(vMsb, patch, scheduler);
    const auto unknown = router.process(vLsb, patch, scheduler);
    assert(unknown.consumed && !unknown.patchChanged && !unknown.nrpnUpdate);
    assert(patch.rawParameters.size() == rawCountBeforeUnknown);

    const std::array<std::uint8_t, 4> sysexPrefix {0xF0, 0x01, 0x2d, 0x03};
    const auto sysex = router.process(sysexPrefix, patch, scheduler);
    assert(sysex.consumed && sysex.sysexDeferred && !sysex.patchChanged);
}

static void testSequencerLivePatchRefreshPreservesTransport()
{
    P6PatchState patch;
    patch.rawPayload.fill(0);
    populateRawParametersFromPayload(patch);
    applyRawNrpn(patch, {169, 1}); // two steps
    applyRawNrpn(patch, {256, 60});
    applyRawNrpn(patch, {320, 100});
    applyRawNrpn(patch, {257, 62});
    applyRawNrpn(patch, {321, 100});

    P6SequencerPlayer player;
    player.loadPatch(patch);
    player.setTransposeSemitones(2);
    const auto first = player.nextStep();
    assert(first.count == 1 && first.notes[0] == 62);
    assert(player.currentStep() == 1);

    // A live NRPN edit to step 2 must become audible without resetting the
    // current sequencer step or its performance transpose.
    applyRawNrpn(patch, {257, 67});
    player.updatePatch(patch);
    assert(player.currentStep() == 1);
    assert(player.transposeSemitones() == 2);
    const auto second = player.nextStep();
    assert(second.count == 1 && second.notes[0] == 69);
}

static void testMappedClockArpAndSequenceControls()
{
    P6PatchState patch;
    patch.rawPayload.fill(0);
    patch.rawParameters = {
        {160, 1, 1.0f, true},
        {161, 4, 1.0f, true},
        {162, 2, 1.0f, true},
        {163, 8, 0.8f, true},
        {167, 137, 0.5f, true},
        {168, 1, 1.0f, false},
        {169, 15, 15.0f / 63.0f, false},
        {170, 1, 1.0f, false},
        {171, 1, 1.0f, false},
    };
    const auto mapped = mapPatchToDSP(patch);
    assert(mapped.arpOn);
    assert(mapped.arpMode == 4);
    assert(mapped.arpRange == 2);
    assert(mapped.clockDivision == 8);
    assert(std::abs(mapped.clockBpm - 137.0) < 1e-12);
    assert(mapped.seqOn);
    assert(mapped.seqLengthRaw == 15);
    assert(mapped.seqModeRaw == 1);
    assert(mapped.seqPlayModeRaw == 1);
}

static void testHardSyncTruncatedRampRemainsBounded()
{
    // At these phases a reset intersects an almost vertical pulse edge. A
    // discarded closing BLAMP previously produced peaks above 50,000.
    for (double rate : {44100.0, 48000.0, 96000.0})
        for (double width : {0.04, 0.5, 0.96})
            for (double frequency : {110.0, 8000.0})
                for (double ratio : {0.5, 1.0}) {
                    PolyBLEPOscillator slave;
                    slave.prepare(rate);
                    slave.setFrequency(frequency);
                    slave.setShape(1.0);
                    slave.setPulseWidth(width);
                    slave.reset(0.25);
                    double masterPhase = 0.0;
                    const double step = frequency * ratio / rate;
                    for (int i = 0; i < static_cast<int>(rate * 1.5); ++i) {
                        std::optional<double> sync;
                        if (masterPhase + step >= 1.0)
                            sync = (1.0 - masterPhase) / step;
                        masterPhase += step;
                        masterPhase -= std::floor(masterPhase);
                        const double sample = slave.process(sync);
                        assert(std::isfinite(sample));
                        assert(std::abs(sample) < 10.0);
                    }
                }
}

static void testPulseEdgeAcrossSampleBoundary()
{
    constexpr int rate = 384000;
    constexpr int period = 2400; // 11 cycles at 1760 Hz.
    for (double phase : {0.0, 0.12345}) {
        p6::PolyBLEPOscillator osc;
        osc.prepare(rate);
        osc.reset(phase);
        osc.setShape(1.0);
        osc.setFrequency(1760.0);
        for (int i = 0; i < rate; ++i)
            osc.process();
        double sinSum = 0.0, cosSum = 0.0;
        for (int i = 0; i < period; ++i) {
            const double sample = osc.process();
            // 480 Hz is not a harmonic; the broken edge generated a line here.
            const double angle = 6.283185307179586 * 3 * i / period;
            sinSum += sample * std::sin(angle);
            cosSum += sample * std::cos(angle);
        }
        assert(2.0 * std::hypot(sinSum, cosSum) / period < 0.0005);
    }
}

static void testGlobalDistortionAlias()
{
    constexpr int rate = 48000;
    constexpr double tau = 6.283185307179586;
    p6::P6Engine engine;
    engine.prepare(rate);
    engine.setDistortion(1.0);
    double input = 0.0;
    engine.setCharacterInsert(&input, [](void* context, p6::StereoSample) noexcept {
        const double sample = *static_cast<double*>(context);
        return p6::StereoSample{sample, sample};
    }, true);
    double aliasSin = 0.0, aliasCos = 0.0, toneSin = 0.0, toneCos = 0.0;
    for (int i = 0; i < 2 * rate; ++i) {
        const double t = tau * i / rate;
        input = 0.25 * std::sin(7001 * t);
        const double output = engine.process().left;
        if (i >= rate) {
            aliasSin += output * std::sin(12995 * t);
            aliasCos += output * std::cos(12995 * t);
            toneSin += output * std::sin(7001 * t);
            toneCos += output * std::cos(7001 * t);
        }
    }
    const double tone = std::hypot(toneSin, toneCos);
    assert(tone > 0.1 * rate);
    assert(std::hypot(aliasSin, aliasCos) < 0.025 * tone);
}

static void testAnalogBehavior()
{
    using Model = p6::P6Engine::Behavior;
    for (int rate : {44100,48000,96000}) {
        Model model;
        model.prepare(rate);
        assert(!model.active());
        Model::Settings settings{1,0,1,1,.5f,0};
        model.set(settings);
        std::array<double,6> load{};
        for (int i=0;i<rate/2;++i) model.advance(load);
        load.fill(1);
        for (int i=0;i<rate*8/100;++i) model.advance(load);
        const auto peak=model.offsets(0);
        assert(std::abs(peak.centsA + 3.*model.supplyDrop()) < 1.e-9);
        assert(std::abs(peak.centsA+4.5*(1-std::exp(-1.)))<.001);
        assert(peak.centsA==peak.centsB && peak.cutoffSemitones<0 && peak.drive>1);
        load.fill(0);
        for (int i=0;i<rate/2;++i) model.advance(load);
        assert(std::abs(model.offsets(0).centsA/peak.centsA-std::exp(-1.))<.001);

        // An existing note reacts to new voices only when coupled.
        for (float coupling : {0.f,1.f}) {
            model.prepare(rate);
            settings[Model::Coupling]=coupling;
            model.set(settings);
            load.fill(0);
            load[0]=1;
            for (int i=0;i<rate;++i) model.advance(load);
            const auto solo=model.offsets(0);
            load.fill(1);
            for (int i=0;i<rate;++i) model.advance(load);
            const double change=model.offsets(0).centsA-solo.centsA;
            if (coupling==0) assert(std::abs(change)<.001);
            else assert(change < -2.49);
        }
        settings[Model::Enabled]=0;
        model.set(settings);
        for (int i=0;i<rate/4 && model.active();++i) model.advance(load);
        assert(!model.active() && model.offsets(0).drive==1.);
    }
    // Thermal targets are tied to elapsed time, not to the host rate.
    double reference = 0;
    for (int rate : {44100,48000,96000}) {
        Model drift;
        drift.prepare(rate);
        drift.set({1,1,0,0,.5f,0});
        for (int n=0;n<5*rate;++n) drift.advance({});
        const auto d = drift.offsets(0);
        assert(std::abs(d.centsA) <= 4 && std::abs(d.centsA-d.centsB) > .01);
        assert(drift.supplyDrop() == 0.);
        if (rate == 44100) reference = d.centsA;
        else assert(std::abs(d.centsA-reference) < .001);
    }

    // Isolate Warmth at zero resonance. A level change alone is insufficient.
    for (int os : {1,2,4,8}) {
        P6Voice dry, warm;
        VoiceParams params;
        params.lowPass.cutoffControl = 90;
        params.lowPass.resonance = 0.;
        for (auto* voice : {&dry,&warm}) {
            voice->prepare(48000.,123u,os);
            voice->setParams(params);
            voice->noteOn(48,1.);
        }
        Model model;
        model.prepare(48000.);
        model.set({1,0,0,0,.5f,1});
        double xx=0., yy=0., xy=0.;
        for (int n=0;n<12000;++n) {
            model.advance({});
            warm.setAnalogOffsets(model.offsets(0));
            const double x=dry.process().dry, y=warm.process().dry;
            if (n<6000) continue;
            xx+=x*x; yy+=y*y; xy+=x*y;
        }
        assert(xx>0. && yy>.7*xx && yy<1.3*xx);
        assert(yy-xy*xy/xx > .0001*xx);
    }
}

static void testModulatedVcaEnd()
{
    for (double rate : {44100., 48000., 96000.}) {
        for (int factor : {1, 2, 4, 8}) {
            for (bool pressure : {false, true}) {
                VoiceParams p;
                p.ampRelease = 0.;
                p.lfo.amp = !pressure;
                p.aftertouch.amp = pressure;
                p.aftertouch.amount = 1.;
                P6Voice v;
                v.prepare(rate, 123, factor);
                v.setParams(p);
                v.noteOn(48);
                auto tick = [&] { return v.process(.75, .75).dry; };
                for (int i=0; i<1703; ++i) tick();
                v.noteOff();
                double last = 0.;
                for (int i=0; i<1000 && v.active(); ++i) last = tick();
                assert(!v.active());
                if (factor == 1) {
                    assert(std::abs(last) > 1.e-6);
                    assert(tick() == last);
                    assert(std::abs(tick()) < std::abs(last));
                }
                for (int i=0; i<256; ++i) assert(std::isfinite(tick()));
                assert(tick() == 0.);
                v.noteOn(50);
                for (int i=0; i<700; ++i) tick();
                v.noteOff();
                for (int i=0; i<1000 && v.active(); ++i) tick();
                v.silence();
                if (factor == 1) assert(tick() == 0.);
            }
        }
    }
}

static void testModulatedOpeningAndPan()
{
    for (int rate : {44100, 48000, 96000}) for (int os : {1, 2, 4, 8}) {
        for (bool pressure : {true, false}) {
            VoiceParams p;
            p.ampEnvAmount = 0.;
            p.lfo.amp = !pressure;
            p.aftertouch.amp = pressure;
            p.aftertouch.amount = 1.;
            P6Voice voice;
            voice.prepare(rate, 123, os);
            voice.setParams(p);
            for (int i=0; i<1733; ++i) voice.process(.75, .75);
            voice.noteOn(48);
            const auto first = voice.process(.75, .75).dry;
            // At higher rates the first output includes later internal steps via the FIR.
            assert(os == 1 ? first == 0. : std::abs(first) < 1.e-4);
            double peak=0.;
            for (int i=0; i<256; ++i)
                peak=std::max(peak,std::abs(voice.process(.75,.75).dry));
            assert(peak > .001);
        }
        for (int count : {1, 6}) {
            P6Engine a,b;
            for (auto* engine : {&a,&b}) {
                engine->prepare(rate,os);
                VoiceParams p;
                p.ampSustain=1.;
                p.ampAttack=.001;
                engine->setVoiceParams(p);
                for (int j=0;j<count;++j) engine->noteOn(48+3*j,1.);
            }
            for (int i=0;i<rate/10;++i) { a.process(); b.process(); }
            a.setPanSpread(1.);
            double peak=0.;
            for (int i=0;i<rate/40;++i) {
                if (i%16==0) a.setPanSpread(1.);
                const auto x=a.process(), y=b.process();
                const double delta=std::max(std::abs(x.left-y.left),std::abs(x.right-y.right));
                if (i==0) assert(delta<.02);
                if (i>rate/100) peak=std::max(peak,delta);
            }
            assert(peak>.1);
        }
    }
}

int main()
{
    testModulatedOpeningAndPan();
    testModulatedVcaEnd();
    {
        for(int i=0;i<=5000;++i) {
            double x=i*.001, y=p6::sonicMixer(x);
            assert(y==-p6::sonicMixer(-x) && y<=x && y<1.74);
            if(i<=650) assert(y==x);
            if(i) assert(y>p6::sonicMixer(x-.001));
        }
        // One quiet oscillator stays linear. Two hot, VCOs interact.
        for(bool hot:{false,true}) for(int factor:{1,2,4,8}) {
            p6::VoiceParams v;
            v.osc1.level=hot?1.:.4;
            v.osc2.level=hot?1.:0.;
            p6::P6Voice a,b;
            a.prepare(48000,1,factor);
            b.prepare(48000,1,factor);
            a.setParams(v);
            v.sonicMixer02=true;
            b.setParams(v);
            a.noteOn(60);
            b.noteOn(60);
            double difference=0;
            for(int i=0;i<4800;++i) {
                auto x=a.process(),y=b.process();
                assert(x.preFilter==y.preFilter);
                difference+=std::abs(x.dry-y.dry);
            }
            assert(hot ? difference>1. : difference==0.);
        }
    }
    {
        p6::MapperCalibration base, sonic;
        sonic.sonicAlpha01=true;
        for(int id : {67,68,70,78,79,81}) {
            double last=0;
            for(int i=0;i<=127;++i) {
                const double t=p6::mappedEnvelopeTime(id,i,sonic);
                assert(t>=last);
                if(i<=96 || id>=78) assert(t==p6::mappedEnvelopeTime(id,i,base));
                last=t;
            }
            if(id<78) assert(std::abs(last-(id==70?14.:22.))<1e-8);
        }
        for(int i=1;i<=255;++i)
            assert(p6::mappedPulseWidth(i,sonic)>=p6::mappedPulseWidth(i-1,sonic));
        assert(std::abs(p6::mappedPulseWidth(127,sonic)-123./255.)<1e-6);
        using Env=p6::ADSREnvelope;
        for(auto mode : {Env::Fall::Standard,Env::Fall::SonicAmp,Env::Fall::SonicFilter}) {
            Env e;
            e.prepare(48000);
            e.setFall(mode);
            e.setTimes(0,1,1);
            e.setSustain(.4);
            e.noteOn();
            e.process();
            const double k=mode==Env::Fall::Standard?3.5:mode==Env::Fall::SonicAmp?5.:2.;
            const double mid=1./(1.+std::exp(k*.5));
            for(int i=0;i<24000;++i) e.process();
            assert(std::abs(e.value()-(.4+.6*mid))<.0001);
            e.noteOff();
            double start=e.value();
            for(int i=0;i<24000;++i) e.process();
            assert(std::abs(e.value()-start*mid)<.0001);
            double level=e.value();
            e.setFall(Env::Fall::Standard);
            assert(level==e.value());
            for(int i=0;i<48010;++i) e.process();
            assert(e.isIdle());
        }
    }
    testAnalogBehavior();
    testPackingRoundTrip();
    testProgramAndEditBufferAreDistinct();
    testOscillatorFinite();
    testPulseEdgeAcrossSampleBoundary();
    testGlobalDistortionAlias();
    testPulseMeanNormalizationCalibration();
    testMorphAndSubSampleSync();
    testHardSyncTruncatedRampRemainsBounded();
    testSyncCalibrationHooks();
    testHardSyncTraceAndSlopeCandidate();
    testHardSyncUnresolvedEdgeRemainsBounded();
    testOversamplingControlChanges();
    testDiagnosticOversamplingAndBypasses();
    testGlideModes();
    testFreeRunningOscillators();
    testDynamicSlop();
    testSsmCandidateSelfOscillation();
    testSawLfoWrapCorrection();
    testGlobalLfoShapesAndRouting();
    testAftertouchRouting();
    testEnvelopeLifecycle();
    testParameterRegistry();
    testVoiceAudioRatePath();
    testSerializedLayoutMapping();
    testNrpnDecoder();
    testNrpnSelectionIncrementAndMidiRouter();
    testVelocityReassignment();
    testSingleVoiceUnisonPan();
    testIdleVoiceRotation();
    testSixVoiceAllocator();
    testPitchBendAndModWheelPerformance();
    testUnisonKeyModesAndRetrigger();
    testUnisonNewPhraseReattacksReleaseTail();
    testChordMemoryRuntime();
    testLivePatchUpdatePreservesRuntimeChordMemory();
    testMappedPerformanceModes();
    testClockDivisionAndSampleTiming();
    testSwingTiming();
    testSwingPlayers();
    testArpeggiatorModesAndHold();
    testArpHarmony();
    testSequenceRestPreservesLiveUnison();
    testPedalFallbackAndCapture();
    testPedalDuringArpRouting(false);
    testPedalDuringArpRouting(true);
    testSequencerPlayerConservativePlayback();
    testImportedSequencePitch();
    testSequencerLivePatchRefreshPreservesTransport();
    testOwnedGeneratedNotesDoNotKillLiveNotes();
    for (bool unison : {false,true})
        for (bool pedal : {false,true})
            for (bool keyboardFirst : {false,true})
                for (int priority=0; priority<6; ++priority)
                    testSharedPitch(unison,pedal,keyboardFirst,priority);
    testPerformanceSchedulerTimingAndPriority();
    for (auto scenario : {Handoff::Unlatch, Handoff::ReturnToArp, Handoff::HeldChord,
                          Handoff::Internal, Handoff::Midi, Handoff::Host})
        testArpTransportHandoff(scenario);
    testSchedulerMidiClockGlobalPolicies();
    testArpGridAndLastKeyRelease();
    testMappedClockArpAndSequenceControls();
    testParameterMapper();
    testPatchToEnginePath();
    testSysexStreamBankDecode();
    testSequenceCodecAndNrpnMapping();
    testNrpnEditsCanonicalPayload();
    std::cout << "p6core v0.15 tests passed\n";
    return 0;
}
