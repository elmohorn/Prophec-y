// Offline end-insert comparison. Replay the same samples through every device.
// Arguments: factory.syx omom.syx output-directory. Output is stereo float32.
#include "CharacterFx.h"
#include "FactoryVoicing.h"
#include "p6/SysexStream.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <vector>
using namespace p6plugin;

static auto readBank(const char* path)
{
    std::ifstream input(path,std::ios::binary);
    std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(input),{}};
    return p6::decodeP6SysexStream(bytes);
}

int main(int argc,char** argv)
{
    if(argc!=4)return 2;
    const auto factory=readBank(argv[1]), omom=readBank(argv[2]);
    if(factory.entries.size()!=500 || omom.entries.size()!=270 ||
       !factory.errors.empty() || !omom.errors.empty())return 3;
    std::filesystem::create_directories(argv[3]);
    constexpr int rate=48000;
    std::vector<p6::StereoSample> source(rate*3);
    std::array<std::ofstream,7> outputs;
    for(int t=0;t<=6;++t)
        outputs[t].open(std::filesystem::path(argv[3])/(std::to_string(t)+".raw"),std::ios::binary);
    // Four basses, four leads, eight chords, then four Old Men of MIDI patches.
    constexpr int slots[]{4,24,34,86,7,20,164,200,5,26,95,167,0,40,115,262,0,1,5,14};
    for(int i=0;i<20;++i){
        auto patch=(i<16?factory:omom).entries[slots[i]].patch;
        if(i>=16)voiceBundledPreset("sequential-omom",patch);
        p6::P6Engine engine;
        engine.prepare(rate,2);
        engine.loadPatch(patch,p6::MapperCalibration{});
        const int note=i<4||i==16?45:i<8||i==17||i==18?60:48;
        engine.noteOn(note,.81);
        if(note==48){engine.noteOn(52,.81);engine.noteOn(55,.81);}
        for(auto& x:source)x=engine.process();
        for(int type=0;type<=6;++type){
            CharacterFx fx;
            fx.prepare(rate);
            CharacterState state;
            applyFactoryCharacterVoicings(state);
            state.type=type;
            state.autoLevel=state.matchedLevel=true;
            fx.setState(state);
            for(auto x:source){
                fx.advanceRoute();
                const auto y=fx.process(x);
                const float pair[]{float(y.left),float(y.right)};
                if(!std::isfinite(pair[0])||!std::isfinite(pair[1]))return 4;
                outputs[type].write(reinterpret_cast<const char*>(pair),sizeof pair);
            }
        }
    }
    for(auto& file:outputs)if(!file.flush())return 5;
}
