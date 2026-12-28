// Independent 48 kHz K-weighted relative energy. Extra CLI argument prints
// the full matrix. CI samples a single input across all devices.
#include "CharacterFx.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
using namespace p6plugin;
struct K {
    double a{},b{},c{},d{};
    double operator()(double x) {
        double t=x+1.69065929318241*a-.73248077421585*b;
        const double v=1.53512485958697*t-2.69169618940638*a+1.19839281085285*b;
        b=a; a=t;
        t=v+1.99004745483398*c-.99007225036621*d;
        const double y=t-2*c+d;
        d=c; c=t;
        return y;
    }
};

// A matched overall level can hide a notch at the actual note. Measure
// both channels independently so stereo spread cannot cancel in the test.
static bool springKeepsFundamental()
{
    CharacterFx fx;
    fx.prepare(48000);
    CharacterState state;
    applyFactoryCharacterVoicings(state);
    state.type=3;
    state.autoLevel=state.matchedLevel=true;
    fx.setState(state);
    double lCos=0,lSin=0,rCos=0,rSin=0;
    constexpr double amplitude=.14;
    for(int i=0;i<144000;++i){
        const double phase=i*110.*6.283185307179586/48000.;
        double x=0;
        for(int k=1;k<=16;++k)x+=amplitude*std::sin(k*phase)/k;
        fx.advanceRoute();
        const auto y=fx.process({x,x});
        if(i<96000)continue;
        lCos+=y.left*std::cos(phase);
        lSin+=y.left*std::sin(phase);
        rCos+=y.right*std::cos(phase);
        rSin+=y.right*std::sin(phase);
    }
    const double ratio=std::sqrt(.5*(lCos*lCos+lSin*lSin+rCos*rCos+rSin*rSin))/(24000.*amplitude);
    return ratio>.7079 && ratio<1.413; // +/-3 dB
}

int main(int argc,char** argv) {
    if(argc==1 && !springKeepsFundamental())return 4;
    if(argc==1) {
        CharacterFx spring;
        spring.prepare(48000);
        CharacterState s;
        applyFactoryCharacterVoicings(s);
        s.type=3;
        s.autoLevel=s.matchedLevel=true;
        s.custom[1][5]=1.f;
        spring.setState(s);
        double energy=0,reference=0;
        for(int n=0;n<9600;++n) {
            const double phase=n*220.*6.2831853/48000;
            const double x=.5*(.8*std::sin(phase)+.2*std::sin(3*phase));
            spring.advanceRoute();
            const auto y=spring.process({x,x});
            reference+=x*x;
            energy+=.5*(y.left*y.left+y.right*y.right);
        }
        if(!std::isfinite(energy) || energy>2*reference || energy<=0)return 3;
    }
    const int mode=argc>1?argv[1][0]-'0':2; // 0 off, 1 legacy, 2 matched
    for(int type=1;type<=6;++type) for(double amp:{.05,.25,1.,3.}) for(double hz:{110.,440.,1760.}) {
        if(argc==1 && (amp!=1. || hz!=440.))continue;
        CharacterFx fx;
        fx.prepare(48000);
        CharacterState state;
        applyFactoryCharacterVoicings(state);
        state.type=type;
        state.autoLevel=mode!=0;
        state.matchedLevel=mode==2;
        fx.setState(state);
        double dry[3]{},wet[3]{},peak=0;
        K input,left,right;
        for(int i=0;i<144000;++i) {
            const double phase=i*hz*6.2831853/48000;
            const double x=amp*(.7*std::sin(phase)+.2*std::sin(2*phase)+.1*std::sin(5*phase));
            fx.advanceRoute();
            const auto y=fx.process({x,x});
            const int j=i<9600?0:i<96000?1:2;
            const double a=input(x),l=left(y.left),r=right(y.right);
            dry[j]+=a*a;
            wet[j]+=.5*(l*l+r*r);
            peak=std::max({peak,std::abs(y.left),std::abs(y.right)});
        }
        auto delta=[&](int j){return 10*std::log10(wet[j]/dry[j]);};
        std::printf("%d %.2f %.0f %.2f %.2f %.2f %.2f\n",type,amp,hz,delta(0),delta(1),delta(2),peak/amp);
        if(!std::isfinite(delta(2)) || (mode==2 && std::abs(delta(2))>1.))return 1;
        state.bypass=true;
        fx.setState(state);
        for(int i=0;i<1000;++i) {
            fx.advanceRoute();
            const auto y=fx.process({.25,-.1});
            if(i>900 && (y.left!=.25 || y.right!=-.1))return 2;
        }
    }
}
