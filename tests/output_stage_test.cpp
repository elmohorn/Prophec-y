#include "OutputStage.h"
#include "PluginStateCodec.h"
#include <iostream>
#include <limits>
#define CHECK(x) do{if(!(x)){std::cerr<<"failed: " #x <<" line "<<__LINE__<<'\n';return 1;}}while(false)
int main()
{
    using namespace p6plugin;
    for(double rate:{44100.,48000.,96000.,192000.}) {
        OutputStage stage;stage.prepare(rate,0);
        auto x=stage.process(.125f,-.75f);CHECK(x[0]==.125f&&x[1]==-.75f);
        stage.setDecibels(-18);float previous=1;
        for(int i=0;i<static_cast<int>(rate*.02);++i){auto y=stage.process(1,-1);CHECK(y[0]<=previous&&y[0]>0);CHECK(y[0]==-y[1]);previous=y[0];}
        const float gain=std::pow(10.f,-18.f/20.f);CHECK(std::abs(previous-gain)<1.e-6f);
        stage.prepare(rate,kNewMasterDb);
        // Six held notes at full velocity in Alien Rainforest measured +26.47 dBTP before Master.
        constexpr float hotProgramDb=26.47f;
        const float hot=std::pow(10.f,hotProgramDb/20.f);x=stage.process(hot,-hot);
        const float outputDb=20.f*std::log10(x[0]);
        CHECK(std::abs(outputDb-(hotProgramDb+kNewMasterDb))<.001f);
        CHECK(outputDb<=-2.f);CHECK(stage.readings().clips==12);
        stage.prepare(rate,0);stage.process(1.1f,-1.2f);CHECK(stage.readings().clips==15);
        stage.beginBlock();stage.process(.1f,.2f);CHECK(stage.readings().clips==0);
        // Calibration scales both channels after FX, including below the
        // Master's minimum, and uses the normal ramp when changing presets.
        stage.prepare(rate,-60.f,20);
        x=stage.process(.5f,-.25f);
        CHECK(std::abs(x[0]-.5f*std::pow(10.f,-62.f/20.f))<1.e-9f);
        CHECK(x[1]==-.5f*x[0] && stage.readings().prePeak[0]==.5f);
        stage.setDecibels(-60.f,0);
        previous=x[0];
        for(int i=0;i<static_cast<int>(rate*.02);++i){
            x=stage.process(.5f,-.25f);
            CHECK(x[0]>=previous && x[0]-previous<1.e-6f && x[1]==-.5f*x[0]);
            previous=x[0];
        }
        CHECK(std::abs(previous-.0005f)<1.e-9f);
        // Linked gain, no attack latency, independent of block partitioning.
        OutputStage guard, split;
        for (auto* g : {&guard,&split}) {
            g->prepare(rate,0);
            g->setProtection(true);
            CHECK(g->process(.125f,-.75f)[1]==-.75f);
            const auto hit=g->process(-2.f,8.f);
            CHECK(hit[1]==kSafetyPeak && hit[0]==-.25f*hit[1]);
            CHECK(g->readings().clips==12);
        }
        float last=0;
        for(int i=0;i<static_cast<int>(rate/2);++i) {
            if(i%17==0) split.beginBlock();
            const auto y=guard.process(.5f,-.25f);
            CHECK(y==split.process(.5f,-.25f));
            CHECK(y[0]>=last && y[0]<=.5f && y[1]==-.5f*y[0]);
            if(i<int(rate*.025)) CHECK(y[0]==kSafetyPeak/16);
            last=y[0];
        }
        CHECK(last==.5f);
        CHECK(guard.process(std::numeric_limits<float>::infinity(),.25f)[1]==.25f);
        guard.process(4,0);
        guard.setProtection(false);
        CHECK(guard.process(1,0)[0]<.5f);
        for(int i=0;i<int(rate*.02);++i) guard.process(1,0);
        CHECK(guard.process(4,0)[0]==4);
        guard.setProtection(true);
        CHECK(guard.process(4,0)[0]==kSafetyPeak);
        guard.prepare(rate,0);
        CHECK(guard.process(.5f,0)[0]==.5f);
        // RMS is amplitude-correct and independent of block boundaries.
        OutputStage a,b;a.prepare(rate,0);b.prepare(rate,0);
        for(int i=0;i<static_cast<int>(rate);++i){const float sine=std::sin(static_cast<float>(i)*2.f*3.14159265f*1000.f/static_cast<float>(rate));a.process(sine,.5f*sine);if(i%17==0)b.beginBlock();b.process(sine,.5f*sine);}
        CHECK(std::abs(a.readings().rms[0]-.7071f)<.003f);CHECK(a.readings().rms==b.readings().rms);
    }
    WrapperState state;CHECK(state.masterOutputDb==kNewMasterDb);
    for (int bits=0;bits<16;++bits) {
        state.extras[6]=static_cast<std::uint8_t>(bits);
        WrapperState saved;
        CHECK(decodeState(encodeState(state),saved));
        CHECK(saved.extras[6]==bits);
        CHECK(bool(saved.extras[6]&kProtectionBit)==(bits>=8));
    }
    state.extras[6]=0;
    state.masterOutputDb=-23.4f;auto bytes=encodeState(state);
    WrapperState decoded;CHECK(decodeState(bytes,decoded));CHECK(std::abs(decoded.masterOutputDb+23.4f)<1.e-4f);
    for(int version:{1,2}) {
        auto legacy=bytes;legacy[4]=static_cast<std::uint8_t>(version);legacy.resize(version==1?kV1StateBytes:kV2StateBytes);
        decoded.masterOutputDb=-60;CHECK(decodeState(legacy,decoded));CHECK(decoded.masterOutputDb==0);
    }
    auto invalid=bytes;invalid[kV5StateBytes]=127;CHECK(!decodeState(invalid,decoded));CHECK(decoded.masterOutputDb==0);
    invalid=bytes;invalid[kV2StateBytes]=1;invalid[kV2StateBytes+1]=0;CHECK(!decodeState(invalid,decoded));
    for(int channel=0;channel<=16;++channel){state.midiInputChannel=static_cast<std::uint8_t>(channel);const auto encoded=encodeState(state);CHECK(decodeState(encoded,decoded));CHECK(decoded.midiInputChannel==channel);}

    for(std::size_t n=0;n<bytes.size();++n)CHECK(!decodeState(std::span<const std::uint8_t>(bytes.data(),n),decoded));
    std::cout<<"Master: unity migration, factory headroom, ramp timing, stereo RMS and state codec verified\n";
}
