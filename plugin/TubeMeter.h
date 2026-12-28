#pragma once
#include "p6/P6Engine.h"
#include <algorithm>
#include <cmath>

namespace p6plugin {
// Accumulate aligned stereo input and final insert output over the same
// 200 ms. No logarithms on the audio thread. Zero denotes no usable reading.
class TubeMeter {
    struct Channel {
        double high{}, low{};
        double band(double x,double a,double b) noexcept {
            high+=a*(x-high);
            low+=b*(high-low);
            return high-low;
        }
    };
    struct Window {
        double power{}, band{}, peak{};
        void add(p6::StereoSample s,Channel* channels,double a,double b) noexcept {
            const double l=channels[0].band(s.left,a,b),r=channels[1].band(s.right,a,b);
            power+=s.left*s.left+s.right*s.right;
            band+=l*l+r*r;
            peak=std::max({peak,std::abs(s.left),std::abs(s.right)});
        }
    };
    Channel channels[4]{};
    Window in{},out{};
    int samples{},length{1};
    double hi{},lo{};
public:
    float body{},crest{},level{};
    void reset() noexcept {
        for(auto& c:channels)c={};
        in=out={};
        samples=0;
        body=crest=level=0;
    }
    void prepare(double rate) noexcept {
        length=std::max(1,int(.2*rate));
        hi=-std::expm1(-6.283185307179586*420./rate);
        lo=-std::expm1(-6.283185307179586*55./rate);
        reset();
    }
    void push(p6::StereoSample dry,p6::StereoSample result) noexcept {
        in.add(dry,channels,hi,lo);
        out.add(result,channels+2,hi,lo);
        if(++samples<length)return;
        const double floor=2.e-8*length;
        level=body=crest=0;
        if(in.power>floor && out.power>floor){
            level=static_cast<float>(out.power/in.power);
            if(in.band>floor && out.band>floor)
                body=static_cast<float>(out.band/in.band);
            const double peakRatio=out.peak/in.peak;
            crest=static_cast<float>(peakRatio*peakRatio*in.power/out.power);
        }
        in=out={};
        samples=0;
    }
};
}
