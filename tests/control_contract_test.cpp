#include "p6/P6Engine.h"
#include "p6/P6MidiRouter.h"
#include "p6/P6PerformanceScheduler.h"
#include <cstdint>
void p6MailboxTestHook(int stage, std::uint16_t value);
#define P6_MAILBOX_TEST_HOOK(stage, value) p6MailboxTestHook(stage, value)
#include "p6/VersionedEditMailbox.h"
#undef P6_MAILBOX_TEST_HOOK

#include <array>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <thread>

namespace {
std::atomic<int> mailboxPauseStage {0};
std::atomic<bool> mailboxPaused {false}, mailboxResume {false};
}

void p6MailboxTestHook(int stage, std::uint16_t value)
{
    if (mailboxPauseStage.load(std::memory_order_acquire) == stage &&
        (stage != 1 || value == 11)) {
        mailboxPaused.store(true, std::memory_order_release);
        while (!mailboxResume.load(std::memory_order_acquire)) std::this_thread::yield();
    }
}

namespace {

[[noreturn]] void fail(const char* expression, int line)
{
    std::cerr << "CHECK failed at line " << line << ": " << expression << '\n';
    std::exit(1);
}

#define P6_CHECK(expr) do { if (!(expr)) fail(#expr, __LINE__); } while (false)

void updateMax(std::atomic<std::uint64_t>& target, std::uint64_t value)
{
    auto current = target.load(std::memory_order_relaxed);
    while (current < value
           && !target.compare_exchange_weak(current, value,
                                            std::memory_order_relaxed,
                                            std::memory_order_relaxed)) {}
}

void testVersionedMailboxLastWriterWins()
{
    p6::VersionedEditMailbox<16> mailbox;

    const auto midi1 = mailbox.publishMidi(3, 70);
    P6_CHECK(midi1 != 0);
    const auto host = mailbox.markHost(3);
    P6_CHECK(host > midi1);
    P6_CHECK(!mailbox.takeCanonicalIfLatest(3));
    P6_CHECK(!mailbox.takeMirrorIfLatest(3));

    const auto midi2 = mailbox.publishMidi(3, 80);
    const auto canonical = mailbox.takeCanonicalIfLatest(3);
    const auto mirror = mailbox.takeMirrorIfLatest(3);
    P6_CHECK(canonical.has_value());
    P6_CHECK(mirror.has_value());
    P6_CHECK(canonical->generation == midi2);
    P6_CHECK(canonical->value == 80);
    P6_CHECK(mirror->value == 80);

    static_cast<void>(mailbox.publishMidi(3, 90));
    const auto newest = mailbox.publishMidi(3, 100);
    const auto collapsed = mailbox.takeCanonicalIfLatest(3);
    P6_CHECK(collapsed.has_value());
    P6_CHECK(collapsed->generation == newest);
    P6_CHECK(collapsed->value == 100);

    static_cast<void>(mailbox.publishMidi(4, 44));
    static_cast<void>(mailbox.markHost(3));
    const auto independent = mailbox.takeCanonicalIfLatest(4);
    P6_CHECK(independent.has_value());
    P6_CHECK(independent->value == 44);
}

void testVersionedMailboxClearIsAGenerationBarrier()
{
    p6::VersionedEditMailbox<4> mailbox;
    const auto before = mailbox.publishMidi(1, 11);
    mailbox.clear();
    P6_CHECK(!mailbox.takeCanonicalIfLatest(1));
    P6_CHECK(!mailbox.takeMirrorIfLatest(1));
    const auto after = mailbox.publishMidi(1, 22);
    P6_CHECK(after > before);
    P6_CHECK(mailbox.latestGeneration(1) == after);
}

void testVersionedMailboxNeverRegressesAcrossThreads()
{
    p6::VersionedEditMailbox<2> mailbox;
    std::atomic<std::uint64_t> maximumGeneration {0};

    constexpr int iterations = 20000;
    std::thread midi([&]
    {
        for (int i = 0; i < iterations; ++i)
            updateMax(maximumGeneration,
                      mailbox.publishMidi(0, static_cast<std::uint16_t>(i & 0x7f)));
    });
    std::thread host([&]
    {
        for (int i = 0; i < iterations; ++i)
            updateMax(maximumGeneration, mailbox.markHost(0));
    });
    midi.join();
    host.join();

    P6_CHECK(mailbox.latestGeneration(0) == maximumGeneration.load());
}

void testVersionedMailboxForcedInterleavings()
{
    for (int stage : {1, 2}) {
        p6::VersionedEditMailbox<1> mailbox;
        mailboxPaused.store(false);
        mailboxResume.store(false);
        mailboxPauseStage.store(stage);
        std::thread older([&] {
            if (stage == 1) static_cast<void>(mailbox.publishMidi(0, 11));
            else mailbox.clear();
        });
        while (!mailboxPaused.load(std::memory_order_acquire)) std::this_thread::yield();
        const auto newest = mailbox.publishMidi(0, 22);
        mailboxResume.store(true, std::memory_order_release);
        older.join();
        mailboxPauseStage.store(0);
        const auto canonical = mailbox.takeCanonicalIfLatest(0);
        const auto mirror = mailbox.takeMirrorIfLatest(0);
        P6_CHECK(canonical && canonical->generation == newest && canonical->value == 22);
        P6_CHECK(mirror && mirror->generation == newest && mirror->value == 22);
    }
}

void testSustainSeparatesPhysicalKeysFromSoundingVoices()
{
    p6::P6Engine engine;
    engine.prepare(48000.0, 1);

    engine.noteOn(60, 1.0);
    engine.setSustainPedal(true);
    engine.noteOff(60);

    P6_CHECK(engine.sustainPedal());
    P6_CHECK(engine.sustainedVoiceCount() == 1);
    P6_CHECK(!engine.captureChordMemoryFromHeld());

    engine.setSustainPedal(false);
    P6_CHECK(!engine.sustainPedal());
    P6_CHECK(engine.sustainedVoiceCount() == 0);
}

void testSustainDoesNotExtendGeneratedNoteOwnership()
{
    p6::P6Engine engine;
    engine.prepare(48000.0, 1);
    constexpr std::uint32_t generatedOwner = 0x41525031u; // ARP1

    engine.setSustainPedal(true);
    engine.noteOnOwned(64, 1.0, generatedOwner);
    engine.noteOffOwned(64, generatedOwner);
    P6_CHECK(engine.sustainedVoiceCount() == 0);
}

void testUnisonSustainReleasesAsOneStack()
{
    p6::P6Engine engine;
    engine.prepare(48000.0, 1);
    engine.setUnison(true, 0.0, p6::P6Engine::kVoiceCount);
    engine.noteOn(60, 1.0);
    engine.setSustainPedal(true);
    engine.noteOff(60);
    P6_CHECK(engine.sustainedVoiceCount() == p6::P6Engine::kVoiceCount);
    P6_CHECK(!engine.captureChordMemoryFromHeld());
    engine.setSustainPedal(false);
    P6_CHECK(engine.sustainedVoiceCount() == 0);
}

void testMidiVolumeTransitionsAreContinuous()
{
    for (const double rate : {44100.0, 48000.0, 96000.0}) {
        p6::P6Engine reference, changed;
        reference.prepare(rate, 1);
        changed.prepare(rate, 1);
        p6::P6PerformanceScheduler scheduler(changed);
        p6::P6MidiRouter router;
        p6::P6PatchState patch;
        const auto sendVolume = [&](std::uint8_t value) {
            const std::array<std::uint8_t, 3> message{0xB0, 7, value};
            P6_CHECK(router.process(message, patch, scheduler).consumed);
        };
        reference.noteOn(60, 1.0);
        changed.noteOn(60, 1.0);
        for (int i = 0; i < static_cast<int>(rate * 0.1); ++i) {
            reference.process();
            changed.process();
        }
        const int length = static_cast<int>(std::lround(rate * 0.005));
        sendVolume(0);
        for (int i = 0; i < length + 10; ++i) {
            const auto expected = reference.process();
            const auto actual = changed.process();
            const double gain = std::max(0.0, 1.0 - static_cast<double>(i + 1) / length);
            P6_CHECK(std::abs(actual.left - expected.left * gain) < 1.0e-9);
            P6_CHECK(std::abs(actual.right - expected.right * gain) < 1.0e-9);
        }
        sendVolume(127);
        for (int i = 0; i < length / 2; ++i) {
            reference.process();
            changed.process();
        }
        // A new target starts at the current gain, without jumping to either
        // endpoint. Repeated identical CCs must not restart the ramp.
        sendVolume(0);
        sendVolume(0);
        const double halfway = static_cast<double>(length / 2) / length;
        for (int i = 0; i < length + 2; ++i) {
            const auto expected = reference.process();
            const auto actual = changed.process();
            const double gain = halfway * std::max(0.0, 1.0 - static_cast<double>(i + 1) / length);
            P6_CHECK(std::abs(actual.left - expected.left * gain) < 1.0e-9);
            P6_CHECK(std::abs(actual.right - expected.right * gain) < 1.0e-9);
        }
    }
}

void testMidiRouterPerformanceControllersStayOutOfPatch()
{
    p6::P6PatchState patch;
    patch.rawPayload.fill(0);
    const auto payloadBefore = patch.rawPayload;

    p6::P6Engine engine;
    engine.prepare(48000.0, 1);
    p6::P6PerformanceScheduler scheduler(engine);
    scheduler.prepare(48000.0);
    p6::P6MidiRouter router;

    const std::array<std::uint8_t, 3> noteOn {0x90, 60, 100};
    const std::array<std::uint8_t, 3> sustainOn {0xB0, 64, 64};
    const std::array<std::uint8_t, 3> noteOff {0x80, 60, 0};
    P6_CHECK(router.process(noteOn, patch, scheduler).consumed);
    P6_CHECK(router.process(sustainOn, patch, scheduler).consumed);
    P6_CHECK(router.process(noteOff, patch, scheduler).consumed);
    P6_CHECK(engine.sustainPedal());
    P6_CHECK(engine.sustainedVoiceCount() == 1);

    const std::array<std::uint8_t, 3> volume {0xB0, 7, 32};
    P6_CHECK(router.process(volume, patch, scheduler).consumed);
    P6_CHECK(std::abs(engine.midiVolume() - (32.0 / 127.0)) < 1.0e-12);

    const std::array<std::uint8_t, 3> wheel {0xB0, 1, 127};
    P6_CHECK(router.process(wheel, patch, scheduler).consumed);
    P6_CHECK(std::abs(engine.modWheel() - 1.0) < 1.0e-12);

    const std::array<std::uint8_t, 3> resetControllers {0xB0, 121, 0};
    P6_CHECK(router.process(resetControllers, patch, scheduler).consumed);
    P6_CHECK(!engine.sustainPedal());
    P6_CHECK(engine.sustainedVoiceCount() == 0);
    P6_CHECK(std::abs(engine.midiVolume() - 1.0) < 1.0e-12);
    P6_CHECK(std::abs(engine.modWheel()) < 1.0e-12);
    P6_CHECK(std::abs(engine.pitchBendSemitones()) < 1.0e-12);

    P6_CHECK(patch.rawPayload == payloadBefore);
}

void testPitchWheelUsesFull14BitTravelAndRecentersOnReset()
{
    p6::P6PatchState patch;
    patch.rawPayload.fill(0);
    patch.rawParameters.push_back(p6::RawParameter{31, 2, 0.0f, true});

    p6::P6Engine engine;
    engine.prepare(48000.0, 1);
    p6::P6PerformanceScheduler scheduler(engine);
    scheduler.prepare(48000.0);
    scheduler.loadPatch(patch);
    p6::P6MidiRouter router;

    P6_CHECK(std::abs(engine.pitchBendRangeSemitones() - 2.0) < 1.0e-12);

    const std::array<std::uint8_t, 3> fullUp {0xE0, 0x7f, 0x7f};
    P6_CHECK(router.process(fullUp, patch, scheduler).consumed);
    P6_CHECK(std::abs(engine.pitchBendSemitones() - 2.0) < 1.0e-12);

    const std::array<std::uint8_t, 3> center {0xE0, 0x00, 0x40};
    P6_CHECK(router.process(center, patch, scheduler).consumed);
    P6_CHECK(std::abs(engine.pitchBendSemitones()) < 1.0e-12);

    const std::array<std::uint8_t, 3> fullDown {0xE0, 0x00, 0x00};
    P6_CHECK(router.process(fullDown, patch, scheduler).consumed);
    P6_CHECK(std::abs(engine.pitchBendSemitones() + 2.0) < 1.0e-12);

    P6_CHECK(router.process(fullUp, patch, scheduler).consumed);
    const std::array<std::uint8_t, 3> resetControllers {0xB0, 121, 0};
    P6_CHECK(router.process(resetControllers, patch, scheduler).consumed);
    P6_CHECK(std::abs(engine.pitchBendSemitones()) < 1.0e-12);
}

void testNrpnSelectionIsPerChannel()
{
    p6::P6PatchState patch; p6::P6Engine engine;engine.prepare(48000.,1);
    p6::P6PerformanceScheduler scheduler(engine);scheduler.prepare(48000.);p6::P6MidiRouter router;
    auto send=[&](int channel,int cc,int value){const std::array<std::uint8_t,3> m{static_cast<std::uint8_t>(0xB0+channel),static_cast<std::uint8_t>(cc),static_cast<std::uint8_t>(value)};return router.process(m,patch,scheduler);};
    send(0,99,0);send(0,98,45); // CH1 selects cutoff
    send(1,99,0);send(1,98,46); // CH2 selects resonance
    send(0,6,0);send(1,6,0);
    const auto a=send(0,38,70);const auto b=send(1,38,80);
    P6_CHECK(a.nrpnUpdate && a.nrpnUpdate->parameter==45);
    P6_CHECK(b.nrpnUpdate && b.nrpnUpdate->parameter==46);
    router.reset();P6_CHECK(!send(0,6,70).nrpnUpdate);
}

void testMidiInputChannelFilter()
{
    p6::P6PatchState patch;p6::P6Engine engine;engine.prepare(48000.,1);
    p6::P6PerformanceScheduler scheduler(engine);scheduler.prepare(48000.);p6::P6MidiRouter router;
    const std::array<std::uint8_t,3> ch1Note{0x90,60,100},ch2Note{0x91,64,100};
    const std::array<std::uint8_t,3> ch1Bend{0xE0,127,127},ch2Bend{0xE1,127,127};
    const std::array<std::uint8_t,1> clock{0xF8};
    router.setInputChannel(2,scheduler);P6_CHECK(router.inputChannel()==2);
    P6_CHECK(!router.process(ch1Note,patch,scheduler).consumed);P6_CHECK(engine.activeVoiceCount()==0);
    P6_CHECK(router.process(ch2Note,patch,scheduler).consumed);P6_CHECK(engine.activeVoiceCount()>0);
    P6_CHECK(!router.process(ch1Bend,patch,scheduler).consumed);P6_CHECK(router.pitchBendRaw14()==8192);
    P6_CHECK(router.process(ch2Bend,patch,scheduler).consumed);P6_CHECK(router.pitchBendRaw14()==16383);
    const auto events=router.recentMidiEvents();
    P6_CHECK(events[0].valid&&events[0].pitchBend&&events[0].channel==2&&events[0].value==16383&&!events[0].filtered);
    P6_CHECK(events[1].valid&&events[1].pitchBend&&events[1].channel==1&&events[1].value==16383&&events[1].filtered);
    P6_CHECK(router.process(clock,patch,scheduler).consumed);
    router.setInputChannel(1,scheduler);P6_CHECK(engine.activeVoiceCount()==0);P6_CHECK(router.pitchBendRaw14()==8192);
    P6_CHECK(!router.process(ch2Note,patch,scheduler).consumed);P6_CHECK(router.process(ch1Note,patch,scheduler).consumed);
    router.setInputChannel(0,scheduler);P6_CHECK(router.process(ch2Note,patch,scheduler).consumed);
}

void testOmniNoteOwnership()
{
    p6::P6PatchState patch;p6::P6Engine engine;engine.prepare(48000.,1);
    p6::P6PerformanceScheduler scheduler(engine);scheduler.prepare(48000.);p6::P6MidiRouter router;
    const std::array<std::uint8_t,3> on1{0x90,60,100},on2{0x91,60,80},off1{0x80,60,0},off2{0x81,60,0},off3{0x82,60,0};
    router.process(on1,patch,scheduler);router.process(on2,patch,scheduler);
    P6_CHECK(engine.activeVoiceCount()==1);P6_CHECK(engine.captureChordMemoryFromHeld());
    router.process(off3,patch,scheduler);P6_CHECK(engine.captureChordMemoryFromHeld());
    router.reset(); // Program reload resets NRPN but must retain held ownership.
    router.process(off1,patch,scheduler);P6_CHECK(engine.captureChordMemoryFromHeld());
    router.process(off2,patch,scheduler);P6_CHECK(!engine.captureChordMemoryFromHeld());
    router.process(on1,patch,scheduler);
    const std::array<std::uint8_t,3> panic{0xB0,120,0};router.process(panic,patch,scheduler);
    router.process(on2,patch,scheduler);P6_CHECK(engine.activeVoiceCount()==1);
}

void testSustainThresholdIsExactly64()
{
    p6::P6PatchState patch;
    p6::P6Engine engine;
    engine.prepare(48000.0, 1);
    p6::P6PerformanceScheduler scheduler(engine);
    scheduler.prepare(48000.0);
    p6::P6MidiRouter router;

    const std::array<std::uint8_t, 3> below {0xB0, 64, 63};
    const std::array<std::uint8_t, 3> at {0xB0, 64, 64};
    router.process(below, patch, scheduler);
    P6_CHECK(!engine.sustainPedal());
    router.process(at, patch, scheduler);
    P6_CHECK(engine.sustainPedal());
}

void testAllNotesOffRespectsDamper()
{
    p6::P6PatchState patch;
    const auto payloadBefore = patch.rawPayload;
    p6::P6Engine engine;
    engine.prepare(48000.0, 1);
    p6::P6PerformanceScheduler scheduler(engine);
    scheduler.prepare(48000.0);
    p6::P6MidiRouter router;

    const std::array<std::uint8_t, 3> noteOn {0x90, 60, 100};
    const std::array<std::uint8_t, 3> sustainOn {0xB0, 64, 127};
    const std::array<std::uint8_t, 3> allNotesOff {0xB0, 123, 0};
    const std::array<std::uint8_t, 3> sustainOff {0xB0, 64, 0};

    router.process(noteOn, patch, scheduler);
    router.process(sustainOn, patch, scheduler);
    P6_CHECK(router.process(allNotesOff, patch, scheduler).consumed);
    P6_CHECK(engine.sustainPedal());
    P6_CHECK(engine.sustainedVoiceCount() == 1);
    P6_CHECK(engine.activeVoiceCount() == 1);
    P6_CHECK(!engine.captureChordMemoryFromHeld());

    router.process(sustainOff, patch, scheduler);
    P6_CHECK(engine.sustainedVoiceCount() == 0);
    // Ordinary envelope release is allowed to remain active after pedal-up.
    P6_CHECK(patch.rawPayload == payloadBefore);
}

void testAllSoundOffIsImmediateButDoesNotResetControllers()
{
    p6::P6PatchState patch;
    const auto payloadBefore = patch.rawPayload;
    p6::P6Engine engine;
    engine.prepare(48000.0, 1);
    p6::P6PerformanceScheduler scheduler(engine);
    scheduler.prepare(48000.0);
    p6::P6MidiRouter router;

    const std::array<std::uint8_t, 3> noteOn {0x90, 64, 100};
    const std::array<std::uint8_t, 3> sustainOn {0xB0, 64, 127};
    const std::array<std::uint8_t, 3> allSoundOff {0xB0, 120, 0};

    router.process(noteOn, patch, scheduler);
    router.process(sustainOn, patch, scheduler);
    P6_CHECK(engine.activeVoiceCount() == 1);
    P6_CHECK(router.process(allSoundOff, patch, scheduler).consumed);
    P6_CHECK(engine.activeVoiceCount() == 0);
    P6_CHECK(engine.sustainedVoiceCount() == 0);
    // CC120 is not Reset All Controllers; Damper remains logically down until
    // CC64/CC121 changes it.
    P6_CHECK(engine.sustainPedal());
    P6_CHECK(patch.rawPayload == payloadBefore);
}

p6::P6PatchState makeLfoSyncPatch(bool sync)
{
    p6::P6PatchState patch;
    patch.rawPayload.fill(0);
    // Use a midrange free-running rate so phase advancement is easily visible.
    patch.rawParameters.push_back(p6::RawParameter{88, 100, 0.0f, true});
    patch.rawParameters.push_back(p6::RawParameter{90, 0, 0.0f, true});
    patch.rawParameters.push_back(p6::RawParameter{91, static_cast<std::uint16_t>(sync ? 1 : 0), 0.0f, true});
    return patch;
}

void advanceLfo(p6::P6PerformanceScheduler& scheduler, int samples = 256)
{
    for (int i = 0; i < samples; ++i)
        static_cast<void>(scheduler.process());
}

void testMidiClockJitterAndResume()
{
    for (int rate : {44100, 48000, 96000}) {
        p6::P6Clock clock;
        clock.prepare(rate);
        clock.setSyncMode(p6::ClockSyncMode::MidiClock);
        clock.setDivision(p6::ClockDivision::Sixteenth);
        clock.midiStart();
        clock.midiTimingClock();
        int pulses = 0;
        auto interval = [&](int samples) {
            for (int i = 0; i < samples; ++i) {
                const bool fired = clock.tick();
                P6_CHECK(fired == (i == 0 && pulses % 6 == 0));
            }
            ++pulses;
            clock.midiTimingClock();
        };
        const int nominal = rate / 50; // 125 BPM
        for (int i = 0; i < 16; ++i) interval(nominal);
        const int jitter = rate / 1000;
        for (int i = 0; i < 48; ++i) {
            interval(nominal + (i % 2 ? jitter : -jitter));
            P6_CHECK(std::abs(clock.bpm() - 125.) < 1.);
        }
        interval(2 * nominal); // One missing F8, no invented step or half tempo.
        P6_CHECK(clock.bpm() == 125.);
        interval(nominal);
        // The oldest short interval leaves the eight-period window first.
        const double expected = 125. * (8 * nominal) / (8 * nominal + jitter);
        P6_CHECK(std::abs(clock.bpm() - expected) < 1.e-9);
        interval(2 * nominal);
        interval(2 * nominal);
        P6_CHECK(clock.bpm() == 62.5);
        clock.midiStop();
        for (int i = 0; i < rate; ++i) P6_CHECK(!clock.tick());
        clock.midiContinue();
        clock.midiTimingClock();
        ++pulses; // The pending boundary was cleared by Stop.
        interval(nominal);
        P6_CHECK(clock.bpm() == 125.);
        clock.midiStop();
        for (int j = 0; j < 12; ++j) {
            for (int i = 0; i < nominal; ++i) P6_CHECK(!clock.tick());
            clock.midiTimingClock();
        }
        P6_CHECK(clock.bpm() == 125.);
        clock.midiStart();
        clock.midiTimingClock();
        pulses = 0;
        interval(2 * nominal);
        P6_CHECK(clock.bpm() == 62.5);
    }
}

void testLfoTempoTracking()
{
    for (const double rate : {44100., 48000., 96000.}) {
        p6::P6Engine engine;
        engine.prepare(rate, 2);
        p6::P6PerformanceScheduler scheduler(engine);
        scheduler.prepare(rate);
        auto patch = makeLfoSyncPatch(true);
        patch.rawParameters.push_back({167, 90, 0.f, true});
        scheduler.loadPatch(patch);
        const auto phase = [&] { return engine.lfoPhaseForDiagnostics(); };
        const auto checkRate = [&](double multiplier, int frames = 321) {
            const double before = phase();
            advanceLfo(scheduler, frames);
            const auto expected = std::fmod(before + frames * p6::rawLfoHz(100) * multiplier / rate, 1.);
            P6_CHECK(std::abs(phase() - expected) < 1.e-10);
        };
        checkRate(.75);
        double previous = phase();
        scheduler.setClockBpm(60.);
        P6_CHECK(phase() == previous);
        checkRate(.5);
        previous = phase();
        scheduler.alignToHostPpq(8., 150., true);
        P6_CHECK(phase() == previous);
        checkRate(1.25);
        previous = phase();
        scheduler.updatePatch(makeLfoSyncPatch(false));
        P6_CHECK(phase() == previous && scheduler.clock().bpm() == 150.);
        checkRate(1.);
        scheduler.updatePatch(patch);
        checkRate(1.25);
        scheduler.setClockSyncMode(p6::ClockSyncMode::MidiClock);
        scheduler.setMidiStartStopEnabled(true);
        scheduler.midiClockStart();
        scheduler.midiTimingClock();
        const int interval = static_cast<int>(rate / 30.);
        checkRate(1.25, interval);
        previous = phase();
        scheduler.midiTimingClock(); // 30 pulses/s at 24 PPQN = 75 BPM.
        P6_CHECK(phase() == previous);
        scheduler.updatePatch(patch);
        P6_CHECK(std::abs(scheduler.clock().bpm() - 75.) < 1.e-9);
        checkRate(.625);
        scheduler.loadPatch(patch);
        checkRate(.625);
        scheduler.setClockSyncMode(p6::ClockSyncMode::Internal);
        scheduler.updatePatch(patch);
        checkRate(.75);
        scheduler.setClockBpm(250.);
        checkRate(250./120., 48000);
    }
}

void testSyncedLfoResetsOnlyOnFirstPhysicalKey()
{
    p6::P6Engine engine;
    engine.prepare(48000.0, 1);
    p6::P6PerformanceScheduler scheduler(engine);
    scheduler.prepare(48000.0);
    auto patch = makeLfoSyncPatch(true);
    scheduler.loadPatch(patch);

    advanceLfo(scheduler);
    P6_CHECK(engine.lfoPhaseForDiagnostics() > 0.0);

    scheduler.noteOn(60, 1.0);
    P6_CHECK(engine.lfoPhaseForDiagnostics() == 0.0);

    advanceLfo(scheduler, 64);
    const double phaseWithFirstHeld = engine.lfoPhaseForDiagnostics();
    P6_CHECK(phaseWithFirstHeld > 0.0);

    // An overlapping additional key belongs to the same physical chord and
    // must not restart the synced LFO.
    scheduler.noteOn(64, 1.0);
    P6_CHECK(engine.lfoPhaseForDiagnostics() == phaseWithFirstHeld);

    scheduler.noteOff(60);
    scheduler.noteOff(64);
    advanceLfo(scheduler, 64);
    P6_CHECK(engine.lfoPhaseForDiagnostics() > 0.0);

    // After all physical keys are released, the next first key starts a new
    // synced-LFO cycle.
    scheduler.noteOn(67, 1.0);
    P6_CHECK(engine.lfoPhaseForDiagnostics() == 0.0);
}

void testMidiLfoRetriggerThroughScheduler()
{
    for (bool sync : {false, true}) {
        for (bool arp : {false, true}) {
            p6::P6Engine engine;
            engine.prepare(48000.0, 2);
            p6::P6PerformanceScheduler scheduler(engine);
            scheduler.prepare(48000.0);
            auto patch = makeLfoSyncPatch(sync);
            scheduler.loadPatch(patch);
            scheduler.setArpeggiatorEnabled(arp);
            p6::P6MidiRouter router;
            auto send = [&](std::uint8_t status, std::uint8_t key, std::uint8_t value) {
                const std::array<std::uint8_t, 3> msg{status, key, value};
                P6_CHECK(router.process(msg, patch, scheduler).consumed);
            };
            auto press = [&](std::uint8_t key, bool first) {
                advanceLfo(scheduler, 257);
                const double before = engine.lfoPhaseForDiagnostics();
                P6_CHECK(before > 0.0);
                send(0x90, key, 100);
                P6_CHECK(engine.lfoPhaseForDiagnostics() == (sync && first ? 0.0 : before));
            };
            press(60, true);
            press(60, false); // Duplicate note-on before release.
            press(64, false);
            send(0x80, 60, 0);
            send(0xb0, 64, 127);
            send(0x90, 64, 0); // Zero velocity releases the last physical key.
            press(60, true); // The pedal does not count as a physical key.
            send(0xb0, 64, 0);
            send(0x80, 60, 0);
            press(60, true);
        }
    }
}

void testUnsyncedLfoDoesNotResetOnFirstPhysicalKey()
{
    p6::P6Engine engine;
    engine.prepare(48000.0, 1);
    p6::P6PerformanceScheduler scheduler(engine);
    scheduler.prepare(48000.0);
    auto patch = makeLfoSyncPatch(false);
    scheduler.loadPatch(patch);

    advanceLfo(scheduler);
    const double phaseBefore = engine.lfoPhaseForDiagnostics();
    P6_CHECK(phaseBefore > 0.0);
    scheduler.noteOn(60, 1.0);
    P6_CHECK(engine.lfoPhaseForDiagnostics() == phaseBefore);
}

} // namespace

