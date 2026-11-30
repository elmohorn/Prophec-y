#include "CharacterFx.h"
#include "OutputStage.h"
#include "p6/SysexStream.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <vector>

struct Result {
    int preset{};
    int voices{};
    double peak{};
};
int main(int argc, char** argv)
{
    if (argc < 3) return 2;
    bool focused = false, referenceA = false, longChain = false, noStandardFx = false;
    int shard = 0, shards = 1, sampleRate = 48000, onlySlot = 0;
    for (int i=3;i<argc;++i) {
        const std::string argument=argv[i];
        if (argument=="--focus") focused=true;
        else if (argument=="--long-chain") longChain=true;
        else if (argument=="--no-standard-fx") noStandardFx=true;
        else if (argument=="--reference-a") referenceA=true;
        else if (argument=="--sample-rate" && i+1<argc) sampleRate=std::stoi(argv[++i]);
        else if (argument=="--only-slot" && i+1<argc) {
            const std::string slot=argv[++i];
            if (slot!="A" && slot!="B") return 2;
            onlySlot=slot=="A"?1:2;
        }
        else if (argument=="--shard" && i+2<argc) {
            shard=std::stoi(argv[++i]); shards=std::stoi(argv[++i]);
        } else return 2;
    }
    if(sampleRate<8000 || sampleRate>192000 || shards<1 || shard<0 || shard>=shards) return 2;
    const auto calibration = referenceA ? p6::referenceACandidateV09() : p6::MapperCalibration{};
    std::ifstream input(argv[1], std::ios::binary);
    std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(input), {}};
    const auto bank = p6::decodeP6SysexStream(bytes);
    if (bank.entries.size() != 500 || !bank.errors.empty()) return 3;
    std::ofstream output(argv[2]);
    if (!output) return 4;
    output << "preset,name,voices,velocity,unison,device,position,peak_dbfs,rms_dbfs,mono_loss_db,dc,finite\n";
    std::vector<Result> ranking;
    auto render = [&](int preset, int voices, double velocity, bool unison, int type, int position, int frames) {
        p6::P6Engine engine;
        engine.prepare(sampleRate,2);
        auto patch = bank.entries[preset].patch;
        for (auto& parameter : patch.rawParameters) {
            if ((noStandardFx && parameter.id == 135)
                || (onlySlot == 1 && parameter.id == 127)
                || (onlySlot == 2 && parameter.id == 119)) {
                parameter.raw = 0;
                parameter.normalized = 0.f;
            }
        }
        engine.loadPatch(patch, calibration);
        if (unison) engine.setUnison(true,0,6);
        p6plugin::CharacterFx character;
        character.prepare(sampleRate);
        p6plugin::CharacterState state;
        state.type=type;
        state.position=position;
        character.setState(state);
        engine.setCharacterInsert(&character, [](void* context,p6::StereoSample x) noexcept {
            return static_cast<p6plugin::CharacterFx*>(context)->process(x);
        }, character.beforeEffects());
        constexpr int notes[]{48,52,55,60,64,67};
        for (int i=0;i<voices;++i) engine.noteOn(notes[i],velocity);
        double peak=0,power=0,mono=0,dc=0;
        bool finite=true;
        const double gain=std::pow(10.,p6plugin::kNewMasterDb/20.);
        for (int frame=0;frame<frames;++frame) {
            if (frame==frames*3/4)
                for(int i=0;i<voices;++i) engine.noteOff(notes[i]);
            character.advanceRoute();
            auto x=engine.process();
            x.left*=gain*character.routeGain();
            x.right*=gain*character.routeGain();
            finite=finite&&std::isfinite(x.left)&&std::isfinite(x.right);
            peak=std::max({peak,std::abs(x.left),std::abs(x.right)});
            power+=(x.left*x.left+x.right*x.right)*.5;
            mono+=std::pow((x.left+x.right)*.5,2);
            dc+=(x.left+x.right)*.5;
        }
        auto db=[](double x){return 20.*std::log10(std::max(x,1.e-15));};
        output << preset << ',' << std::quoted(bank.entries[preset].patch.name) << ',' << voices << ','
               << velocity << ',' << unison << ',' << type << ',' << position << ','
               << db(peak) << ',' << db(std::sqrt(power/frames)) << ','
               << db(std::sqrt(mono/std::max(power,1.e-30))) << ',' << dc/frames << ',' << finite << '\n';
        output.flush();
        return peak;
    };
    if (longChain) {
        for(int type=0;type<7;++type)
            for(int position:{0,1})
                render(481,6,1.,false,type,position,sampleRate*10);
        return 0;
    }
    if (focused) {
        for (int preset : {209,451,456,481,486}) {
            const auto mapped = p6::mapPatchToDSP(bank.entries[preset].patch, calibration);
            std::cerr << preset << " " << bank.entries[preset].patch.name
                      << " volume=" << mapped.programVolume
                      << " ampAmount=" << mapped.voice.ampEnvAmount << '\n';
            render(preset,6,1.,false,0,1,sampleRate*10);
        }
        for (int type : {0,6})
            for (int position : {0,1})
                render(316,6,1.,false,type,position,sampleRate*10);
        return 0;
    }
    for(int preset=shard;preset<500;preset+=shards)
        for(int voices:{1,3,6})
            ranking.push_back({preset,voices,render(preset,voices,1.,false,0,1,48000)});
    std::sort(ranking.begin(),ranking.end(),[](auto a,auto b){return a.peak>b.peak;});
    std::vector<int> selected;
    for(auto result:ranking) {
        if(std::find(selected.begin(),selected.end(),result.preset)==selected.end())
            selected.push_back(result.preset);
        if(selected.size()==8)break;
    }
    for(int preset:selected)
        for(double velocity:{.25,1.})
            for(bool unison:{false,true})
                for(int type=1;type<7;++type)
                    for(int position:{0,1})
                        render(preset,unison?1:6,velocity,unison,type,position,sampleRate*2);
}
