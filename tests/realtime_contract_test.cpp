#include "p6/P6Engine.h"
#include "p6/RealtimeSysexDecoder.h"
#include "p6/P6Effects.h"
#include "p6/P6MidiRouter.h"
#include "p6/P6PerformanceScheduler.h"
#include "p6/ParameterMapper.h"
#include "p6/ProgramLayout.h"
#include "p6/VersionedEditMailbox.h"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <new>

namespace {
std::atomic<bool> gTrackAllocations {false};
std::atomic<std::size_t> gAllocationCount {0};

void recordAllocation() noexcept
{
    if (gTrackAllocations.load(std::memory_order_relaxed))
        gAllocationCount.fetch_add(1, std::memory_order_relaxed);
}

void* allocateRaw(std::size_t size) noexcept
{
    return std::malloc(size == 0 ? 1 : size);
}
} // namespace

void* operator new(std::size_t size)
{
    recordAllocation();
    if (void* p = allocateRaw(size))
        return p;
    throw std::bad_alloc();
}

void* operator new[](std::size_t size)
{
    return ::operator new(size);
}

void* operator new(std::size_t size, const std::nothrow_t&) noexcept
{
    recordAllocation();
    return allocateRaw(size);
}

void* operator new[](std::size_t size, const std::nothrow_t& tag) noexcept
{
    return ::operator new(size, tag);
}

void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { std::free(p); }
void operator delete[](void* p, const std::nothrow_t&) noexcept { std::free(p); }

namespace {

[[noreturn]] void fail(const char* expression, int line)
{
    std::cerr << "CHECK failed at line " << line << ": " << expression << '\n';
    std::exit(1);
}

#define P6_CHECK(expr) do { if (!(expr)) fail(#expr, __LINE__); } while (false)

class AllocationScope {
public:
    AllocationScope()
    {
        gAllocationCount.store(0, std::memory_order_relaxed);
        gTrackAllocations.store(true, std::memory_order_release);
    }

    ~AllocationScope()
    {
        gTrackAllocations.store(false, std::memory_order_release);
    }

