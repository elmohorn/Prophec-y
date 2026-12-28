#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace p6plugin {
// Surround the 12AX7 with a reversible low shelf and a stereo-linked gain
// pair. No dry samples are added. The delay matches the oversampler.
struct TubeHeadroom {
    double pole{}, release{}, smooth{}, lowIn[2]{}, lowOut[2]{};
    double peak{}, factor{1.};
    std::array<double,512> restore{};
    void reset() noexcept {
        lowIn[0]=lowIn[1]=lowOut[0]=lowOut[1]=peak=0.;
        factor=1.;
        restore.fill(1.);
    }
    void prepare(double rate) noexcept {
        pole=-std::expm1(-6.283185307179586*175./rate);
        release=std::exp(-1./(.055*rate));
        smooth=-std::expm1(-1./(.00035*rate));
        reset();
    }
    static constexpr double depth=.19;
    double pre(double x,int c) noexcept {
        lowIn[c]+=pole*(x-lowIn[c]);
        return x-depth*lowIn[c];
    }
    double post(double x,int c) noexcept {
        // Solve y = x - depth * LP(x) for x using the previous LP state.
        const double z=(x+depth*(1.-pole)*lowOut[c])/(1.-depth*pole);
        lowOut[c]+=pole*(z-lowOut[c]);
        return z;
    }
    void input(float& l,float& r,std::size_t write) noexcept {
        const auto a=pre(l,0), b=pre(r,1);
        peak=std::max({std::abs(a),std::abs(b),peak*release});
        const double target=std::sqrt(1.+std::min(63.,1.69*peak*peak));
        factor+=smooth*(target-factor);
        restore[write]=factor;
        l=static_cast<float>(a/factor);
        r=static_cast<float>(b/factor);
    }
};
}
