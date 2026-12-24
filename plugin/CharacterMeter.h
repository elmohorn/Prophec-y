#pragma once
#include <array>
#include <cmath>

namespace p6plugin {
// K weighting for relative energy only. No gating by LUFS or audio-path EQ.
// Bilinear shelf and high-pass, shared coefficients for the four meter inputs.
class CharacterMeter {
    struct Filter {
        double b0{},b1{},b2{},a1{},a2{};
        struct State { double u{},v{}; };
        double run(double x, State& s) const noexcept {
            const double y=b0*x+s.u;
            s.u=b1*x-a1*y+s.v;
            s.v=b2*x-a2*y;
            return y;
        }
    } shelf, highpass;
    struct Channel { Filter::State s,h; };
    std::array<Channel,4> channels{};
public:
    void prepare(double rate) noexcept {
        auto stage=[rate](double hz,double q,double hi,double mid) {
            const double k=std::tan(3.141592653589793*hz/rate), d=1+k/q+k*k;
            return Filter{(hi+mid*k/q+k*k)/d,2*(k*k-hi)/d,(hi-mid*k/q+k*k)/d,
                          2*(k*k-1)/d,(1-k/q+k*k)/d};
        };
        shelf=stage(1681.974450955533,.7071752369554196,1.584864701130855,1.258720930232562);
        highpass=stage(38.13547087602444,.5003270373238773,1.,0.);
        highpass.b0=highpass.b2=1.; highpass.b1=-2.;
        reset();
    }
    void reset() noexcept { channels={}; }
    double energy(int i,double x) noexcept {
        auto& c=channels[i];
        const double y=highpass.run(shelf.run(x,c.s),c.h);
        return y*y;
    }
};
}