    std::size_t count() const noexcept
    {
        return gAllocationCount.load(std::memory_order_acquire);
    }
};

void testRealtimeSysexDecoder() {
    p6::P6PatchState patch;
    for(std::size_t i=0;i<patch.rawPayload.size();++i)patch.rawPayload[i]=static_cast<std::uint8_t>((i*73+17)&255);
    const auto program=p6::SysexCodec::encodeProgramDump(patch,3,42);
    const auto edit=p6::SysexCodec::encodeEditBuffer(patch);
    p6::RealtimeSysexPayload out;
    { AllocationScope guard;
      P6_CHECK(p6::decodeRealtimeSysex(program,out));P6_CHECK(guard.count()==0); }
    P6_CHECK(out.bytes==patch.rawPayload && out.bank==3 && out.program==42);
    P6_CHECK(p6::decodeRealtimeSysex(edit,out));
    P6_CHECK(out.bytes==patch.rawPayload && out.bank==-1 && out.program==-1);
    const auto before=out;
    auto invalid=program;invalid[25]=0x80;
    P6_CHECK(!p6::decodeRealtimeSysex(invalid,out));
    P6_CHECK(out.bytes==before.bytes && out.bank==before.bank && out.program==before.program);
    invalid=program;invalid[4]=0x10;P6_CHECK(!p6::decodeRealtimeSysex(invalid,out));
    invalid=program;invalid.pop_back();P6_CHECK(!p6::decodeRealtimeSysex(invalid,out));
}

void testCoreRealtimePathDoesNotAllocateAfterPrepare()
{
    p6::P6PatchState patch;
    patch.rawPayload.fill(0);
    patch.rawParameters.reserve(1024);
    p6::populateRawParametersFromPayload(patch);

    p6::P6Engine engine;
    engine.prepare(48000.0, 2);
    p6::P6PerformanceScheduler scheduler(engine);
    scheduler.prepare(48000.0);
    scheduler.loadPatch(patch);
    p6::P6MidiRouter router;

    const std::array<std::uint8_t, 3> noteOn {0x90, 60, 100};
    const std::array<std::uint8_t, 3> noteOff {0x80, 60, 0};
    const std::array<std::uint8_t, 3> modWheel {0xB0, 1, 80};
    const std::array<std::uint8_t, 3> sustainOn {0xB0, 64, 127};
    const std::array<std::uint8_t, 3> sustainOff {0xB0, 64, 0};
    const std::array<std::uint8_t, 3> pitchBend {0xE0, 0, 80};
    const std::array<std::uint8_t, 3> nrpnMsb {0xB0, 99, 0};
    const std::array<std::uint8_t, 3> nrpnLsb {0xB0, 98, 45};
    const std::array<std::uint8_t, 3> dataMsb {0xB0, 6, 80};

    router.process(noteOn, patch, scheduler);
    for (int i = 0; i < 64; ++i)
        static_cast<void>(scheduler.process());
    router.process(noteOff, patch, scheduler);
    router.process(nrpnMsb, patch, scheduler);
    router.process(nrpnLsb, patch, scheduler);
    router.process(dataMsb, patch, scheduler);

    std::size_t allocations = 0;
    {
        AllocationScope guard;
        for (int block = 0; block < 128; ++block)
        {
            router.process(noteOn, patch, scheduler);
            router.process(modWheel, patch, scheduler);
            router.process(pitchBend, patch, scheduler);
            router.process(sustainOn, patch, scheduler);
            router.process(noteOff, patch, scheduler);

            router.process(nrpnMsb, patch, scheduler);
            router.process(nrpnLsb, patch, scheduler);
            router.process(dataMsb, patch, scheduler);

            for (int sample = 0; sample < 64; ++sample)
                static_cast<void>(scheduler.process());
            router.process(sustainOff, patch, scheduler);
        }
        allocations = guard.count();
    }

    P6_CHECK(allocations == 0);
}

void testPreparedActiveEffectsDoNotAllocate()
{
    p6::P6Effects effects;
    effects.prepare(48000.0);

    const std::array<p6::P6EffectSlotSettings, 4> activeFamilies{{
        {p6::P6EffectType::BbdDelay, 0.7, 0.18, 0.6},
        {p6::P6EffectType::Phaser1, 0.8, 0.9, 0.7},
        {p6::P6EffectType::Flanger1, 0.8, 0.4, 0.8},
        {p6::P6EffectType::Hall, 0.6, 0.65, 0.5},
    }};

    p6::P6EffectsSettings settings;
    settings.enabled = true;
    settings.a = activeFamilies[0];
    settings.b = {p6::P6EffectType::Plate, 0.35, 0.5, 0.4};
    effects.setSettings(settings);

    for (const auto family : activeFamilies) {
        settings.a = family;
        effects.setSettings(settings);
        for (int i = 0; i < 512; ++i)
            static_cast<void>(effects.process(0.1, -0.1));
    }

    std::size_t allocations = 0;
    {
        AllocationScope guard;
        for (int block = 0; block < 128; ++block) {
            settings.a = activeFamilies[static_cast<std::size_t>(block) % activeFamilies.size()];
            effects.setSettings(settings);
            for (int sample = 0; sample < 64; ++sample) {
                const double x = (sample & 1) ? 0.15 : -0.12;
                static_cast<void>(effects.process(x, -x));
            }
        }
        effects.clearRealtimeState();
        allocations = guard.count();
    }

    P6_CHECK(allocations == 0);
}

void testChordRecognitionDoesNotAllocate()
{
    p6::P6Arpeggiator arp;
    std::size_t matches = 0, allocations = 0;
    {
        AllocationScope guard;
        for (int root = 48; root < 60; ++root) {
            arp.clear();
            arp.noteOn(root, 1);
            arp.noteOn(root + 4, 1);
            arp.noteOn(root + 7, 1);
            matches += arp.analyzeChord().count;
        }
        allocations = guard.count();
    }
    P6_CHECK(matches == 12 && allocations == 0);
}

void testMailboxRealtimeOperationsDoNotAllocate()
{
    p6::VersionedEditMailbox<16> mailbox;
    std::size_t allocations = 0;
    {
        AllocationScope guard;
        for (int i = 0; i < 1000; ++i) {
            const auto index = static_cast<std::size_t>(i % 16);
            static_cast<void>(mailbox.publishMidi(index, static_cast<std::uint16_t>(i % 128)));
            static_cast<void>(mailbox.takeCanonicalIfLatest(index));
            static_cast<void>(mailbox.takeMirrorIfLatest(index));
            static_cast<void>(mailbox.markHost(index));
            if (i % 100 == 0) mailbox.clear();
        }
        allocations = guard.count();
    }
    P6_CHECK(allocations == 0);
}

} // namespace

int main()
{
    testRealtimeSysexDecoder();
    testCoreRealtimePathDoesNotAllocateAfterPrepare();
    testPreparedActiveEffectsDoNotAllocate();
    testChordRecognitionDoesNotAllocate();
    testMailboxRealtimeOperationsDoNotAllocate();
    std::cout << "p6 v0.18 realtime allocation contract passed\n";
    return 0;
}
