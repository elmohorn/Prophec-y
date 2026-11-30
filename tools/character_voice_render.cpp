// Offline diagnostic. Read normalized host parameter edits as "id value" pairs.
#include "CharacterFx.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <numbers>
#include <vector>

int main(int argc, char** argv)
{
    if (argc != 4) return 2;
    using namespace p6plugin;
    const int type = std::stoi(argv[1]);
    if (type < 0 || type >= kCharacterTypes) return 2;
    CharacterState state;
    state.type = type;
    std::string id;
    float value;
    while (std::cin >> id >> value) {
        bool found = false;
        auto assign = [&](const auto& ids, auto& controls) {
            for (size_t i=0; i<ids.size(); ++i)
                if (id == ids[i]) { controls[i]=value; found=true; }
        };
        assign(kTubeIDs,state.tube);
        assign(kRotaryIDs,state.rotary);
        for (size_t i=0;i<state.custom.size();++i) assign(kCustomIDs[i],state.custom[i]);
        if (id == kPlasmaModeID) { state.plasmaMode=std::lround(value); found=true; }
        if (!found || !std::isfinite(value) || value<0 || value>1) return 3;
    }
    constexpr int rate=48000;
    for (const std::string source : {"bass","lead","chord","pad","tone","pair"}) {
        p6::P6Engine engine;
        engine.prepare(rate,2);
        p6::VoiceParams voice;
        voice.osc1.shape = source=="bass" ? .32 : .74;
        voice.ampRelease = source=="pad" ? 1.4 : .14;
        voice.ampAttack = source=="pad" ? .45 : .004;
        voice.sync = source=="lead";
        voice.osc1.semitones = voice.sync ? 12 : 0;
        if (source=="pad") {
            voice.polyMod.osc2Amount=.18;
            voice.polyMod.osc1PulseWidthAmount=.35;
            engine.setPanSpread(.65);
        }
        engine.setVoiceParams(voice);
        const int root=source=="bass"?36:source=="lead"?72:48;
        std::vector<int> notes{root};
        if(source=="chord" || source=="pad") notes={root,root+7,root+10,root+14};
        CharacterFx fx;
        fx.prepare(rate);
        fx.setState(state);
        const std::string filename=source+"-"+argv[1]+"-"+argv[2]+".f32";
        std::ofstream out(std::filesystem::path(argv[3])/filename,std::ios::binary);
        for(int n=0;n<rate*4;++n) {
            if(n==0) for(int note:notes) engine.noteOn(note,.8);
            if(n==rate && source=="lead") {
                voice.osc1.shape=.93;
                engine.setVoiceParams(voice);
            }
            if(n==rate*2) for(int note:notes) engine.noteOff(note);
            auto x=engine.process();
            x.left*=.20; x.right*=.20;
            if(source=="tone" || source=="pair") {
                const double phase=2*std::numbers::pi*n/rate;
                const double signal=.18*std::sin(220*phase)+(source=="pair"?.12*std::sin(337*phase):0.);
                x.left=x.right=n<rate*2?signal:0.;
            }
            fx.advanceRoute();
            auto y=fx.process(x);
            const float frame[]{float(y.left*fx.routeGain()),float(y.right*fx.routeGain())};
            if (n==rate*5/4 && std::string(argv[2])=="voice" && source=="lead") {
                const auto telemetry = fx.telemetry();
                std::ofstream snapshot(std::filesystem::path(argv[3])/(filename+".telemetry"));
                snapshot << telemetry.inputRms << ' ' << telemetry.changeRms;
                for (float v:telemetry.device.values) snapshot << ' ' << v;
                for (float v:telemetry.device.wet) snapshot << ' ' << v;
            }
            if(!std::isfinite(frame[0]) || !std::isfinite(frame[1])) return 4;
            out.write(reinterpret_cast<const char*>(frame),sizeof(frame));
        }
        if(!out) return 5;
    }
}