int main()
{
    testVersionedMailboxLastWriterWins();
    testVersionedMailboxClearIsAGenerationBarrier();
    testVersionedMailboxNeverRegressesAcrossThreads();
    testVersionedMailboxForcedInterleavings();
    testSustainSeparatesPhysicalKeysFromSoundingVoices();
    testSustainDoesNotExtendGeneratedNoteOwnership();
    testUnisonSustainReleasesAsOneStack();
    testMidiVolumeTransitionsAreContinuous();
    testMidiRouterPerformanceControllersStayOutOfPatch();
    testPitchWheelUsesFull14BitTravelAndRecentersOnReset();
    testNrpnSelectionIsPerChannel();
    testMidiInputChannelFilter();
    testOmniNoteOwnership();
    testSustainThresholdIsExactly64();
    testAllNotesOffRespectsDamper();
    testAllSoundOffIsImmediateButDoesNotResetControllers();
    testMidiClockJitterAndResume();
    testLfoTempoTracking();
    testSyncedLfoResetsOnlyOnFirstPhysicalKey();
    testUnsyncedLfoDoesNotResetOnFirstPhysicalKey();
    testMidiLfoRetriggerThroughScheduler();
    std::cout << "p6 v0.17 control-contract tests passed\n";
    return 0;
}
