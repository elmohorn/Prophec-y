#include "TubeMeter.h"
#include "TubeHeadroom.h"
#include "CharacterFx.h"
#include "CustomCharacter.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <new>
#include <vector>

static thread_local bool counting=false;
static thread_local int allocations=0;
void* operator new(std::size_t n) { if(counting)++allocations;if(auto* p=std::malloc(n?n:1))return p;throw std::bad_alloc(); }
void* operator new[](std::size_t n) { return ::operator new(n); }
void operator delete(void* p) noexcept {std::free(p);}
void operator delete[](void* p) noexcept {std::free(p);}
void operator delete(void* p,std::size_t) noexcept {std::free(p);}
void operator delete[](void* p,std::size_t) noexcept {std::free(p);}
#define CHECK(x) do{if(!(x)){std::cerr<<"failed: " #x <<" line "<<__LINE__<<'\n';return 1;}}while(false)

static p6::StereoSample insert(void* p,p6::StereoSample x) noexcept
{ return static_cast<p6plugin::CharacterFx*>(p)->process(x); }
static p6::StereoSample scale(void*,p6::StereoSample x) noexcept {return {x.left*2,x.right*2};}

int main()
{
    {
        p6plugin::TubeMeter meter;
        meter.prepare(48000);
        for(int i=0;i<9600;++i){
            double x=.3*std::sin(i*.041);
            meter.push({x,-x},{2*x,-2*x});
        }
        CHECK(std::abs(meter.body-4.f)<.001f && meter.level==4.f && meter.crest==1.f);
        for(int i=0;i<9600;++i)meter.push({},{});
        CHECK(meter.body==0 && meter.level==0 && meter.crest==0);
    }
    // The gain pair must be transparent without the nonlinear stage, even
    // as the input changes and the oversampler's delay wraps around.
    for(double rate:{44100.,48000.,96000.}) {
        p6plugin::TubeHeadroom h;
        h.prepare(rate);
        constexpr int lag=29;
        double original[512][2]{};
        for(int n=0;n<12000;++n){
            float l=static_cast<float>((n<6000?3.:.05)*std::sin(n*.017));
            float r=static_cast<float>(.1*std::cos(n*.031));
            original[n%512][0]=l;
            original[n%512][1]=r;
            h.input(l,r,n%512);
            static double delayed[512][2]{};
            delayed[n%512][0]=l;
            delayed[n%512][1]=r;
            if(n<lag)continue;
            const auto index=(n-lag)%512;
            for(int c=0;c<2;++c)
                CHECK(std::abs(h.post(delayed[index][c]*h.restore[index],c)-original[index][c])<1.e-6);
        }
    }
    {
        p6plugin::CharacterState s;
        p6plugin::applyFactoryCharacterVoicings(s);
        s.type=1;
        s.tube[5]=1.f;
        s.matchedLevel=s.autoLevel=true;
        p6plugin::CharacterFx fx;
        fx.prepare(48000);
        fx.setState(s);
        for(int n=0;n<48000;++n){
            fx.advanceRoute();
            const double x=2.*std::sin(n*.041);
            auto y=fx.process({x,x});
            CHECK(std::isfinite(y.left) && std::abs(y.left-y.right)<1.e-6);
        }
        const auto t=fx.telemetry();
        CHECK(t.device.values[4]==1 && t.device.values[3]>1.1f);
        CHECK(t.device.values[0]>0 && t.device.values[1]==t.outputRms && t.device.values[2]>0);
        s.bypass=true;
        fx.setState(s);
        for(int n=0;n<1200;++n){fx.advanceRoute();fx.process({.1,-.1});}
        CHECK(!fx.telemetry().active && fx.telemetry().device.values[2]==1.f);
    }
    for (double rate : {44100.,48000.,96000.}) {
        for (float bias : {0.f,p6plugin::kFactoryCustom[3][3],1.f}) {
            p6plugin::CharacterFx fx;
            fx.prepare(rate);
            p6plugin::CharacterState state;
            state.type=5;
            p6plugin::applyFactoryCharacterVoicings(state);
            state.custom[3][3]=bias;
            fx.setState(state);
            counting=true;
            for (int n=0;n<rate*.15;++n) {
                fx.advanceRoute();
                auto y=fx.process({});
                CHECK(y.left==0. && y.right==0.);
            }
            counting=false;
            CHECK(allocations==0);
        }
    }
    {
        p6plugin::CharacterFx fx;
        fx.prepare(48000.);
        p6plugin::CharacterState state;
        state.type=1;
        p6plugin::applyFactoryCharacterVoicings(state);
        state.tube[5]=1.f;
        fx.setState(state);
        counting=true;
        for (bool left : {true,false}) {
            for (int n=0;n<96000;++n) {
                fx.advanceRoute();
                auto y=fx.process({});
                if (n>=95000) CHECK(y.left==0. && y.right==0.);
            }
            state.tube[0]=left?.4f:.7f;
            fx.setState(state);
            double peak=0.,tail=0.;
            for (int n=0;n<1024;++n) {
                fx.advanceRoute();
                const double impulse=n==0?.1:0.;
                auto y=fx.process({left?impulse:0.,left?0.:impulse});
                const double out=std::abs(left?y.left:y.right);
                CHECK(std::isfinite(out));
                peak=std::max(peak,out);
                if (n>fx.latency()+12) tail=std::max(tail,out);
            }
            CHECK(peak>1.e-4 && tail>1.e-7);
        }
        counting=false;
        CHECK(allocations==0);
    }
    {
        constexpr double rate = 48000.;
        p6plugin::CharacterState state;
        state.type = 1;
        state.tube[0] = .6f;
        state.autoLevel = true;
        p6plugin::CharacterFx factory, trimmed;
        factory.prepare(rate);
        trimmed.prepare(rate);
        factory.setState(state);
        state.tube[6] -= .16666667f; // 6 dB below the factory trim
        trimmed.setState(state);
        double inputPower = 0., factoryPower = 0., trimmedPower = 0.;
        counting = true;
        for (int n = 0; n < 4 * rate; ++n) {
            const p6::StereoSample x{.18 * std::sin(n * .08), .09 * std::cos(n * .11)};
            factory.advanceRoute();
            trimmed.advanceRoute();
            const auto a = factory.process(x);
            const auto b = trimmed.process(x);
            if (n >= 3 * rate) {
                inputPower += x.left * x.left + x.right * x.right;
                factoryPower += a.left * a.left + a.right * a.right;
                trimmedPower += b.left * b.left + b.right * b.right;
            }
        }
        counting = false;
        CHECK(allocations == 0);
        CHECK(std::abs(10. * std::log10(factoryPower / inputPower)) < .5);
        CHECK(std::abs(10. * std::log10(trimmedPower / factoryPower) + 6.) < .15);
    }
    {
        p6plugin::CharacterFx dryLevel, autoLevel;
        dryLevel.prepare(48000.);
        autoLevel.prepare(48000.);
        p6plugin::CharacterState state;
        state.type = 4;
        dryLevel.setState(state);
        state.autoLevel = true;
        autoLevel.setState(state);
        double uncorrectedPower = 0., correctedPower = 0.;
        for (int n = 0; n < 50400; ++n) {
            const double input = (n < 48000 ? .03 : .3)
                * std::sin(6.283185307179586 * 997. * n / 48000.);
            dryLevel.advanceRoute();
            autoLevel.advanceRoute();
            const auto a = dryLevel.process({input, input});
            const auto b = autoLevel.process({input, input});
            if (n >= 48000) {
                uncorrectedPower += a.left * a.left;
                correctedPower += b.left * b.left;
            }
        }
        CHECK(correctedPower < 1.58 * uncorrectedPower); // Less than 2 dB added.
    }
    {
        double energy[2]{};
        for (int setting = 0; setting < 2; ++setting) {
            p6plugin::CharacterFx fx;
            fx.prepare(48000.);
            p6plugin::CharacterState state;
            state.type = 2;
            state.custom[0][5] = 1.f;
            if (setting == 1)
                state.custom[0][0] = .9f;
            fx.setState(state);
            for (int n = 0; n < 48000; ++n) {
                const double input = .25 * std::sin(6.283185307179586 * 997. * n / 48000.);
                fx.advanceRoute();
                const auto y = fx.process({input, input});
                if (n >= 24000)
                    energy[setting] += y.left * y.left;
            }
        }
        CHECK(energy[1] > .5 * energy[0]); // High Drive cannot lose more than 3 dB here.
    }
    // Hybrid compensation must not cancel the user's Output knob.
    {
        double energies[2]{};
        for(int setting=0;setting<2;++setting){p6plugin::CharacterFx fx;fx.prepare(48000);p6plugin::CharacterState s;s.type=2;s.plasmaMode=1;s.custom[0][5]=1.f;s.custom[0][6]=setting?.7f:.3f;fx.setState(s);
            for(int n=0;n<24000;++n){fx.advanceRoute();const auto y=fx.process({.1*std::sin(n*.11),0});if(n>12000)energies[setting]+=y.left*y.left;}}
        CHECK(energies[0]>1.e-6);CHECK(energies[1]>energies[0]*20.);
    }
    // An accent ignites Hybrid at either Sustain setting. The soft signal
    // that follows should keep conducting only at the longer setting.
    for (double rate : {44100., 48000., 96000., 192000.}) {
        p6plugin::CustomCharacter shortRelease, longRelease;
        shortRelease.prepare(rate, 71);
        longRelease.prepare(rate, 71);
        auto shortControls = p6plugin::kCustomDefaults[0];
        auto longControls = shortControls;
        shortControls[2] = 0.f;
        longControls[2] = 1.f;
        double shortAccent = 0., longAccent = 0.;
        double shortTail = 0., longTail = 0.;
        for (int n = 0; n < static_cast<int>(rate * .15); ++n) {
            const double t = n / rate;
            const double amplitude = t < .05 ? .12 : .008;
            const double x = amplitude * std::sin(6.283185307179586 * 997. * t);
            const auto a = shortRelease.process({x, 0.}, 2, shortControls);
            const auto b = longRelease.process({x, 0.}, 2, longControls);
            if (t >= .035 && t < .05) {
                shortAccent += a.left * a.left;
                longAccent += b.left * b.left;
            }
            if (t >= .11) {
                shortTail += a.left * a.left;
                longTail += b.left * b.left;
            }
        }
        CHECK(shortAccent > 1.e-5 && longAccent > 1.e-5);
        CHECK(std::abs(shortAccent / longAccent - 1.) < .05);
        CHECK(longTail > 1.e-5 && longTail > 20. * shortTail);
    }
    // Switching algorithms while Plasma is active must use the existing
    // click-protected route transition and remain allocation-free.
    for(double rate:{44100.,48000.,96000.}) {
        p6plugin::CharacterFx fx;fx.prepare(rate);p6plugin::CharacterState s;s.type=2;s.plasmaMode=0;
        fx.setState(s);double legacyEnergy=0,hybridEnergy=0;bool faded=false;
        for(int n=0;n<static_cast<int>(rate*.15);++n){fx.advanceRoute();auto y=fx.process({.05*std::sin(n*.13),0});if(n>rate*.1)legacyEnergy+=y.left*y.left;}
        s.plasmaMode=1;fx.setState(s);counting=true;
        for(int n=0;n<static_cast<int>(rate*.15);++n){fx.advanceRoute();faded=faded||fx.routeGain()<.01f;auto y=fx.process({.05*std::sin(n*.13),0});if(!std::isfinite(y.left)){counting=false;return 1;}if(n>rate*.1)hybridEnergy+=y.left*y.left;}
        counting=false;CHECK(allocations==0);CHECK(faded);CHECK(fx.routeGain()>.99f);CHECK(legacyEnergy>1.e-5);CHECK(hybridEnergy>1.e-5);CHECK(std::abs(legacyEnergy-hybridEnergy)>.001);
    }
    for(double sr:{44100.,48000.,96000.}) {
        p6plugin::CharacterFx fx;fx.prepare(sr);p6plugin::CharacterState state;
        fx.setState(state);CHECK(fx.latency()==71);CHECK(!fx.beforeEffects());
        // A pure 71-sample delay in None, including exact zeros and stereo.
        for(int n=0;n<200;++n) {
            const auto out=fx.process({n==0?.5:0.,n==0?-.25:0.});
            CHECK(out.left==(n==71?.5:0.));CHECK(out.right==(n==71?-.25:0.));
        }
        state.type=1;fx.setState(state);
        double energy=0;
        counting=true;
        bool finite=true;
        for(int n=0;n<24000;++n) {
            if(n%1000==0) {state.tube[0]=static_cast<float>(n%7000)/7000.f;state.position=(n/1000)%2;fx.setState(state);}
            fx.advanceRoute();
            const auto out=fx.process({.15*std::sin(n*.043),0.});
            finite=finite&&std::isfinite(out.left)&&std::isfinite(out.right)&&std::abs(out.right)<1e-8;
            energy+=out.left*out.left;
        }
        counting=false;
        CHECK(finite);CHECK(energy>0);CHECK(allocations==0);
        state.type=0;state.position=0;fx.setState(state);
        for(int n=0;n<10000;++n){fx.advanceRoute();fx.process({});}
        CHECK(!fx.beforeEffects());CHECK(fx.routeGain()==1.f);CHECK(fx.excitation()==0.f);
        CHECK(!fx.telemetry().active);
        // Metering uses sample-rate-derived RMS and latency-aligned dry, so
        // None cannot report a waveform change merely because of its delay.
        fx.prepare(sr);state={};fx.setState(state);
        for(int n=0;n<static_cast<int>(sr);++n) {
            const double x=.2*std::sin(2.*3.141592653589793*1000.*n/sr);
            fx.process({x,x});
        }
        const auto dryMeter=fx.telemetry();
        CHECK(std::abs(dryMeter.inputRms-.141421f)<.003f);
        CHECK(std::abs(dryMeter.outputRms-.141421f)<.003f);
        CHECK(dryMeter.changeRms==0.f);
        state.type=1;state.tube[0]=.8f;fx.setState(state);
        for(int n=0;n<static_cast<int>(sr*.5);++n) {
            const double x=.2*std::sin(2.*3.141592653589793*1000.*n/sr);
            fx.advanceRoute();fx.process({x,x});
        }
        CHECK(fx.telemetry().active);CHECK(fx.telemetry().changeRms>1e-5f);
        state.bypass=true;fx.setState(state);CHECK(!fx.telemetry().active);
        for(int n=0;n<static_cast<int>(sr*.5);++n){fx.advanceRoute();fx.process({});}
        CHECK(fx.telemetry().inputRms<1e-5f);CHECK(fx.telemetry().outputRms<1e-5f);
        CHECK(fx.telemetry().changeRms<1e-5f);
        fx.prepare(sr);CHECK(fx.telemetry().inputRms==0.f);CHECK(fx.telemetry().changeRms==0.f);
    }
    // All new devices: deterministic audio, hot-input stability, independent
    // stereo (spring is an intentional coupled tank), zero realtime allocation.
    for(double sr:{44100.,48000.,96000.,192000.})for(int type=2;type<6;++type) {
        p6plugin::CharacterFx a,b;a.prepare(sr);b.prepare(sr);
        p6plugin::CharacterState state;state.type=type;state.custom[static_cast<std::size_t>(type-2)][5]=1;
        a.setState(state);b.setState(state);double energy=0;bool valid=true;
        counting=true;
        for(int n=0;n<12000;++n){
            const double x=n<8000?.2*std::sin(n*.11):0.;
            a.advanceRoute();b.advanceRoute();const auto y=a.process({x,0}),z=b.process({x,0});
            valid=valid&&y.left==z.left&&y.right==z.right&&std::isfinite(y.left)&&std::abs(y.left)<32;
            if(type!=3)valid=valid&&std::abs(y.right)<1.e-8;
            energy+=y.left*y.left;
        }
        counting=false;CHECK(valid);CHECK(allocations==0);CHECK(energy>1.e-5);CHECK(a.telemetry().type==type);
        // Bypass and Mix=0 must null the exact latency-aligned input, no tail.
        for(int mode=0;mode<2;++mode){
            state.bypass=mode==0;state.custom[static_cast<std::size_t>(type-2)][5]=mode==1?0.f:1.f;a.setState(state);
            for(int n=0;n<static_cast<int>(sr*.04);++n){a.advanceRoute();a.process({});}
            for(int n=0;n<180;++n){a.advanceRoute();const auto y=a.process({n==0?.7:0.,n==0?-.3:0.});CHECK(y.left==(n==71?.7:0.));CHECK(y.right==(n==71?-.3:0.));}
        }
        state.bypass=false;state.custom[static_cast<std::size_t>(type-2)][5]=1;
        counting=true;
        for(int n=0;n<16000;++n){
            if(n%257==0){state.type=2+(n/257)%4;state.position=(n/257)%2;for(auto& device:state.custom)for(auto& v:device)v=static_cast<float>((n/257)%3)*.5f;a.setState(state);}
            a.advanceRoute();const auto y=a.process({8.*std::sin(n*.073),-7.*std::sin(n*.17)});
            valid=valid&&std::isfinite(y.left)&&std::isfinite(y.right)&&std::abs(y.left)<64&&std::abs(y.right)<64;
        }
        counting=false;CHECK(valid);CHECK(allocations==0);
    }
    // Move a live Spring in both directions. Invert the new source at the
    // actual swap to expose a delayed click even if the output was muted then.
    for (int rate : {44100, 48000, 96000}) {
        for (int start : {0, 1}) {
            p6plugin::CharacterState state;
            p6plugin::applyFactoryCharacterVoicings(state);
            state.type = 3;
            state.position = start;
            p6plugin::CharacterFx moving;
            moving.prepare(rate);
            moving.setState(state);
            double previous = 0., slope = 0., worst = 0.;
            bool finite = true;
            allocations = 0;
            counting = true;
            for (int i = -rate / 4; i < rate / 10; ++i) {
                if (i == 0) {
                    state.position = 1 - start;
                    moving.setState(state);
                }
                moving.advanceRoute();
                const double x = (moving.beforeEffects() ? -.1 : .1) *
                                 std::cos(6.283185307179586 * 110. * i / rate);
                const auto out = moving.process({x, x});
                const double y = moving.routeGain() * out.left;
                finite &= std::isfinite(y) && std::isfinite(out.right);
                if (i >= 0)
                    worst = std::max(worst, std::abs(y - previous - slope));
                slope = y - previous;
                previous = y;
            }
            counting = false;
            CHECK(allocations == 0);
            CHECK(finite && worst < .001);
            CHECK(moving.beforeEffects() == (start == 1));
            CHECK(moving.routeGain() == 1.f && moving.latency() == 71);

            // With no new excitation, the stereo tail after the route fade
            // must match an uninterrupted spring, including Auto Level state.
            p6plugin::CharacterFx tail, reference;
            state.position = start;
            state.autoLevel = true;
            state.custom[1][5] = 1.f;
            for (auto* fx : {&tail, &reference}) {
                fx->prepare(rate);
                fx->setState(state);
            }
            double energy = 0.;
            for (int i = -rate / 5; i < rate / 8; ++i) {
                if (i == 0) {
                    state.position = 1 - start;
                    tail.setState(state);
                }
                const double x = i < -rate / 50 ? .1 * std::sin(690. * i / rate) : 0.;
                tail.advanceRoute();
                reference.advanceRoute();
                const auto a = tail.process({x, -.5 * x});
                const auto b = reference.process({x, -.5 * x});
                if (i > rate / 40) {
                    CHECK(tail.routeGain() == 1.f);
                    CHECK(a.left == b.left && a.right == b.right);
                    energy += a.left * a.left + a.right * a.right;
                }
            }
            CHECK(energy > 1.e-6);
        }
    }
    // Spring pickups must carry a decaying impulse tail rather than dry audio.
    {
        p6plugin::CharacterFx spring;spring.prepare(48000);p6plugin::CharacterState state;state.type=3;
        state.custom[1][1]=.15f;state.custom[1][5]=1;spring.setState(state);
        for(int n=0;n<1000;++n){spring.advanceRoute();spring.process({});}
        double early=0,late=0;
        for(int n=0;n<144000;++n){const auto y=spring.process({n==0?1.:0.,0});if(n>1000&&n<20000)early+=y.left*y.left;if(n>120000)late+=y.left*y.left;}
        CHECK(early>1.e-5);CHECK(late<early*.001);
    }
    // Bias and asymmetric gain must remain continuous around zero.
    for(float drive:{0.f,.42f,1.f})for(float folds:{0.f,.42f,1.f})
        for(float symmetry:{0.f,.42f,1.f})for(float bias:{0.f,.42f,1.f}) {
            auto v=p6plugin::kCustomDefaults[3];v[0]=drive;v[1]=folds;v[2]=symmetry;v[3]=bias;
            const auto a=p6plugin::CustomCharacter::neonTransfer(-1.e-7f,v);
            const auto b=p6plugin::CustomCharacter::neonTransfer(1.e-7f,v);
            CHECK(std::abs(a-b)<.0001f);
        }
    // Folds changes the reflected segments while Drive moves the first knee.
    for (float polarity : {-1.f, 1.f}) {
        float previousKnee = 1.f;
        for (float drive : {.15f, .45f}) {
            auto low = p6plugin::kCustomDefaults[3];
            low[0] = drive;
            low[1] = 0.f;
            auto high = low;
            high[1] = 1.f;
            float knee = 0.f;
            float shapeDifference = 0.f;
            for (int n = 1; n <= 1000; ++n) {
                const float x = polarity * static_cast<float>(n) * .001f;
                const float a = p6plugin::CustomCharacter::neonTransfer(x, low);
                const float b = p6plugin::CustomCharacter::neonTransfer(x, high);
                if (std::abs(a - b) > .0001f && knee == 0.f)
                    knee = std::abs(x);
                shapeDifference = std::max(shapeDifference, std::abs(a - b));
            }
            CHECK(knee > 0.f && knee < previousKnee);
            CHECK(shapeDifference > .2f);
            // Both shapes reach unity at the same first knee.
            const float x = polarity * (knee - .001f);
            CHECK(std::abs(p6plugin::CustomCharacter::neonTransfer(x, low)) > .97f);
            CHECK(std::abs(p6plugin::CustomCharacter::neonTransfer(x, high)) > .97f);
            previousKnee = knee;
        }
    }
    // A coherent high-drive tone exposes reflected energy between harmonics.
    {
        constexpr int rate = 48000, frequency = 4001;
        constexpr double tau = 6.283185307179586;
        p6plugin::CustomCharacter neon;
        neon.prepare(rate, 71);
        auto controls = p6plugin::kCustomDefaults[3];
        controls[0] = controls[1] = .8f;
        controls[4] = 1.f;
        std::array<double, rate / (2 * frequency)> sine{}, cosine{};
        double power = 0., mean = 0.;
        for (int n = -rate / 4; n < rate; ++n) {
            const double phase = tau * frequency * n / rate;
            const double x = .3 * std::sin(phase);
            const double y = neon.process({x, x}, 5, controls).left;
            if (n < 0)
                continue;
            power += y * y;
            mean += y;
            for (std::size_t i = 0; i < sine.size(); ++i) {
                const double harmonicPhase = phase * static_cast<double>(i + 1);
                sine[i] += y * std::sin(harmonicPhase);
                cosine[i] += y * std::cos(harmonicPhase);
            }
        }
        double harmonicPower = 0.;
        for (std::size_t i = 0; i < sine.size(); ++i)
            harmonicPower += 2. * (sine[i] * sine[i] + cosine[i] * cosine[i]) / rate;
        const double acPower = power - mean * mean / rate;
        CHECK(acPower > 1.);
        CHECK((acPower - harmonicPower) / acPower < .00032); // about -35 dB
    }
    // Measure a physical 10%-to-90% envelope rise after the real
    // oversampler, at the same step level and duration for every rate.
    for(double sr:{44100.,48000.,96000.,192000.}) {
        p6plugin::CustomCharacter filter;filter.prepare(sr,71);
        const auto controls=p6plugin::kCustomDefaults[2];int lo=-1,hi=-1;
        for(int n=0;n<static_cast<int>(sr*.02);++n) {
            filter.process({.25,.25},4,controls);const auto e=filter.telemetry().values[6];
            if(lo<0&&e>=.025f)lo=n;
            if(hi<0&&e>=.225f)hi=n;
        }
        CHECK(lo>=0&&hi>lo);
        const double riseMs=1000.*(hi-lo)/sr;
        CHECK(riseMs>2.15&&riseMs<2.4);
    }
    // The 8x Neon path has 56 samples of FIR latency plus 15 samples
    // alignment. Its low-level impulse must arrive at the declared latency
    // (one extra sample is allowed for its intentional tone filter).
    for(double sr:{44100.,48000.,96000.,192000.}) {
        p6plugin::CustomCharacter neon;neon.prepare(sr,71);
        auto v=p6plugin::kCustomDefaults[3];v[0]=v[1]=0.f;v[2]=v[3]=.5f;v[4]=1.f;
        double peak=0.;int peakAt=-1;
        for(int n=0;n<300;++n){const auto y=neon.process({n==0?.001:0.,0.},5,v);if(std::abs(y.left)>peak){peak=std::abs(y.left);peakAt=n;}}
        CHECK(peak>1.e-6);CHECK(peakAt>=71&&peakAt<=72);
    }
    // Visual telemetry must respond to right-only input, not just channel L.
    for(int type:{2,4,5}) {
        p6plugin::CustomCharacter device;device.prepare(48000,71);
        const auto controls=p6plugin::kCustomDefaults[static_cast<std::size_t>(type-2)];
        for(int n=0;n<4800;++n)device.process({0.,.3*std::sin(n*.1)},type,controls);
        const auto t=device.telemetry();double scopeEnergy=0;for(float v:t.wet)scopeEnergy+=v*v;
        CHECK(scopeEnergy>1.e-8);
        if(type==2)CHECK(t.values[0]>.01f);
        if(type==4){CHECK(t.values[5]>20.f);CHECK(t.values[6]>.01f);}
    }
    for(int rate:{44100,48000,96000}){
        p6plugin::CharacterFx hidden,visible;
        p6plugin::CharacterState state;
        p6plugin::applyFactoryCharacterVoicings(state);
        state.type=1;
        hidden.prepare(rate);visible.prepare(rate);
        hidden.setState(state);visible.setState(state);
        hidden.setTubeView(0);visible.setTubeView(2);
        p6plugin::TubeFrame frame;
        std::uint32_t revision{};
        allocations=0;counting=true;
        for(int n=0;n<rate/5;++n){
            p6::StereoSample x{.12,.08};
            hidden.advanceRoute();visible.advanceRoute();
            auto a=hidden.process(x),b=visible.process(x);
            CHECK(a.left==b.left && a.right==b.right);
        }
        counting=false;
        CHECK(allocations==0);
        CHECK(visible.readTubeFrame(frame,revision) && revision);
        for(auto sample:frame.input)CHECK(std::abs(sample-.1f)<1e-5f);
        const auto last=revision;
        visible.setTubeView(1);
        for(int n=0;n<rate/10;++n){visible.advanceRoute();(void)visible.process({.2,.2});}
        CHECK(!visible.readTubeFrame(frame,revision) || revision==last);
    }
    // The session profile belongs to each instance. Interleaving v16 and
    // v17 must not alter either the stereo bias memory or the selected curve.
    {
        p6plugin::CharacterState state;
        p6plugin::applyFactoryCharacterVoicings(state);
        CHECK(state.tubeVintage);
        state.type=1;
        state.tube[5]=1.f;
        p6plugin::CharacterFx vintage, legacy, control;
        vintage.prepare(48000);legacy.prepare(48000);control.prepare(48000);
        vintage.setState(state);
        control.setState(state);
        state.tubeVintage=false;
        legacy.setState(state);
        double difference=0.;
        for(int n=0;n<12000;++n){
            const p6::StereoSample x{.7*std::sin(.06*n),.2*std::cos(.033*n)};
            vintage.advanceRoute();legacy.advanceRoute();control.advanceRoute();
            const auto a=vintage.process(x), b=legacy.process(x), c=control.process(x);
            CHECK(a.left==c.left && a.right==c.right);
            difference+=std::abs(a.left-b.left);
        }
        CHECK(difference>1.);
    }
    // The unchanged engine and the None wrapper must null after exactly the
    // declared delay; do not compare only RMS/spectrum.
    p6::P6Engine a,b;a.prepare(48000,1);b.prepare(48000,1);
    a.setDistortion(.4);b.setDistortion(.4);
    p6plugin::CharacterFx fx;fx.prepare(48000);fx.setState({});
    b.setCharacterInsert(&fx,insert,false);
    a.noteOn(60,.6);b.noteOn(60,.6);
    std::vector<p6::StereoSample> reference(2048);
    for(int n=0;n<2048;++n) {
        reference[static_cast<std::size_t>(n)]=a.process();const auto out=b.process();
        const auto expected=n<71?p6::StereoSample{}:reference[static_cast<std::size_t>(n-71)];
        CHECK(out.left==expected.left&&out.right==expected.right);
    }
    // Nonlinear distortion makes pre/post order observable, even with a very
    // simple external insert. No DSPark-specific property can mask this test.
    p6::P6Engine pre,post;pre.prepare(48000,1);post.prepare(48000,1);
    pre.setDistortion(.8);post.setDistortion(.8);
    pre.setCharacterInsert(nullptr,scale,true);post.setCharacterInsert(nullptr,scale,false);
    pre.noteOn(60,.8);post.noteOn(60,.8);
    double difference=0;
    for(int n=0;n<2048;++n) difference+=std::abs(pre.process().left-post.process().left);
    CHECK(difference>1e-4);
    std::cout<<"Character FX delay, stereo, routing, transitions and ordinary-new checks passed\n";
}
