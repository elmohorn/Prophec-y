#include "CharacterFx.h"
#include "CharacterMeter.h"
#include "TubeHeadroom.h"
#include "TubeMeter.h"
#include "CustomCharacter.h"
#include "adapter.h"
#include "Effects/TubePreamp.h"
#include <algorithm>
#include <cmath>

namespace p6plugin {
struct CharacterFx::Impl {
    dspark::TubePreamp<float> tube;
    TubeHeadroom headroom;
    TubeMeter tubeMeter;
    TubeScope scope;
    unsigned tubeView{1};
    double wetPower{}, correction{1.};
    int tubeQuiet{}, tubeSleepAfter{};
    CustomCharacter custom;
    RotarySetBfree rotary; bool rotaryReady{}; float wheel{},rotaryGain{1.f}; int rotarySpeedMode{-1};
    double rotaryGainCurrent{1.}, rotaryGainAlpha{};
    double ferroReferencePeak{}, ferroGainLimit{4.}, ferroRecoveryAlpha{};
    double rotaryLow{}, rotaryBand{}, rotaryStopBlend{};
    double rotaryLowAlpha{}, rotaryHighAlpha{}, rotaryStopAlpha{};

    CharacterState requested{}, active{};
    std::array<p6::StereoSample, 512> dry{}, rotaryWetDelay{};
    std::size_t write{};
    int delay{}, fadeSamples{480}, hold{};
    float gain{1.f}, blend{}, meter{};
    bool ready{}, initial{true}, parametersInitial{true};
    std::array<float,7> lastParameters{};
    float step{1.f/480.f};
    double inputPower{}, outputPower{}, changePower{}, meterAlpha{};
    // Linked stereo meter, independent of the visual and manual output trims.
    CharacterMeter weighted;
    double tubeAttack{}, transientDry{}, transientWet{}, acquireAlpha{}, lastBlend{};
    int acquireSamples{}, acquireLeft{};
    double dryLevel{}, mixedLevel{}, inputEnvelope{}, levelGain{1.}, targetGain{1.}, levelAmount{};
    double envelopeDecay{}, gainAlpha{}, referenceTrim{1.};
    std::array<double,7> levelAlpha{};
    int levelTick{}, levelInterval{1};

    void resetRotaryCorrection() noexcept
    {
        rotaryLow = rotaryBand = rotaryStopBlend = 0.;
    }

    double rotaryCenterCorrection(double dryCenter, double wetCenter) noexcept
    {
        const bool stopped = rotarySpeedMode == 1 &&
            std::abs(rotary.hornHz()) < .08 && std::abs(rotary.drumHz()) < .08;
        rotaryStopBlend += rotaryStopAlpha * (static_cast<double>(stopped) - rotaryStopBlend);

        // Restore a little band-limited center after the rotors have settled.
        // Apply the same contribution to both channels to retain the side signal.
        const double difference = dryCenter - wetCenter;
        rotaryLow += rotaryLowAlpha * (difference - rotaryLow);
        rotaryBand += rotaryHighAlpha * ((difference - rotaryLow) - rotaryBand);
        return .34 * rotaryStopBlend * rotaryBand;
    }

