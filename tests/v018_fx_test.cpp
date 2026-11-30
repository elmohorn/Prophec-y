#include "p6/P6EffectMapper.h"
#include "p6/P6Effects.h"
#include "p6/P6Engine.h"
#include "p6/P6PerformanceScheduler.h"
#include "p6/P6ReverbEffects.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>

namespace {

[[noreturn]] void fail(const char* expression, int line)
{
    std::cerr << "CHECK failed at line " << line << ": " << expression << '\n';
    std::exit(1);
}

#define P6_CHECK(expr) do { if (!(expr)) fail(#expr, __LINE__); } while (false)

void setRaw(p6::P6PatchState& patch, std::uint16_t id, std::uint16_t raw)
{
    patch.rawParameters.push_back({id, raw, 0.0f, true});
}

void testGlobalBypassIsTransparent()
{
    p6::P6Effects fx;
    fx.prepare(48000.0);

    p6::P6EffectsSettings settings;
    settings.enabled = false;
    settings.a = {p6::P6EffectType::DigitalDelay, 1.0, 0.01, 0.5};
    settings.b = {p6::P6EffectType::Chorus, 1.0, 1.0, 1.0};
    fx.setSettings(settings);

    for (int i = 0; i < 1024; ++i) {
        const double left = std::sin(0.013 * static_cast<double>(i));
        const double right = std::cos(0.009 * static_cast<double>(i));
        const auto out = fx.process(left, right);
        P6_CHECK(out.left == left);
        P6_CHECK(out.right == right);
    }
}

void testGlobalBypassFadesWhilePlaying()
{
    p6::P6Effects fx;
    fx.prepare(48000.0);
    p6::P6EffectsSettings settings;
    settings.enabled = true;
    settings.a = {p6::P6EffectType::DigitalDelay, 1.0, 0.1, 0.0};
    fx.setSettings(settings);
    P6_CHECK(fx.process(0.25, 0.25).left == 0.0);
    settings.enabled = false;
    fx.setSettings(settings);
    const auto first = fx.process(0.25, 0.25);
    P6_CHECK(first.left > 0.0 && first.left < 0.001);
    for (int i = 0; i < 480; ++i)
        static_cast<void>(fx.process(0.25, 0.25));
    P6_CHECK(fx.process(0.25, 0.25).left == 0.25);
}

void testOffSlotsAreTransparent()
{
    p6::P6Effects fx;
    fx.prepare(48000.0);

    p6::P6EffectsSettings settings;
    settings.enabled = true;
    fx.setSettings(settings);

    for (int i = 0; i < 256; ++i) {
        const double left = static_cast<double>(i) / 255.0 - 0.5;
        const double right = -left;
        const auto out = fx.process(left, right);
        P6_CHECK(out.left == left);
        P6_CHECK(out.right == right);
    }
}

void testDigitalDelayTiming()
{
    constexpr double sampleRate = 48000.0;
    constexpr double delaySeconds = 0.01;
    constexpr int expected = static_cast<int>(sampleRate * delaySeconds);

    p6::P6Effects fx;
    fx.prepare(sampleRate);
    p6::P6EffectsSettings settings;
    settings.enabled = true;
    settings.a = {p6::P6EffectType::DigitalDelay, 1.0, delaySeconds, 0.0};
    fx.setSettings(settings);

    double atExpected = 0.0;
    for (int i = 0; i <= expected + 2; ++i) {
        const auto out = fx.process(i == 0 ? 1.0 : 0.0, i == 0 ? 1.0 : 0.0);
        if (i < expected)
            P6_CHECK(std::abs(out.left) < 1.0e-12);
        if (i == expected)
            atExpected = out.left;
    }
    P6_CHECK(atExpected > 0.99);
}

void testSyncedDelayUsesRuntimeTempo()
{
    constexpr double sampleRate = 48000.0;
    p6::P6Effects fx;
    fx.prepare(sampleRate);

    p6::P6EffectsSettings settings;
    settings.enabled = true;
    settings.a = {p6::P6EffectType::DigitalDelay, 1.0, 0.002, 0.0, true, 10};
    fx.setSettings(settings);

    fx.setRuntimeBpm(120.0);
    constexpr int expected120 = 6000; // 16th = 0.25 quarter notes = 125 ms
    double hit120 = 0.0;
    for (int i = 0; i <= expected120; ++i) {
        const auto out = fx.process(i == 0 ? 1.0 : 0.0, i == 0 ? 1.0 : 0.0);
        if (i == expected120)
            hit120 = out.left;
    }
    P6_CHECK(hit120 > 0.99);

    fx.clearRealtimeState();
    fx.setRuntimeBpm(60.0);
    constexpr int expected60 = 12000;
    double hit60 = 0.0;
    for (int i = 0; i <= expected60; ++i) {
        const auto out = fx.process(i == 0 ? 1.0 : 0.0, i == 0 ? 1.0 : 0.0);
        if (i == expected60)
            hit60 = out.left;
    }
    P6_CHECK(hit60 > 0.99);
}

void testSlotsAreSerialAThenB()
{
    constexpr double sampleRate = 48000.0;
    constexpr double delaySeconds = 0.01;
    constexpr int oneDelay = static_cast<int>(sampleRate * delaySeconds);
    constexpr int twoDelays = oneDelay * 2;

    p6::P6Effects fx;
    fx.prepare(sampleRate);
    p6::P6EffectsSettings settings;
    settings.enabled = true;
    settings.a = {p6::P6EffectType::DigitalDelay, 1.0, delaySeconds, 0.0};
    settings.b = {p6::P6EffectType::DigitalDelay, 1.0, delaySeconds, 0.0};
    fx.setSettings(settings);

    double atOne = 0.0;
    double atTwo = 0.0;
    for (int i = 0; i <= twoDelays + 2; ++i) {
        const auto out = fx.process(i == 0 ? 1.0 : 0.0, i == 0 ? 1.0 : 0.0);
        if (i == oneDelay)
            atOne = out.left;
        if (i == twoDelays)
            atTwo = out.left;
    }
    P6_CHECK(std::abs(atOne) < 1.0e-12);
    P6_CHECK(atTwo > 0.99);
}

void testBbdSilenceStaysSilentAndFinite()
{
    p6::P6Effects fx;
    fx.prepare(48000.0);
    p6::P6EffectsSettings settings;
    settings.enabled = true;
    settings.a = {p6::P6EffectType::BbdDelay, 1.0, 1.0, 0.92};
    fx.setSettings(settings);

    for (int i = 0; i < 100000; ++i) {
        const auto out = fx.process(0.0, 0.0);
        P6_CHECK(std::isfinite(out.left));
        P6_CHECK(std::isfinite(out.right));
        P6_CHECK(out.left == 0.0);
        P6_CHECK(out.right == 0.0);
    }
}

void testChorusCreatesStereoModulation()
{
    constexpr double sampleRate = 48000.0;
    p6::P6Effects fx;
    fx.prepare(sampleRate);
    p6::P6EffectsSettings settings;
    settings.enabled = true;
    settings.a = {p6::P6EffectType::Chorus, 1.0, 1.5, 1.0};
    fx.setSettings(settings);

    double maxStereoDifference = 0.0;
    for (int i = 0; i < 6000; ++i) {
        const double input = std::sin(6.28318530717958647692 * 440.0 * static_cast<double>(i) / sampleRate);
        const auto out = fx.process(input, input);
        P6_CHECK(std::isfinite(out.left));
        P6_CHECK(std::isfinite(out.right));
        if (i > 1500)
            maxStereoDifference = std::max(maxStereoDifference, std::abs(out.left - out.right));
    }
    P6_CHECK(maxStereoDifference > 1.0e-4);
}

void testTypeChangeDoesNotResurrectOldTail()
{
    p6::P6Effects fx;
    fx.prepare(48000.0);

    p6::P6EffectsSettings settings;
    settings.enabled = true;
    settings.a = {p6::P6EffectType::DigitalDelay, 1.0, 0.005, 0.85};
    fx.setSettings(settings);

    for (int i = 0; i < 1600; ++i)
        static_cast<void>(fx.process(i == 0 ? 1.0 : 0.0, i == 0 ? 1.0 : 0.0));

    settings.a = {p6::P6EffectType::Chorus, 1.0, 0.8, 0.5};
    fx.setSettings(settings);
    for (int i = 0; i < 128; ++i)
        static_cast<void>(fx.process(0.0, 0.0));

    settings.a = {p6::P6EffectType::DigitalDelay, 1.0, 0.005, 0.85};
    fx.setSettings(settings);
    for (int i = 0; i < 1600; ++i) {
        const auto out = fx.process(0.0, 0.0);
        P6_CHECK(out.left == 0.0);
        P6_CHECK(out.right == 0.0);
    }
}

void testRealtimeClearKillsOldTailButAcceptsNewAudioImmediately()
{
    constexpr double sampleRate = 48000.0;
    constexpr double delaySeconds = 0.01;
    constexpr int expected = static_cast<int>(sampleRate * delaySeconds);

    p6::P6Effects fx;
    fx.prepare(sampleRate);
    p6::P6EffectsSettings settings;
    settings.enabled = true;
    settings.a = {p6::P6EffectType::DigitalDelay, 1.0, delaySeconds, 0.8};
    fx.setSettings(settings);

    for (int i = 0; i < 1400; ++i)
        static_cast<void>(fx.process(i == 0 ? 1.0 : 0.0, i == 0 ? 1.0 : 0.0));

    fx.clearRealtimeState();
    for (int i = 0; i < expected; ++i) {
        const auto out = fx.process(0.0, 0.0);
        P6_CHECK(out.left == 0.0);
        P6_CHECK(out.right == 0.0);
    }

    fx.clearRealtimeState();
    double atExpected = 0.0;
    for (int i = 0; i <= expected; ++i) {
        const auto out = fx.process(i == 0 ? 1.0 : 0.0, i == 0 ? 1.0 : 0.0);
        if (i == expected)
            atExpected = out.left;
    }
    P6_CHECK(atExpected > 0.99);
}

void testHardwareMapperLaws()
{
    P6_CHECK(std::abs(p6::rawEffectDelaySeconds(0) - 0.002) < 1.0e-12);
    P6_CHECK(std::abs(p6::rawEffectDelaySeconds(255) - 1.0) < 1.0e-12);
    P6_CHECK(std::abs(p6::rawEffectChorusRateHz(0) - 0.05) < 1.0e-12);
    P6_CHECK(std::abs(p6::rawEffectChorusRateHz(255) - 8.0) < 1.0e-12);
    P6_CHECK(std::abs(p6::rawEffectFeedback(127) - 0.92) < 1.0e-12);
    P6_CHECK(std::abs(p6::syncedEffectDelaySeconds(5, 120.0) - 0.5) < 1.0e-12);
    P6_CHECK(std::abs(p6::syncedEffectDelaySeconds(0, 60.0) - 1.0) < 1.0e-12);
}

void testPatchMappingPreservesLegacyDomainsAndUnknowns()
{
    p6::P6PatchState patch;
    setRaw(patch, 135, 1);
    setRaw(patch, 167, 120);

    setRaw(patch, 119, 2);
    setRaw(patch, 120, 127);
    setRaw(patch, 121, 255);
    setRaw(patch, 122, 127);

    setRaw(patch, 127, 6);
    setRaw(patch, 128, 64);
    setRaw(patch, 129, 128);
    setRaw(patch, 130, 32);

    const auto mapped = p6::mapEffectsFromPatch(patch);
    P6_CHECK(mapped.enabled);
    P6_CHECK(mapped.a.type == p6::P6EffectType::DigitalDelay);
    P6_CHECK(mapped.a.mix == 1.0);
    P6_CHECK(std::abs(mapped.a.primary - 1.0) < 1.0e-12);
    P6_CHECK(std::abs(mapped.a.secondary - 0.92) < 1.0e-12);
    P6_CHECK(!mapped.a.tempoSync);
    P6_CHECK(mapped.b.type == p6::P6EffectType::Hall);

    p6::P6PatchState synced;
    setRaw(synced, 119, 2);
    setRaw(synced, 121, 0);
    setRaw(synced, 123, 1);
    setRaw(synced, 124, 10);
    setRaw(synced, 135, 1);
    const auto syncedMapped = p6::mapEffectsFromPatch(synced);
    P6_CHECK(syncedMapped.a.tempoSync);
    P6_CHECK(syncedMapped.a.syncDivision == 10);
    P6_CHECK(std::abs(syncedMapped.a.primary - 0.002) < 1.0e-12);

    p6::P6PatchState phaser;
    setRaw(phaser, 119, 4);
    setRaw(phaser, 120, 127);
    setRaw(phaser, 121, 255);
    setRaw(phaser, 122, 127);
    setRaw(phaser, 135, 1);
    const auto phaserMapped = p6::mapEffectsFromPatch(phaser);
    P6_CHECK(phaserMapped.a.type == p6::P6EffectType::Phaser1);
    P6_CHECK(std::abs(phaserMapped.a.primary - 8.0) < 1.0e-12);
    P6_CHECK(phaserMapped.a.secondary == 1.0);

    p6::P6PatchState unknownA;
    setRaw(unknownA, 119, 6);
    setRaw(unknownA, 120, 127);
    setRaw(unknownA, 135, 1);
    const auto unknownMapped = p6::mapEffectsFromPatch(unknownA);
    P6_CHECK(unknownMapped.a.type == p6::P6EffectType::Unknown);

    p6::P6Effects fx;
    fx.prepare(48000.0);
    fx.setSettings(unknownMapped);
    const auto out = fx.process(0.25, -0.5);
    P6_CHECK(out.left == 0.25);
    P6_CHECK(out.right == -0.5);
}

void testSchedulerOwnsFxTempoAcrossInternalHostAndMidiClock()
{
    p6::P6Engine engine;
    engine.prepare(48000.0, 1);
    p6::P6PerformanceScheduler scheduler(engine);
    scheduler.prepare(48000.0);

    scheduler.setClockBpm(93.0);
    P6_CHECK(std::abs(engine.effectsRuntimeBpmForDiagnostics() - 93.0) < 1.0e-12);

    scheduler.alignToHostPpq(0.0, 137.0, true);
    P6_CHECK(std::abs(engine.effectsRuntimeBpmForDiagnostics() - 137.0) < 1.0e-12);

    scheduler.setClockSyncMode(p6::ClockSyncMode::MidiClock);
    scheduler.midiClockStart();
    scheduler.midiTimingClock();
    for (int i = 0; i < 1000; ++i)
        static_cast<void>(scheduler.process());
    scheduler.midiTimingClock();
    P6_CHECK(std::abs(scheduler.clock().bpm() - 120.0) < 1.0e-9);
    P6_CHECK(std::abs(engine.effectsRuntimeBpmForDiagnostics() - 120.0) < 1.0e-9);
}

void testLegacyPhasersAreAudibleAndFinite()
{
    constexpr double sampleRate = 48000.0;
    for (const auto type : {p6::P6EffectType::Phaser1, p6::P6EffectType::Phaser2}) {
        p6::P6Effects fx;
        fx.prepare(sampleRate);
        p6::P6EffectsSettings settings;
        settings.enabled = true;
        settings.a = {type, 1.0, 0.8, 0.75};
        fx.setSettings(settings);

        double difference = 0.0;
        for (int i = 0; i < 12000; ++i) {
            const double input = 0.35 * std::sin(6.28318530717958647692 * 330.0 * i / sampleRate);
            const auto out = fx.process(input, input);
            P6_CHECK(std::isfinite(out.left));
            P6_CHECK(std::isfinite(out.right));
            if (i > 500)
                difference = std::max(difference, std::abs(out.left - input));
        }
        P6_CHECK(difference > 1.0e-4);
    }
}

void testLegacyReverbsCreateFiniteTails()
{
    constexpr std::array<p6::P6EffectType, 4> types{
        p6::P6EffectType::Hall,
        p6::P6EffectType::Room,
        p6::P6EffectType::Plate,
        p6::P6EffectType::Spring,
    };

    for (const auto type : types) {
        p6::P6Effects fx;
        fx.prepare(48000.0);
        p6::P6EffectsSettings settings;
        settings.enabled = true;
        settings.a = {type, 1.0, 0.65, 0.55};
        fx.setSettings(settings);

        double tailEnergy = 0.0;
        for (int i = 0; i < 20000; ++i) {
            const double input = i == 0 ? 1.0 : 0.0;
            const auto out = fx.process(input, input);
            P6_CHECK(std::isfinite(out.left));
            P6_CHECK(std::isfinite(out.right));
            if (i > 200)
                tailEnergy += std::abs(out.left) + std::abs(out.right);
        }
        P6_CHECK(tailEnergy > 1.0e-5);
    }
}

void testWetReverbRetainsMonoAndStereoEnergy()
{
    using Type = p6::P6ReverbEffects::Type;
    for (const auto type : {Type::Hall, Type::Room, Type::Plate, Type::Spring}) {
        p6::P6ReverbEffects reverb;
        reverb.prepare(48000.0);
        double midEnergy = 0.0;
        double sideEnergy = 0.0;
        for (int i = 0; i < 48000; ++i) {
            const double input = i == 0 ? 1.0 : 0.0;
            const auto wet = reverb.process(input, input, type, 0.65, 0.55);
            const double mid = 0.5 * (wet.left + wet.right);
            const double side = 0.5 * (wet.left - wet.right);
            midEnergy += mid * mid;
            sideEnergy += side * side;
        }
        const double stereoEnergy = midEnergy + sideEnergy;
        P6_CHECK(stereoEnergy > 1.0e-5);
        P6_CHECK(midEnergy > 0.25 * stereoEnergy);
        P6_CHECK(sideEnergy > 0.05 * stereoEnergy);
    }
}

void testReverbCacheInvalidatesAcrossSampleRateReprepare()
{
    constexpr auto type = p6::P6ReverbEffects::Type::Hall;
    constexpr double primary = 0.65;
    constexpr double secondary = 0.55;

    p6::P6ReverbEffects reused;
    reused.prepare(48000.0);
    // Populate the cache at the first sample rate.
    static_cast<void>(reused.process(1.0, 1.0, type, primary, secondary));
    reused.prepare(96000.0);

    p6::P6ReverbEffects fresh;
    fresh.prepare(96000.0);

    for (int i = 0; i < 7000; ++i) {
        const double input = i == 0 ? 1.0 : 0.0;
        const auto a = reused.process(input, input, type, primary, secondary);
        const auto b = fresh.process(input, input, type, primary, secondary);
        P6_CHECK(std::abs(a.left - b.left) < 1.0e-12);
        P6_CHECK(std::abs(a.right - b.right) < 1.0e-12);
    }
}

void testLaterOsInternalCandidatesAreAudibleButNotRawMapped()
{
    constexpr double sampleRate = 48000.0;
    const std::array<p6::P6EffectSlotSettings, 4> candidates{{
        {p6::P6EffectType::Phaser3, 1.0, 0.7, 0.7},
        {p6::P6EffectType::RingMod, 1.0, 137.0, 0.0},
        {p6::P6EffectType::Flanger1, 1.0, 0.35, 0.9},
        {p6::P6EffectType::Flanger2, 1.0, 0.35, 0.9},
    }};

    for (const auto candidate : candidates) {
        p6::P6Effects fx;
        fx.prepare(sampleRate);
        p6::P6EffectsSettings settings;
        settings.enabled = true;
        settings.a = candidate;
        fx.setSettings(settings);

        double difference = 0.0;
        for (int i = 0; i < 12000; ++i) {
            const double input = 0.3 * std::sin(6.28318530717958647692 * 220.0 * i / sampleRate);
            const auto out = fx.process(input, input);
            P6_CHECK(std::isfinite(out.left));
            P6_CHECK(std::isfinite(out.right));
            if (i > 1500)
                difference = std::max(difference, std::abs(out.left - input));
        }
        P6_CHECK(difference > 1.0e-5);
    }
}

p6::P6PatchState audibleDelayPatch()
{
    p6::P6PatchState patch;
    setRaw(patch, 0, 24);
    setRaw(patch, 2, 127);
    setRaw(patch, 3, 127);
    setRaw(patch, 4, 127);
    setRaw(patch, 45, 164);
    setRaw(patch, 49, 0);
    setRaw(patch, 62, 127);
    setRaw(patch, 66, 127);
    setRaw(patch, 67, 0);
    setRaw(patch, 68, 0);
    setRaw(patch, 69, 127);
    setRaw(patch, 70, 0);

    setRaw(patch, 119, 2);
    setRaw(patch, 120, 127);
    setRaw(patch, 121, 66);
    setRaw(patch, 122, 0);
    setRaw(patch, 127, 0);
    setRaw(patch, 135, 1);
    return patch;
}

void testEngineOwnsFxMappingAndAllSoundOffClearsTail()
{
    p6::P6Engine engine;
    engine.prepare(48000.0, 1);
    const auto patch = audibleDelayPatch();
    engine.loadPatch(patch);

    const auto& settings = engine.effectsSettingsForDiagnostics();
    P6_CHECK(settings.enabled);
    P6_CHECK(settings.a.type == p6::P6EffectType::DigitalDelay);
    P6_CHECK(settings.a.mix == 1.0);
    P6_CHECK(settings.b.type == p6::P6EffectType::Off);

    engine.noteOn(60, 1.0);
    double beforeKillPeak = 0.0;
    for (int i = 0; i < 2000; ++i) {
        const auto out = engine.process();
        beforeKillPeak = std::max(beforeKillPeak, std::max(std::abs(out.left), std::abs(out.right)));
    }
    P6_CHECK(beforeKillPeak > 1.0e-6);

    engine.midiAllSoundOff();
    for (int i = 0; i < 2000; ++i) {
        const auto out = engine.process();
        P6_CHECK(out.left == 0.0);
        P6_CHECK(out.right == 0.0);
    }
}

} // namespace

int main()
{
    testGlobalBypassIsTransparent();
    testGlobalBypassFadesWhilePlaying();
    testOffSlotsAreTransparent();
    testDigitalDelayTiming();
    testSyncedDelayUsesRuntimeTempo();
    testSlotsAreSerialAThenB();
    testBbdSilenceStaysSilentAndFinite();
    testChorusCreatesStereoModulation();
    testTypeChangeDoesNotResurrectOldTail();
    testRealtimeClearKillsOldTailButAcceptsNewAudioImmediately();
    testHardwareMapperLaws();
    testPatchMappingPreservesLegacyDomainsAndUnknowns();
    testSchedulerOwnsFxTempoAcrossInternalHostAndMidiClock();
    testLegacyPhasersAreAudibleAndFinite();
    testLegacyReverbsCreateFiniteTails();
    testWetReverbRetainsMonoAndStereoEnergy();
    testReverbCacheInvalidatesAcrossSampleRateReprepare();
    testLaterOsInternalCandidatesAreAudibleButNotRawMapped();
    testEngineOwnsFxMappingAndAllSoundOffClearsTail();
    std::cout << "p6 v0.18 FX core tests passed\n";
    return 0;
}
