#include "p6/P6ArpCharacter.h"
#include "p6/P6Engine.h"
#include "p6/P6PerformanceScheduler.h"
#include <cassert>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <new>
static std::atomic<bool> tracking{false};
static std::atomic<int> allocations{0};
void* operator new(std::size_t n){if(tracking)++allocations;if(auto*p=std::malloc(n))return p;throw std::bad_alloc();}
void operator delete(void*p) noexcept {std::free(p);}
void operator delete(void*p,std::size_t) noexcept {std::free(p);}
static void testTension()
{
 using namespace p6;
 for (auto mode : {ArpMode::Up,ArpMode::Down,ArpMode::UpDown,ArpMode::Random,ArpMode::Assign}) {
    P6Arpeggiator arp;
    arp.setMode(mode);
    for (int note : {60,64,67}) arp.noteOn(note,.8);
    auto reference=arp;
    P6ArpCharacter gates;
    P6ArpHarmony classic, high, repeat;
    high.setAmount(1);
    repeat.setAmount(1);
    int last=-1;
    tracking=true;
    for (int i=0;i<256;++i) {
        const int n=arp.next()->note;
        assert(reference.next()->note==n);
        (void)gates.next();
        assert(classic.play(n,arp,gates)==n);
        const int out=high.play(n,arp,gates);
        assert(out==repeat.play(n,arp,gates));
        assert(out>=0 && out<=127);
        if (i%2) assert(!(arp.pitchMask() & (1u<<(out%12))));
        else {
            assert(out==n);
            if (i) assert(std::abs(out-last)==1);
        }
        last=out;
    }
    tracking=false;
    assert(allocations==0);
    assert(high.key()==0);
 }
 P6Arpeggiator a;
 P6ArpCharacter gates;
 P6ArpHarmony h;
 h.setAmount(1);
 auto step=[&] {
    const int n=a.next()->note;
    (void)gates.next();
    return h.play(n,a,gates);
 };
 // An approach to G over C must adapt when the next chord is D minor.
 for (int n : {60,64,67}) a.noteOn(n,1);
 assert(step()==60);
 const int approach=step();
 a.clear();
 for (int n : {62,65,69}) a.noteOn(n,1);
 const int resolved=step();
 assert((a.pitchMask() & (1u<<(resolved%12))) && std::abs(resolved-approach)<=2);
 // Do not introduce an approach when the following gate is muted.
 a.clear(); h.restart(); gates.reset(); gates.setEnabled(true); gates.setMask(3);
 for (int n : {60,63,67}) a.noteOn(n,1);
 assert(step()==60 && step()==63 && h.key()==12);
 gates.setEnabled(false);
 for (int base : {0,120}) {
    a.clear(); h.restart();
    for (int n : {base,base+4,base+7}) a.noteOn(n,1);
    for (int i=0;i<32;++i) { const int n=step(); assert(n>=0 && n<=127); }
 }
 a.clear(); a.noteOn(72,1);
 h.restart();
 for(int i=0;i<32;++i) assert(step()==72);
 // In a stable triad the 32-phrase density schedule is reproducible.
 for (int level : {0,25,50,75,100}) {
    a.clear(); h.restart(); h.setAmount(level/100.0);
    for (int n : {60,64,67}) a.noteOn(n,1);
    int outside=0;
    for (int i=0;i<256;++i) outside += !(a.pitchMask() & (1u<<((step())%12)));
    assert(outside==128*level/100);
 }
 // G7 followed by C establishes the major tonic, even with E in the bass.
 a.clear(); h.restart();
 for (int n : {55,59,62,65}) a.noteOn(n,1);
 (void)step();
 a.clear();
 for (int n : {64,67,72}) a.noteOn(n,1);
 (void)step();
 assert(h.key()==0);
 h.setAmount(NAN);
 assert(h.key()==-1);
}

static void testSoundingTension()
{
    p6::P6Engine engine;
    engine.prepare(48000,1);
    p6::VoiceParams p;
    p.ampAttack=.001; p.ampRelease=.001; p.ampSustain=1;
    engine.setVoiceParams(p);
    p6::P6PerformanceScheduler s(engine);
    s.prepare(48000);
    s.setClockBpm(120);
    s.setClockDivision(p6::ClockDivision::Sixteenth);
    s.setArpBeatSync(true);
    s.setArpeggiatorEnabled(true);
    s.setArpTension(1);
    for (int n : {60,64,67}) s.noteOn(n);
    for (int expected : {60,66,67}) {
        for(int i=0;i<6000;++i) (void)s.process();
        assert(engine.activeVoiceCount()==1);
        const auto notes=engine.soundingNotes();
        assert(std::find(notes.begin(),notes.end(),expected)!=notes.end());
    }
    for (int n : {60,64,67}) s.noteOff(n);
    for(int i=0;i<6000;++i) (void)s.process();
    assert(engine.activeVoiceCount()==0);
}