    void resetLevel() noexcept
    {
        dryLevel=mixedLevel=inputEnvelope=levelAmount=0.;
        levelGain=targetGain=1.;
        ferroReferencePeak=0.;
        ferroGainLimit=4.;
        lastBlend=0.;
        weighted.reset();
        transientDry=transientWet=0.;
        acquireLeft=acquireSamples;
        levelTick=0;
    }
};
CharacterFx::CharacterFx() : impl_(std::make_unique<Impl>()) {}
CharacterFx::~CharacterFx() = default;
void CharacterFx::prepare(double sr)
{
    auto& p=*impl_;
    p.tubeQuiet=0;
    p.tubeSleepAfter=std::max(1,static_cast<int>(sr*.2));
    p.tube.setStages(1);
    p.tube.setOversampling(2);
    p.tube.prepare({sr, 1, 2});
    p.headroom.prepare(sr);
    p.tubeMeter.prepare(sr);
    p.scope.prepare(sr);
    p.wetPower=0.; p.correction=1.;
    p.delay=p.tube.getLatency();p.custom.prepare(sr,p.delay); p.rotaryReady=p.rotary.prepare(sr);p.rotarySpeedMode=-1;
    p.dry.fill({}); p.rotaryWetDelay.fill({}); p.write=0; p.gain=1; p.blend=0; p.hold=0; p.meter=0;
    p.fadeSamples=std::max(1, static_cast<int>(sr*.01));
    p.step=1.f/static_cast<float>(p.fadeSamples);
    p.ready=true; p.initial=true; p.parametersInitial=true;
    p.inputPower=p.outputPower=p.changePower=0.;
    p.meterAlpha=1.-std::exp(-1./(sr*.02));
    p.envelopeDecay=std::exp(-1./(sr*.025));
    p.weighted.prepare(sr);
    p.tubeAttack=-std::expm1(-1./(sr*.006));
    p.acquireAlpha=-std::expm1(-1./(sr*.015));
    p.acquireSamples=static_cast<int>(sr*.14);
    p.gainAlpha=1.-std::exp(-1./(sr*.2));
    p.rotaryGainAlpha=-std::expm1(-1./(sr*.01));
    p.ferroRecoveryAlpha=-std::expm1(-1./(sr*.04));
    p.levelInterval=std::max(1, static_cast<int>(sr*.01));
    // Time constants in device order. Spring and Rotary retain their movement.
    constexpr std::array seconds{.45,.45,.65,1.1,1.1,.45,2.5};
    for (std::size_t i=0;i<seconds.size();++i)
        p.levelAlpha[i]=1.-std::exp(-1./(sr*seconds[i]));
    p.rotaryLowAlpha = 1. - std::exp(-6.283185307179586 * 200. / sr);
    p.rotaryHighAlpha = 1. - std::exp(-6.283185307179586 * 800. / sr);
    p.rotaryStopAlpha = 1. - std::exp(-1. / (sr * .04));
    p.resetRotaryCorrection();
    p.resetLevel();
}
void CharacterFx::setState(const CharacterState& state) noexcept
{
    auto& p=*impl_;
    if(p.requested.matchedLevel!=state.matchedLevel)p.resetLevel();
    p.requested=state;
    p.requested.type=std::clamp(state.type,0,kCharacterTypes-1);
    p.requested.position=std::clamp(state.position,0,1);
    p.requested.plasmaMode=std::clamp(state.plasmaMode,0,1);
    for(std::size_t i=0;i<state.tube.size();++i)
        p.requested.tube[i]=std::isfinite(state.tube[i]) ? std::clamp(state.tube[i],0.f,1.f) : kTubeDefaults[i];
    for(std::size_t d=0;d<4;++d)for(std::size_t i=0;i<7;++i)p.requested.custom[d][i]=std::isfinite(state.custom[d][i])?std::clamp(state.custom[d][i],0.f,1.f):kCustomDefaults[d][i];
    for(size_t i=0;i<5;++i)p.requested.rotary[i]=std::isfinite(state.rotary[i])?std::clamp(state.rotary[i],0.f,1.f):kRotaryDefaults[i];
    const auto& selected=p.requested.type>=2 && p.requested.type<=5?p.requested.custom[static_cast<std::size_t>(p.requested.type-2)]:p.requested.tube;
    p.rotaryGain=std::pow(10.f,(-12.f+24.f*p.requested.rotary[4])/20.f);
    if(p.initial) {
        p.rotaryGainCurrent=p.rotaryGain;
        p.active=p.requested;
        p.tube.setVintageGrid(p.active.tubeVintage);
        if(p.requested.type==0 || p.requested.bypass || (p.requested.type==6?p.requested.rotary[3]:selected[5])==0.f) p.active.position=1;
        p.initial=false;
    }
    if(p.requested.type==6){const float speed=p.requested.rotary[2];const int mode=speed<.333f?0:speed<.666f?1:2; if(mode!=p.rotarySpeedMode){p.rotary.setSpeed(mode==0?RotarySetBfree::Slow:mode==1?RotarySetBfree::Stop:RotarySetBfree::Fast);p.rotarySpeedMode=mode;}}
    const auto& v=p.requested.tube;
    if(p.parametersInitial || v[0]!=p.lastParameters[0]) p.tube.setDrive(-12.f+48.f*v[0]);
    if(p.parametersInitial || v[1]!=p.lastParameters[1]) p.tube.setSag(v[1]);
    if(p.parametersInitial || v[2]!=p.lastParameters[2]) p.tube.setBass(v[2]);
    if(p.parametersInitial || v[3]!=p.lastParameters[3]) p.tube.setMiddle(v[3]);
    if(p.parametersInitial || v[4]!=p.lastParameters[4]) p.tube.setTreble(v[4]);
    p.tube.setMix(1.f); p.tube.setOutput(-24.f+36.f*v[6]);
    p.lastParameters=v;p.parametersInitial=false;
}
bool CharacterFx::advanceRoute() noexcept
{
    auto& p=*impl_;
    // None uses a final pure delay: legacy time-varying FX see their original
    // input. Each route contains exactly one delay, independent of selection.
    const auto& selected=p.requested.type>=2 && p.requested.type<=5?p.requested.custom[static_cast<std::size_t>(p.requested.type-2)]:p.requested.tube;
    const int desired=(p.requested.type>0 && !p.requested.bypass && (p.requested.type==6?p.requested.rotary[3]:selected[5])>0.f)
        ? p.requested.position : 1;
    if(desired!=p.active.position || p.active.type!=p.requested.type ||
       (p.active.type==1 && (p.active.tubeHeadroom!=p.requested.tubeHeadroom || p.active.tubeAttack!=p.requested.tubeAttack ||
                            p.active.tubeVintage!=p.requested.tubeVintage)) ||
       (p.active.type==2 && p.active.plasmaMode!=p.requested.plasmaMode)) {
        p.gain=std::max(0.f,p.gain-p.step);
        if(p.gain==0.f) {
            // Moving the same live spring changes its input, but the pickups
            // should keep ringing. Device changes and bypass still reset it.
            const bool keepSpring = p.active.type == 3 && p.requested.type == 3 &&
                                    !p.requested.bypass && selected[5] > 0.f && p.blend > 0.f;
            p.active.position=desired;p.active.type=p.requested.type;p.active.plasmaMode=p.requested.plasmaMode;
            p.active.tubeHeadroom=p.requested.tubeHeadroom;
            p.active.tubeAttack=p.requested.tubeAttack;
            p.active.tubeVintage=p.requested.tubeVintage;
            p.tube.setVintageGrid(p.active.tubeVintage);
            p.headroom.reset(); p.tubeMeter.reset(); p.scope.reset(); p.wetPower=0.;
            p.tubeQuiet=0; p.tube.reset(); p.dry.fill({}); p.rotaryWetDelay.fill({}); p.write=0;
            if (!keepSpring) {
                p.custom.reset();
                p.blend=0;
                p.resetLevel();
            }
            p.resetRotaryCorrection();
            p.hold=p.delay;
            return true;
        }
    } else if(p.hold>0) --p.hold;
    else p.gain=std::min(1.f,p.gain+p.step);
    return false;
}
p6::StereoSample CharacterFx::process(p6::StereoSample x) noexcept
{
    auto& p=*impl_;
    if(!p.ready) return x;
    const auto index=(p.write+p.dry.size()-static_cast<std::size_t>(p.delay))%p.dry.size();
    const auto dry=p.dry[index]; p.dry[p.write]=x; p.write=(p.write+1)%p.dry.size();
    const auto& selected=p.active.type>=2 && p.active.type<=5?p.requested.custom[static_cast<std::size_t>(p.active.type-2)]:p.requested.tube;
    const bool enabled=p.active.type>0 && !p.requested.bypass;
    const float target=enabled?(p.active.type==6?p.requested.rotary[3]:selected[5]):0.f;
    // 10 ms linear crossfade, aligned to the wet latency. Finish the fade
    // before suspending the tube; reset on the stream thread before reuse.
    if(enabled && p.blend==0.f && target>0.f){p.headroom.reset();p.tubeMeter.reset();p.scope.reset();p.wetPower=0.;p.tubeQuiet=0;p.tube.reset();p.custom.reset();if(p.active.type==6){p.rotary.resetAudio();p.rotaryWetDelay.fill({});p.resetRotaryCorrection();}}
    p.blend+=std::clamp(target-p.blend,-p.step,p.step);
    p6::StereoSample wet=dry;
    if(enabled || p.blend>0.f) {
        if(p.active.type==6) {
            if(p.rotaryReady){
                float mono=static_cast<float>((x.left+x.right)*.5),l=0,r=0;
                p.rotary.setMotion(p.requested.rotary[0]); p.rotary.setWheelDepth(p.requested.rotary[1]); p.rotary.setModWheel(p.wheel);
                p.rotary.process(&mono,&l,&r,1);
                // Preserve the input side signal and add the wrapper delay to
                // the speaker model; physical rotor propagation remains variable.
                const auto delayed=p.rotaryWetDelay[index];
                const auto prev=(p.write+p.rotaryWetDelay.size()-1)%p.rotaryWetDelay.size();
                p.rotaryWetDelay[prev]={l,r};
                const double side=(dry.left-dry.right)*.5;
                const double center = p.rotaryCenterCorrection(
                    (dry.left + dry.right) * .5, (delayed.left + delayed.right) * .5);
                p.rotaryGainCurrent += p.rotaryGainAlpha * (p.rotaryGain - p.rotaryGainCurrent);
                wet={(delayed.left+side+center)*p.rotaryGainCurrent,
                     (delayed.right-side+center)*p.rotaryGainCurrent};
            }
        }
        else if (p.active.type == 3 && p.gain < 1.f) {
            // Taper only the excitation at the route boundary. An input step
            // otherwise reaches the pickups after the output fade has ended.
            const double g = p.gain;
            const double excitation = g * g * (3. - 2. * g);
            wet = p.custom.process({x.left * excitation, x.right * excitation},
                                   p.active.type, selected, p.active.plasmaMode);
        }
        else if(p.active.type>=2)wet=p.custom.process(x,p.active.type,selected,p.active.plasmaMode);
        else {
            // Sleep only after exact input silence and a settled stereo tail.
            // Keep the dry delay, bypass fade and metering running throughout.
            const bool silent=x.left==0. && x.right==0.;
            const bool asleep=p.tubeQuiet>=p.tubeSleepAfter;
            if (asleep && silent) {
                wet={};
            } else {
                // Seed the current controls, including automation during sleep.
                if (asleep) { p.tube.reset(); p.headroom.reset(); p.tubeMeter.reset(); }
                float l=static_cast<float>(x.left),r=static_cast<float>(x.right);
                if(p.active.tubeHeadroom) p.headroom.input(l,r,(p.write+p.dry.size()-1)%p.dry.size());
                float* channels[]{&l,&r};
                p.tube.processBlock(dspark::AudioBufferView<float>(channels,2,1));
                if(p.active.tubeHeadroom) {
                    const auto gain=p.headroom.restore[index];
                    wet={p.headroom.post(l*gain,0),p.headroom.post(r*gain,1)};
                } else wet={l,r};
                if (silent && std::abs(l)<1.e-9f && std::abs(r)<1.e-9f)
                    { if(++p.tubeQuiet==p.tubeSleepAfter)p.tubeMeter.reset(); }
                else
                    p.tubeQuiet=0;
            }
        }
    }
    p.meter=std::max(static_cast<float>(std::max(std::abs(x.left),std::abs(x.right))), p.meter*.9995f);
    p6::StereoSample out{dry.left+(wet.left-dry.left)*p.blend, dry.right+(wet.right-dry.right)*p.blend};
    if(p.active.type==1 && p.tubeView)
        p.wetPower+=p.meterAlpha*(.5*(wet.left*wet.left+wet.right*wet.right)-p.wetPower);
    p.correction=1.;
    const bool levelEnabled=p.requested.autoLevel && enabled && target>0.f
        && (p.active.type!=6 || p.rotaryReady);
    if(levelEnabled || p.levelAmount>0.) {
        p.levelAmount+=std::clamp((levelEnabled?1.:0.)-p.levelAmount,-double(p.step),double(p.step));
        if(levelEnabled) {
            const bool startingTube=p.active.type==1 && p.active.tubeAttack && p.acquireLeft>0 && p.requested.matchedLevel;
            p.lastBlend=p.blend;
            if(p.levelTick==0) {
                const int type=p.active.type;
                // Refer the wet measurement to its factory trim so manual Output remains audible.
                const bool matched=p.requested.matchedLevel;
                const auto& rotaryRef=matched?kFactoryRotary:kRotaryDefaults;
                const auto& tubeRef=matched?kFactoryTube:kTubeDefaults;
                const auto& customRef=matched?kFactoryCustom:kCustomDefaults;
                const double deltaDb=type==6
                    ? 24.*(p.requested.rotary[4]-rotaryRef[4])
                    : 36.*(selected[6]-(type==1?tubeRef[6]:customRef[static_cast<std::size_t>(type-2)][6]));
                p.referenceTrim=std::pow(10.,-deltaDb/20.);
                p.levelTick=startingTube ? std::max(1,p.levelInterval/3) : p.levelInterval;
                if(p.inputEnvelope>0.000316 && p.dryLevel>1.e-7 && p.mixedLevel>1.e-9)
                    p.targetGain=std::sqrt(std::clamp(p.dryLevel/p.mixedLevel,.0630957,15.8489));
                // A small amount of broadband energy during acquisition
                // limits overreaction to a low note's first few harmonics.
                // Fade back to the original K-only target by 140 ms.
                if(startingTube && p.transientWet>1.e-9 && p.dryLevel>1.e-7) {
                    const double weight=.12*std::min(1.,4.*p.acquireLeft/p.acquireSamples);
                    p.targetGain=std::sqrt(std::clamp((p.dryLevel+weight*p.transientDry)/
                        (p.mixedLevel+weight*p.transientWet),.0630957,15.8489));
                }
                // Before the spring taps arrive a mostly wet insert looks silent.
                // Avoid boosting that gap and overshooting the first reflection.
                if (p.requested.matchedLevel && type==3 && p.acquireLeft>p.acquireSamples-5*p.levelInterval)
                    p.targetGain=std::min(1.+std::clamp(2.-2.*p.blend,0.,1.),p.targetGain);
            }
            --p.levelTick;
            p.inputEnvelope=std::max({std::abs(dry.left),std::abs(dry.right),p.inputEnvelope*p.envelopeDecay});
            if(p.inputEnvelope>0.000316) {
                const double alpha=p.levelAlpha[static_cast<std::size_t>(p.active.type)];
                const double refL=dry.left+(wet.left*p.referenceTrim-dry.left)*p.blend;
                const double refR=dry.right+(wet.right*p.referenceTrim-dry.right)*p.blend;
                if(p.requested.matchedLevel) {
                    const double d=.5*(p.weighted.energy(0,dry.left)+p.weighted.energy(1,dry.right));
                    const double m=.5*(p.weighted.energy(2,refL)+p.weighted.energy(3,refR));
                    if(startingTube) {
                        p.transientDry+=alpha*(.5*(dry.left*dry.left+dry.right*dry.right)-p.transientDry);
                        p.transientWet+=alpha*(.5*(refL*refL+refR*refR)-p.transientWet);
                    }
                    p.dryLevel+=alpha*(d-p.dryLevel);
                    p.mixedLevel+=alpha*(m-p.mixedLevel);
                    p.levelGain+=(startingTube?p.tubeAttack:(p.acquireLeft>0?p.acquireAlpha:p.gainAlpha))*(p.targetGain-p.levelGain);
                    if(p.acquireLeft>0)--p.acquireLeft;
                } else {
                    p.dryLevel+=alpha*(.5*(dry.left*dry.left+dry.right*dry.right)-p.dryLevel);
                    p.mixedLevel+=alpha*(.5*(refL*refL+refR*refR)-p.mixedLevel);
                    p.levelGain+=p.gainAlpha*(p.targetGain-p.levelGain);
                }
                if (p.active.type == 4) {
                    // Do not carry quiet-note makeup into a newly opened filter.
                    p.ferroReferencePeak = std::max({std::abs(refL), std::abs(refR),
                                                    p.ferroReferencePeak * p.envelopeDecay});
                    const double limit = std::clamp(
                        1.26 * p.inputEnvelope / std::max(p.ferroReferencePeak, 1.e-9), 1., 4.);
                    if (limit < p.ferroGainLimit)
                        p.ferroGainLimit = limit;
                    else
                        p.ferroGainLimit += p.ferroRecoveryAlpha * (limit - p.ferroGainLimit);
                }
            }
        }
        const double levelGain = p.active.type == 4
            ? std::min(p.levelGain, p.ferroGainLimit) : p.levelGain;
        // Follow the existing dry/wet ramp to exact unity on bypass. The
        // reciprocal interpolation avoids boosting dry audio as wet fades.
        double correction=1.+p.levelAmount*(levelGain-1.);
        if(p.requested.matchedLevel && target==0.f && p.lastBlend>0.) {
            const double fraction=std::min(1.,p.blend/p.lastBlend);
            correction=1./(1.+fraction*(1./levelGain-1.));
        }
        p.correction=correction;
        out.left*=correction;
        out.right*=correction;
        if(p.levelAmount==0.)
            p.resetLevel();
    }
    if(p.active.type==1 && p.tubeView && p.blend>0.f) {
        if(p.tubeQuiet<p.tubeSleepAfter)p.tubeMeter.push(dry,out);
        if(p.tubeView==2)p.scope.push(dry,out);
    }
    const double dl=out.left-dry.left, dr=out.right-dry.right;
    p.inputPower+=p.meterAlpha*(.5*(x.left*x.left+x.right*x.right)-p.inputPower);
    p.outputPower+=p.meterAlpha*(.5*(out.left*out.left+out.right*out.right)-p.outputPower);
    p.changePower+=p.meterAlpha*(.5*(dl*dl+dr*dr)-p.changePower);
    return out;
}
void CharacterFx::setTubeView(unsigned mode) noexcept
{
    auto& p=*impl_;
    if(p.tubeView==mode)return;
    if(!mode){p.tubeMeter.reset();p.wetPower=0.;}
    p.tubeView=mode;
    p.scope.reset();
}
bool CharacterFx::readTubeFrame(TubeFrame& frame,std::uint32_t& revision) const noexcept
{
    return impl_->scope.read(frame,revision);
}
void CharacterFx::setModWheel(float x) noexcept {impl_->wheel=std::isfinite(x)?std::clamp(x,0.f,1.f):0.f;}
bool CharacterFx::beforeEffects() const noexcept { return impl_->active.position==0; }
float CharacterFx::routeGain() const noexcept { return impl_->gain; }
int CharacterFx::latency() const noexcept { return impl_->delay; }
float CharacterFx::excitation() const noexcept { return impl_->requested.type>0&&!impl_->requested.bypass ? impl_->meter*impl_->blend : 0.f; }
CharacterTelemetry CharacterFx::telemetry() const noexcept
{
    const auto& p=*impl_;
    auto device=p.active.type==1 ? DeviceTelemetry{} : p.custom.telemetry();
    if(p.active.type==1) {
        device.values={static_cast<float>(std::sqrt(std::max(0.,p.wetPower))),
                       static_cast<float>(std::sqrt(std::max(0.,p.outputPower))),
                       static_cast<float>(p.correction),static_cast<float>(p.headroom.factor),
                       p.active.tubeHeadroom ? 1.f : 0.f,
                       p.tubeMeter.body,p.tubeMeter.crest,p.tubeMeter.level};
    }
    if(p.active.type==6){device.values[0]=static_cast<float>(p.rotary.hornAngle());device.values[1]=static_cast<float>(p.rotary.drumAngle());}
    return {static_cast<float>(std::sqrt(std::max(0.,p.inputPower))),
            static_cast<float>(std::sqrt(std::max(0.,p.outputPower))),
            static_cast<float>(std::sqrt(std::max(0.,p.changePower))),
            p.ready&&p.active.type>0&&!p.requested.bypass&&p.blend>0.f,
            p.active.type,device};
}
} // namespace p6plugin
