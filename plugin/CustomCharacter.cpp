#include "CustomCharacter.h"
#include "p6/P6ReverbEffects.h"
#include "Core/Oversampling.h"
#include "Source/Effects/wavefolder.h"
#include "Source/Filters/svf.h"
#include "Source/Utility/dcblock.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace p6plugin {
namespace {
float gain(float db){return std::pow(10.f,db/20.f);}
float pole(float hz,double rate){return 1.f-std::exp(static_cast<float>(-6.283185307179586*hz/rate));}
float bounded(double x){return std::isfinite(x)?static_cast<float>(32.*std::tanh(x/32.)):0.f;}

float neonDrive(float drive) noexcept
{
    // Keep the factory knee near its previous position while leaving a
    // unity-gain range at minimum Drive.
    return gain(24.f * drive + 13.f * drive / (drive + .1f));
}

float neonFoldRate(float folds) noexcept
{
    return .4f + 2.f * folds;
}

float neonVoltage(float input, float drive, float symmetry, float bias) noexcept
{
    return drive * (input * (input >= 0.f ? 1.f + symmetry : 1.f - symmetry) + bias);
}

float foldNeon(daisysp::Wavefolder& folder, float voltage, float foldRate) noexcept
{
    const float magnitude = std::abs(voltage);
    if (magnitude <= 1.f)
        return voltage;

    // Scale the distance between folds after the first knee. The linear
    // region and the position of the first knee are independent of Folds.
    const float phase = 1.f + (magnitude - 1.f) * foldRate;
    return folder.Process(std::copysign(phase, voltage));
}

// Integral of the odd, piecewise-linear fold. The triangle has a zero
// mean over four phase units, so its primitive repeats every period.
double neonPrimitive(double voltage, double foldRate) noexcept
{
    const double magnitude = std::abs(voltage);
    if (magnitude <= 1.)
        return .5 * magnitude * magnitude;

    const double phase = 1. + (magnitude - 1.) * foldRate;
    const double position = phase - 4. * std::floor(phase * .25);
    double integral;
    if (position <= 1.) {
        integral = .5 * position * position;
    } else if (position <= 3.) {
        const double distance = position - 1.;
        integral = .5 + distance - .5 * distance * distance;
    } else {
        const double distance = 4. - position;
        integral = .5 * distance * distance;
    }
    return .5 + (integral - .5) / foldRate;
}

float foldNeonAntialiased(daisysp::Wavefolder& folder, float current, float previous,
                         float foldRate) noexcept
{
    const double delta = static_cast<double>(current) - previous;
    const float midpoint = static_cast<float>((static_cast<double>(current) + previous) * .5);
    if (std::abs(current) <= 1.f && std::abs(previous) <= 1.f)
        return midpoint;
    if (std::abs(delta) <= 1.e-5)
        return foldNeon(folder, midpoint, foldRate);

    return static_cast<float>((neonPrimitive(current, foldRate) -
                               neonPrimitive(previous, foldRate)) / delta);
}
}
struct CustomCharacter::Impl {
    struct AllPass {
        double a1{}, a2{};
        double process(double input, std::array<double, 2>& state) const noexcept
        {
            const double output = a2 * input + state[0];
            state[0] = a1 * (input - output) + state[1];
            state[1] = input - a2 * output;
            return output;
        }
    };
    static constexpr std::array springDispersionHz{750., 900., 1050., 1220., 1410., 1640., 1900., 2200.};
    std::array<double, springDispersionHz.size()> dispersionCos{}, dispersionSin{};
    std::array<AllPass, springDispersionHz.size()> springDispersion{};
    dspark::Oversampling<float,2> os{2,dspark::Oversampling<float,2>::Quality::High};
    // 8x medium leaves 15 samples of padding in the 71-sample wrapper.
    static constexpr int shaperFactor = 8;
    dspark::Oversampling<float,2> shaperOs{shaperFactor,dspark::Oversampling<float,2>::Quality::Medium};
    p6::P6ReverbEffects spring;
    struct Channel {
        daisysp::Svf filter;daisysp::DcBlock dc;daisysp::Wavefolder folder;
        std::array<std::array<double, 2>, springDispersionHz.size()> dispersion{};
        float envelope{},conduction{},tone{},hold{},neonPreviousInput{};bool lit{};
    };
    std::array<Channel,2> channels;
    std::array<p6::StereoSample,512> pad{};std::size_t write{};int delay{},shaperDelay{};std::uint32_t tick{},scopeTick{};
    std::array<float,7> current{};bool first{true};double rate{48000},highRate{96000};
    float springDecay{},springDamping{},plasmaAttack{},ferroAttack{},hybridGateAttack{},hybridGateRelease{},hybridReferenceOutput{},hybridMakeup{1.f};
    float parameterAlpha{},meterAlpha{},drive{},threshold{},holdSamples{},toneAlpha{},output{},foldRate{},symmetry{},bias{},responseAlpha{};
    std::array<double,3> tapPower{};
    float conductionMean{},foldMean{},scopeAlpha{},neonRest{};
    std::array<float,2> actualCutoff{},scopePower{};int scopeChannel{};
    std::array<float,32> input{},wet{};std::size_t scope{};
};
CustomCharacter::CustomCharacter():p_(std::make_unique<Impl>()){}
CustomCharacter::~CustomCharacter()=default;
void CustomCharacter::prepare(double rate,int latency)
{
    auto& p=*p_;p.rate=std::max(rate,8000.);p.highRate=p.rate*2.;p.os.prepare({p.rate,1,2});p.shaperOs.prepare({p.rate,1,2});p.spring.prepare(p.highRate);
    for (std::size_t i = 0; i < p.springDispersion.size(); ++i) {
        const double angle = 6.283185307179586 * p.springDispersionHz[i] / p.highRate;
        p.dispersionCos[i] = std::cos(angle);
        p.dispersionSin[i] = std::sin(angle);
    }
    p.hybridReferenceOutput=gain(-6.f); // output knob midpoint; do not cancel user gain changes
    p.delay=std::max(0,latency-p.os.getLatency());p.shaperDelay=std::max(0,latency-p.shaperOs.getLatency());p.scopeAlpha=1.f-std::exp(static_cast<float>(-1./(.02*p.rate)));
    p.ferroAttack=1.f-std::exp(static_cast<float>(std::log(.99)*96000./p.highRate));
    p.parameterAlpha=1.f-std::exp(static_cast<float>(-1./(.02*p.highRate)));p.meterAlpha=1.f-std::exp(static_cast<float>(-1./(.02*p.highRate)));reset();
}
void CustomCharacter::reset() noexcept
{
    auto& p=*p_;p.highRate=p.rate*2.;p.os.reset();p.shaperOs.reset();p.spring.invalidateRealtimeState();p.pad.fill({});p.write=0;p.tick=0;p.scopeTick=0;p.first=true;p.tapPower={};p.conductionMean=p.foldMean=0;p.actualCutoff={};p.scopePower={};p.scopeChannel=0;p.input={};p.wet={};p.scope=0;
    for(auto& c:p.channels){c.filter.Init(static_cast<float>(p.highRate));c.filter.SetDrive(.25f);c.dc.Init(static_cast<float>(p.highRate));c.folder.Init();c.dispersion={};c.envelope=c.conduction=c.tone=c.hold=c.neonPreviousInput=0;c.lit=false;}
}
float CustomCharacter::neonTransfer(float x,const std::array<float,7>& v) noexcept
{
    daisysp::Wavefolder folder;
    folder.Init();
    const float symmetry = (2.f * v[2] - 1.f) * .7f;
    const float bias = (2.f * v[3] - 1.f) * .35f;
    const float voltage = neonVoltage(std::clamp(x, -32.f, 32.f), neonDrive(v[0]), symmetry, bias);
    return foldNeon(folder, voltage, neonFoldRate(v[1]));
}
p6::StereoSample CustomCharacter::process(p6::StereoSample input,int type,const std::array<float,7>& values,int plasmaMode) noexcept
{
    auto& p=*p_;
    const bool highQuality = type == 5 || (type == 2 && plasmaMode == 1);
    if(p.first){
        // Subtract the fixed initial rest voltage after folding. The tone
        // and DC filters then start at equilibrium even with nonzero bias.
        // Never track the input or chase subsequent bias automation.
        if(type==5) p.neonRest=neonTransfer(0.f,values);
        p.current=values;p.first=false;p.highRate=p.rate*(highQuality?Impl::shaperFactor:2.);
        p.hybridGateAttack=-std::expm1(-1.f/(.002f*static_cast<float>(p.highRate)));
        p.plasmaAttack=1.f-std::exp(static_cast<float>(std::log(.96)*96000./p.highRate));
        p.parameterAlpha=1.f-std::exp(static_cast<float>(-1./(.02*p.highRate)));
        p.meterAlpha=1.f-std::exp(static_cast<float>(-1./(.02*p.highRate)));
        if(highQuality)for(auto& c:p.channels)c.dc.Init(static_cast<float>(p.highRate));
    }
    auto& oversampler=highQuality?p.shaperOs:p.os;
    const unsigned controlInterval = highQuality ? 8 * Impl::shaperFactor : 16;
    float left=bounded(input.left),right=bounded(input.right);
    const std::array<float,2> inputChannels{left,right};float* pointers[]{&left,&right};
    dspark::AudioBufferView<float> block(pointers,2,1);auto up=oversampler.upsample(block);
    for(int n=0;n<up.getNumSamples();++n) {
        for(std::size_t i=0;i<7;++i)p.current[i]+=p.parameterAlpha*(values[i]-p.current[i]);
        const auto& v=p.current;
        if(p.tick++%controlInterval==0) {
            p.springDecay=v[1];p.springDamping=1.f-v[4];
            if (type == 3) {
                // Staggered all-pass sections spread an impulse in time
                // without imposing a matching peak in the magnitude response.
                const double q = 2. + 7. * v[2];
                for (std::size_t i = 0; i < p.springDispersion.size(); ++i) {
                    const double width = p.dispersionSin[i] / (2. * q);
                    const double norm = 1. / (1. + width);
                    p.springDispersion[i] = {-2. * p.dispersionCos[i] * norm, (1. - width) * norm};
                }
            }
            p.drive=type==3?gain(-12.f+24.f*v[0]):type==5?neonDrive(v[0]):gain(36.f*v[0]);
            p.threshold=.015f+.735f*v[1];
            if (type == 2) {
                if (plasmaMode == 1) {
                    // Keep the small-signal normalization through factory Drive.
                    // Saturated output cannot keep pace with the linear gain;
                    // roll off the extra compensation above the factory setting.
                    const float factoryDrive = gain(36.f * kCustomDefaults[0][0]);
                    const float excess = std::max(0.f, p.drive / factoryDrive - 1.f);
                    const float effectiveDrive = std::min(p.drive, factoryDrive)
                        + factoryDrive * (.15f * excess / (.15f + excess));
                    p.hybridMakeup = 1.f / std::max(1.f, effectiveDrive
                        * (2.f + 8.f * v[3]) * p.hybridReferenceOutput);
                    // A short release at minimum and a longer discharge toward
                    // maximum. The factory Sustain of .4 still gives 30 ms.
                    const float releaseSeconds = .006f + .15f * v[2] * v[2];
                    p.hybridGateRelease = 1.f - std::exp(-1.f / (releaseSeconds * static_cast<float>(p.highRate)));
                } else {
                    p.holdSamples = static_cast<float>(p.highRate) * (.00005f + .00995f * v[2]);
                }
            }
            p.toneAlpha=pole(500.f*std::pow(36.f,v[4]),p.highRate);p.output=gain(-24.f+36.f*v[6]);
            p.foldRate=neonFoldRate(v[1]);p.symmetry=(2.f*v[2]-1.f)*.7f;p.bias=(2.f*v[3]-1.f)*.35f;
            p.responseAlpha=1.f-std::exp(static_cast<float>(-1./(p.highRate*(.01+.29*v[3]))));
            if (type == 4) {
                // Keep the factory range intact and round off the top of the control.
                const float upper = std::max(0.f, (v[1] - .55f) / .45f);
                const float resonance = .1f + .8f * v[1] - .15f * upper * upper;
                for (auto& channel : p.channels)
                    channel.filter.SetRes(resonance);
            }
        }
        std::array<float,2> samples{up.getChannel(0)[n],up.getChannel(1)[n]};
        float conductionTarget=0.f,foldTarget=0.f;
        if(type==3) {
            // Disperse the excitation before the spring's three pickup taps.
            for (std::size_t c = 0; c < samples.size(); ++c) {
                double signal = samples[c];
                for (std::size_t i = 0; i < p.springDispersion.size(); ++i)
                    signal = p.springDispersion[i].process(signal, p.channels[c].dispersion[i]);
                samples[c] = static_cast<float>(signal);
            }
            (void)p.spring.process(std::tanh(samples[0]*p.drive),std::tanh(samples[1]*p.drive),p6::P6ReverbEffects::Type::Spring,p.springDecay,p.springDamping);
            const auto& taps=p.spring.pickupTaps();
            for(std::size_t i=0;i<3;++i)p.tapPower[i]+=p.meterAlpha*(taps[i]*taps[i]-p.tapPower[i]);
            const float pickup=v[3];samples={static_cast<float>((1.-pickup)*taps[0]+pickup*taps[1]-.4*taps[2]),static_cast<float>((1.-pickup)*taps[2]+pickup*taps[1]-.4*taps[0])};
            for(std::size_t c=0;c<2;++c)samples[c]=p.channels[c].dc.Process(std::tanh(1.5f*samples[c]))*p.output;
        } else for(std::size_t c=0;c<2;++c) {
            auto& channel=p.channels[c];const float x=samples[c];float y=x;
            if(type==2) {
                const float voltage=x*p.drive;
                const float magnitude = std::abs(voltage);
                float target;
                if (plasmaMode == 1) {
                    const float envelopeRate = magnitude > channel.envelope ? p.hybridGateAttack : p.hybridGateRelease;
                    channel.envelope += envelopeRate * (magnitude - channel.envelope);
                    const float knee = std::clamp((channel.envelope - p.threshold * .5f) / p.threshold, 0.f, 1.f);
                    target = knee * knee * (3.f - 2.f * knee);
                } else {
                    if (magnitude > p.threshold) {
                        channel.lit = true;
                        channel.hold = p.holdSamples;
                    } else if (magnitude < p.threshold * .65f) {
                        channel.hold = std::max(0.f, channel.hold - 1.f);
                        if (channel.hold == 0.f)
                            channel.lit = false;
                    }
                    target = channel.lit ? 1.f : 0.f;
                }
                channel.conduction+=p.plasmaAttack*(target-channel.conduction);
                const float character=v[3],offset=(character-.5f)*.2f;
                y=channel.conduction*(std::tanh((2.f+8.f*character)*(voltage+offset))-std::tanh((2.f+8.f*character)*offset));
                channel.tone+=p.toneAlpha*(y-channel.tone);y=channel.dc.Process(channel.tone)*p.output;
                if(plasmaMode==1)y*=p.hybridMakeup;
                conductionTarget=std::max(conductionTarget,target);
            } else if(type==4) {
                const float a=std::abs(x)>channel.envelope?p.ferroAttack:p.responseAlpha;channel.envelope+=a*(std::abs(x)-channel.envelope);
                if(p.tick%controlInterval==1) {
                    const float base=20.f*std::pow(900.f,v[0]);const float cutoff=std::clamp(base*std::pow(2.f,6.f*v[2]*(2.f*v[4]-1.f)*std::min(channel.envelope*4.f,1.f)),20.f,std::min(18000.f,static_cast<float>(p.highRate/3.)));
                    channel.filter.SetFreq(cutoff);p.actualCutoff[c]=cutoff;
                }
                channel.filter.Process(std::tanh(1.5f*x));y=channel.dc.Process(channel.filter.Low())*p.output;
            } else if(type==5) {
                const float voltage = neonVoltage(x, p.drive, p.symmetry, p.bias);
                // Evaluate both samples with the same curve during automation.
                const float previous = neonVoltage(channel.neonPreviousInput, p.drive, p.symmetry, p.bias);
                y = foldNeonAntialiased(channel.folder, voltage, previous, p.foldRate);
                channel.neonPreviousInput = x;
                y -= p.neonRest;
                foldTarget = std::max(foldTarget, std::abs(voltage) > 1.f ? 1.f : 0.f);
                channel.tone+=p.toneAlpha*(y-channel.tone);y=channel.dc.Process(channel.tone)*p.output;
            }
            samples[c]=std::isfinite(y)?y:0.f;
        }
        if(type==2)p.conductionMean+=p.meterAlpha*(conductionTarget-p.conductionMean);
        if(type==5)p.foldMean+=p.meterAlpha*(foldTarget-p.foldMean);
        up.getChannel(0)[n]=samples[0];up.getChannel(1)[n]=samples[1];
    }
    oversampler.downsample(block);
    const int delay=highQuality?p.shaperDelay:p.delay;
    const auto index=(p.write+p.pad.size()-static_cast<std::size_t>(delay))%p.pad.size();
    const auto out=delay>0?p.pad[index]:p6::StereoSample{left,right};p.pad[p.write]={left,right};p.write=(p.write+1)%p.pad.size();
    // Decimate only the UI history: 32 points span 248 base-rate samples.
    for(std::size_t c=0;c<2;++c)p.scopePower[c]+=p.scopeAlpha*(inputChannels[c]*inputChannels[c]-p.scopePower[c]);
    const int other=1-p.scopeChannel;
    if(p.scopePower[static_cast<std::size_t>(other)]>1.2f*p.scopePower[static_cast<std::size_t>(p.scopeChannel)]+1.e-12f)p.scopeChannel=other;
    if(p.scopeTick++%8==0){p.input[p.scope]=inputChannels[static_cast<std::size_t>(p.scopeChannel)];p.wet[p.scope]=static_cast<float>(p.scopeChannel==0?out.left:out.right);p.scope=(p.scope+1)%p.input.size();}
    return out;
}
DeviceTelemetry CustomCharacter::telemetry() const noexcept
{
    const auto& p=*p_;DeviceTelemetry t;
    t.values={p.conductionMean,p.threshold,static_cast<float>(std::sqrt(p.tapPower[0])),static_cast<float>(std::sqrt(p.tapPower[1])),static_cast<float>(std::sqrt(p.tapPower[2])),p.actualCutoff[static_cast<std::size_t>(p.scopeChannel)],p.channels[static_cast<std::size_t>(p.scopeChannel)].envelope,p.foldMean};
    for(std::size_t i=0;i<32;++i){const auto k=(p.scope+i)%32;t.input[i]=p.input[k];t.wet[i]=p.wet[k];}return t;
}
}
