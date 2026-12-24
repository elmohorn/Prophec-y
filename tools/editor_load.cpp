// Same timed workload for the standalone DSP and a Windows JUCE VST3 host.
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <exception>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
#ifdef P6_LOAD_VST3
#include <juce_audio_processors/juce_audio_processors.h>
#include <windows.h>
#include <timeapi.h>
#undef max
#undef min
#else
#include "CharacterFx.h"
#include "p6/P6PerformanceScheduler.h"
#endif

using Clock = std::chrono::steady_clock;
constexpr int rate = 48000, block = 128, blocks = 750;
constexpr double budget = 1e6 * block / rate;
constexpr int notes[]{48,52,55,60,64,67};
using Audio = std::array<float, 2 * block>;

#ifndef P6_LOAD_VST3
struct Render {
    p6::P6Engine engine;
    p6::P6PerformanceScheduler player{engine};
    p6plugin::CharacterFx fx;
    p6plugin::CharacterState state;
    Render(int type, bool, const char*) {
        engine.prepare(rate,2);
        player.prepare(rate);
        fx.prepare(rate);
        state.type = type;
        p6plugin::applyFactoryCharacterVoicings(state);
        fx.setState(state);
        engine.setCharacterInsert(&fx, [](void* ctx,p6::StereoSample x) noexcept {
            return static_cast<p6plugin::CharacterFx*>(ctx)->process(x);
        }, false);
    }
    void process(Audio& audio, bool start) {
        if (start) for (int note : notes) player.noteOn(note,.85);
        fx.setState(state);
        for (int i=0;i<block;++i) {
            fx.advanceRoute();
            auto x=player.process();
            audio[2*i]=float(x.left)*fx.routeGain();
            audio[2*i+1]=float(x.right)*fx.routeGain();
        }
    }
    void telemetry(float peak) {
        auto x=fx.telemetry();
        std::cout << "[" << peak << "," << x.inputRms << "," << x.changeRms << "," << x.active;
        for (auto v:x.device.values) std::cout << "," << v;
        if (x.type==5) for (auto v:x.device.wet) std::cout << "," << v;
        std::cout << "]" << std::endl;
    }
};
#else
#include "vst3_render.h"
#include "pitch_vst3.h"
#include "dsp25_vst3.h"
#include "dsp26_vst3.h"
#endif

struct Measurement {
    std::array<double,blocks> us{};
    std::vector<Audio> frames{blocks};
    int late{};
    float startupPeak{};
    void observeStartup(const Audio& audio) {
        for (float v:audio) {
            if (!std::isfinite(v)) throw std::runtime_error("Nonfinite startup sample");
            startupPeak=std::max(startupPeak,std::abs(v));
        }
    }
    void run(Render& render, bool playing, bool visible) {
#ifdef P6_LOAD_VST3
        observeStartup(render.firstBlock); // Includes the host parameter flush.
#endif
        const auto origin=Clock::now();
        Audio warm{};
        int tick=0;
        for (int n=-150; n<blocks; ++n) {
            auto& audio=n<0 ? warm : frames[n];
            const auto start=Clock::now();
            render.process(audio, playing && n==-150);
            const auto end=Clock::now();
            if (n<0) observeStartup(audio);
            else {
                us[n]=std::chrono::duration<double,std::micro>(end-start).count();
                late+=us[n]>budget;
            }
            if (visible && (n+150)*block*20 >= tick*rate) {
                float peak=0;
                for (float v:audio) peak=std::max(peak,std::abs(v));
                render.telemetry(peak);
                ++tick;
            }
            std::this_thread::sleep_until(origin+std::chrono::microseconds((n+151)*block*1000000LL/rate));
        }
    }
    void save(const char* path) {
        std::sort(us.begin(),us.end());
        double peak=0;
        std::ofstream out(path,std::ios::binary);
        out.exceptions(std::ios::failbit|std::ios::badbit);
        for (const auto& frame:frames) {
            for (float v:frame) {
                if (!std::isfinite(v)) throw std::runtime_error("Nonfinite sample");
                peak=std::max(peak,std::abs(double(v)));
            }
            out.write(reinterpret_cast<const char*>(frame.data()),frame.size()*sizeof(float));
        }
        out.close();
        std::cout << "RESULT " << us[374] << "," << us[742] << "," << us.back()
                  << "," << late << "," << startupPeak << "," << peak << std::endl;
    }
};

int main(int argc,char** argv) try {
#ifdef P6_LOAD_VST3
    if(argc==3 && std::string(argv[1])=="--pitch") return pitchSweep(argv[2]);
    if(argc==4 && std::string(argv[1])=="--dsp25") return dsp25::windowsRun(argv[2],argv[3]);
#endif
    if(argc!=6 && argc!=7) return 2;
    const int type=std::stoi(argv[1]);
    const bool visible=std::stoi(argv[2])!=0, playing=std::stoi(argv[3])!=0;
    if(type<1 || type>6) return 2;
#ifdef P6_LOAD_VST3
    juce::ScopedJuceInitialiser_GUI gui;
    struct TimerResolution {
        TimerResolution() { timeBeginPeriod(1); }
        ~TimerResolution() { timeEndPeriod(1); }
    } timerResolution;
    if(argc==7 && std::string(argv[6])=="--dsp26")
        return dsp26::run(type,visible,std::stoi(argv[3]),argv[4],argv[5]);
#endif
    auto render=std::make_unique<Render>(type,visible,argv[5]);
    auto measurement=std::make_unique<Measurement>();
    std::cout << "READY" << std::endl;
    std::atomic<bool> done{};
    std::exception_ptr failure;
    std::thread worker([&]{
        try {
            std::string line;
            if (!std::getline(std::cin,line) || line!="GO") throw std::runtime_error("Missing GO");
            measurement->run(*render,playing,visible);
#ifdef P6_LOAD_VST3
            if (visible) {
                std::cout << "FINISHED" << std::endl;
                if (!std::getline(std::cin,line) || line!="ACK") throw std::runtime_error("Missing ACK");
            }
#endif
        } catch (...) { failure=std::current_exception(); }
        done=true;
    });
#ifdef P6_LOAD_VST3
    while (!done) juce::MessageManager::getInstance()->runDispatchLoopUntil(10);
#endif
    worker.join();
    if(failure) std::rethrow_exception(failure);
    measurement->save(argv[4]);
    return 0;
} catch(const std::exception& e) { std::cerr << e.what() << std::endl; return 1; }