// A block starting exactly one sample after beat six must wait for beat
// seven. That is the final beat of the phrase, so E must resolve to C.
static void testHostPhraseBoundary()
{
    using namespace p6;
    P6Engine engine;
    engine.prepare(48000,1);
    P6PerformanceScheduler scheduler(engine);
    scheduler.prepare(48000);
    scheduler.setArpBeatSync(true);
    scheduler.setArpeggiatorEnabled(true);
    scheduler.setClockDivision(ClockDivision::Quarter);
    scheduler.setArpPhrase(1,1,0);
    scheduler.setArpTension(1);
    for (int note : {64,67,72}) scheduler.noteOn(note,1);
    constexpr int samplesPerBeat = 24000;
    scheduler.alignToHostPpq(6.0 + 1.0/samplesPerBeat,120,true);
    for (int i=1; i<samplesPerBeat; ++i) (void)scheduler.process();
    assert(engine.activeVoiceCount()==0);
    (void)scheduler.process();
    const auto notes = engine.soundingNotes();
    assert(std::find(notes.begin(),notes.end(),60)!=notes.end());
}

static void testHostPhraseJump(double start, double destination, int key, int expected)
{
    using namespace p6;
    P6Engine engine;
    engine.prepare(48000,1);
    VoiceParams params;
    params.ampSustain = 1;
    params.ampRelease = .001;
    engine.setVoiceParams(params);
    P6PerformanceScheduler scheduler(engine);
    scheduler.prepare(48000);
    scheduler.setArpBeatSync(true);
    scheduler.setArpeggiatorEnabled(true);
    scheduler.setClockDivision(ClockDivision::Quarter);
    scheduler.setArpPhrase(1,1,1);
    scheduler.setArpTension(1);
    for (int note : {60,64,67}) scheduler.noteOn(note,1);

    // Flow plays C then F as an approach to G. Re-anchor every block,
    // including a short final block, as a host would during playback.
    for (int beat=0; beat<2; ++beat) {
        for (int offset=0; offset<24000; offset+=127) {
            scheduler.alignToHostPpq(start + beat + offset/24000.0,120,true);
            const int count = std::min(127,24000-offset);
            for (int i=0; i<count; ++i) (void)scheduler.process();
        }
    }
    const auto approach = engine.soundingNotes();
    assert(std::find(approach.begin(),approach.end(),65)!=approach.end());
    scheduler.setArpPhrase(1,key,1);
    scheduler.alignToHostPpq(destination,120,true);
    for (int i=0; i<2048; ++i) (void)scheduler.process();
    const auto notes = engine.soundingNotes();
    assert(engine.activeVoiceCount()==1);
    assert(std::find(notes.begin(),notes.end(),expected)!=notes.end());
}

