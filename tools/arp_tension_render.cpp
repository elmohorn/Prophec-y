// Offline comparison. Writes interleaved stereo float32 at 48 kHz to stdout
// and the actual sounding MIDI pitches to stderr. Run on a little-endian host.
#include "p6/P6PerformanceScheduler.h"
#if defined(_WIN32)
#include <fcntl.h>
#include <io.h>
#endif
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <memory>

int main(int argc,char** argv)
{
    if(argc!=2 && argc!=5) return 2; // amount [style key lengthIndex]
#if defined(_WIN32)
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    const double amount=std::strtod(argv[1],nullptr);
    auto engine=std::make_unique<p6::P6Engine>();
    engine->prepare(48000,2);
    p6::VoiceParams p;
    p.osc1.level=.70;
    p.osc1.shape=.42;
    p.subLevel=.14;
    p.lowPass.cutoffControl=98;
    p.ampVelocity=argc==5;
    p.ampAttack=.006;
    p.ampDecay=.15;
    p.ampSustain=.32;
    p.ampRelease=.075;
    engine->setVoiceParams(p);
    p6::P6PerformanceScheduler s(*engine);
    s.prepare(48000);
    s.setClockBpm(120);
    s.setClockDivision(p6::ClockDivision::Eighth);
    s.setArpBeatSync(true);
    s.setArpeggiatorEnabled(true);
    s.setArpTension(amount);
    if(argc==5) s.setArpPhrase(std::atoi(argv[2]),std::atoi(argv[3]),std::atoi(argv[4]));
    constexpr int chords[][4]={{62,65,69,72},{59,62,65,67},{60,64,67,71},{57,60,64,67}};
    auto render=[&](int count) {
        for(int i=0;i<count;++i) {
            const auto sample=s.process();
            const float pair[]={float(sample.left),float(sample.right)};
            if(!std::isfinite(pair[0]) || !std::isfinite(pair[1]) ||
               std::fwrite(pair,sizeof(float),2,stdout)!=2) std::exit(1);
        }
    };
    std::fprintf(stderr,"amount,chord,step,midi\n");
    int index=0;
    for(const auto& chord:chords) {
        ++index;
        for(int note:chord) s.noteOn(note,.83);
        for(int step=0;step<8;++step) {
            render(12000);
            if(engine->activeVoiceCount()!=1) return 3;
            for(int n:engine->soundingNotes()) if(n>=0)
                std::fprintf(stderr,"%.3f,%d,%d,%d\n",amount,index,step+1,n);
        }
        for(int note:chord) s.noteOff(note);
    }
    // End on a played A so the last approach has a destination.
    s.noteOn(57,.83);
    render(12000);
    for(int n:engine->soundingNotes()) if(n>=0)
        std::fprintf(stderr,"%.3f,5,1,%d\n",amount,n);
    s.noteOff(57);
    render(36000);
    return engine->activeVoiceCount()==0 ? 0 : 4;
}