static void testPhrases()
{
    using namespace p6;
    P6ArpHarmony h;
    for (int length=0; length<3; ++length) {
        const unsigned period=192u<<length;
        h.configure(1,1,length);
        h.locate(0);
        const double start=h.contour();
        h.advance(period*3/4);
        assert(h.contour()==1);
        // Automating through zero clears harmonic memory, but the phrase
        // clock must keep running while the transformation is bypassed.
        h.setAmount(1);
        h.setAmount(0);
        assert(h.velocityScale()==1);
        h.advance(period/4-24);
        h.setAmount(1);
        P6Arpeggiator chord;
        for (int n : {60,64,67}) chord.noteOn(n,1);
        assert(h.play(64,chord,P6ArpCharacter{})==60);
        h.advance(23);
        assert(h.contour()<start);
        h.advance(1);
        assert(h.contour()==start);
    }
    P6Arpeggiator arp;
    P6ArpCharacter gates;
    for (int n : {60,64,67}) arp.noteOn(n,1);
    for (int style=1; style<=3; ++style) {
        h.restart();
        h.configure(style,1,1);
        h.setAmount(1);
        h.locate(360);
        assert(h.play(67,arp,gates)%12==0);
        h.configure(style,8,1);
        assert(h.play(60,arp,gates)%12==7);
        h.setAmount(0);
        assert(h.play(64,arp,gates)==64 && h.velocityScale()==1);
    }
    // A fixed G major key admits F sharp as a diatonic approach to G.
    for (int key : {1,8}) {
        h.restart(); h.configure(1,key,1); h.setAmount(1);
        h.locate(288);
        arp.resetStep();
        (void)h.play(arp.next()->note,arp,gates);
        const auto approach=h.play(arp.next()->note,arp,gates);
        assert(approach==(key==1 ? 65 : 66));
    }
    // Muted gates consume clock time. The final quarter of the phrase
    // must land on C even if the first audible event would be E.
    P6Engine e;
    e.prepare(48000,1);
    VoiceParams p; p.ampSustain=1; p.ampRelease=.001; e.setVoiceParams(p);
    P6PerformanceScheduler s(e);
    s.prepare(48000);
    s.setArpBeatSync(true);
    s.setArpeggiatorEnabled(true);
    s.setClockDivision(ClockDivision::Quarter);
    s.setArpPhrase(1,1,0);
    s.setArpTension(1);
    s.setArpCharacterEnabled(true);
    s.setArpCharacterMask(128);
    for (int n : {60,64,67}) s.noteOn(n);
    s.alignToHostPpq(0,120,true);
    for(int i=0;i<7*24000;++i) (void)s.process();
    assert(e.activeVoiceCount()==0);
    (void)s.process();
    auto notes=e.soundingNotes();
    assert(std::find(notes.begin(),notes.end(),60)!=notes.end());
}

int main() {
 testHostPhraseBoundary();
 testHostPhraseJump(12,14,1,67); // Continuous playback resolves to G.
 testHostPhraseJump(12,15,1,60); // Seek to the final beat in C.
 testHostPhraseJump(28,15,1,60); // Loop back to the same cadence.
 testHostPhraseJump(28,15,5,64); // The destination key is now E major.
 testPhrases();
 testSoundingTension();
 testTension();
 p6::P6ArpCharacter c;c.reset();
 for(int i=0;i<64;i++){auto s=c.next();assert(s.play&&s.velocityScale==1.0&&s.index==i%8);}
 for(int count=0;count<=8;count++){const auto mask=p6::P6ArpCharacter::rhythmMask(count);int n=0;for(int i=0;i<8;i++)n+=(mask>>i)&1;assert(n==count);}
 c.reset();c.setEnabled(true);c.setMask(0x55);c.setMotion(1.0);c.setFreeze(true);
 double reference[8]{};
 tracking=true;
 for(int n=0;n<8000;n++){auto s=c.next();assert(s.play==((s.index%2)==0));if(n<8)reference[s.index]=s.velocityScale;else assert(reference[s.index]==s.velocityScale);}
 tracking=false;assert(allocations==0);
 c.setFreeze(false);bool changed=false;for(int i=0;i<16;i++){auto s=c.next();if(s.velocityScale!=reference[s.index])changed=true;}assert(changed);
 const auto savedSeed=c.variationSeed();
 p6::P6ArpCharacter restored;restored.reset();restored.setEnabled(true);restored.setMotion(1.0);restored.setFreeze(true);restored.restoreVariationSeed(savedSeed);
 c.setFreeze(true);
 for(int i=0;i<8;i++){const auto a=c.next(),b=restored.next();assert(a.index==b.index&&a.velocityScale==b.velocityScale);}
 c.setMotion(NAN);for(int i=0;i<8;i++)assert(c.next().velocityScale==1.0);
 p6::P6Engine engine;engine.prepare(48000,1);
 p6::VoiceParams p;p.osc1.level=.7;p.ampAttack=.001;p.ampRelease=.001;p.ampSustain=1.;engine.setVoiceParams(p);
 p6::P6PerformanceScheduler scheduler(engine);scheduler.prepare(48000);
 scheduler.setClockBpm(120);scheduler.setClockDivision(p6::ClockDivision::Sixteenth);
 scheduler.setArpCharacterEnabled(true);scheduler.setArpCharacterMask(0);
 scheduler.setArpeggiatorEnabled(true);scheduler.noteOn(60,.8);
 tracking=true;
 for(int i=0;i<7000;i++)(void)scheduler.process();
 tracking=false;assert(engine.activeVoiceCount()==0&&allocations==0);
 scheduler.setArpCharacterMask(255);
 for(int i=0;i<7000;i++)(void)scheduler.process();
 assert(engine.activeVoiceCount()>0);
 scheduler.noteOff(60);for(int i=0;i<7000;i++)(void)scheduler.process();
 assert(engine.activeVoiceCount()==0);
}
