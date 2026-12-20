// Impulse response at selected DFT bins, using the production filter classes.
#include "p6/P6Voice.h"
#include <array>
#include <cmath>
#include <iostream>
#include <numbers>

struct Bin {
    double c, s, a{}, b{};
    explicit Bin(double hz) {
        const double w=2*std::numbers::pi*hz/96000;
        c=std::cos(w);
        s=std::sin(w);
    }
    void push(double x) {
        double y=x+2*c*a-b;
        b=a;
        a=y;
    }
    double db() const { return 20*std::log10(std::hypot(a-c*b,s*b)); }
};

int main() {
    std::cout<<"raw,hz,res,g50,g110,g440,g1000,hp_lp440_g110\n";
    for (int raw=0;raw<=164;++raw) {
        p6::P6Voice voice;
        voice.prepare(48000,1,2);
        p6::VoiceParams p;
        p.highPass.cutoffControl=raw;
        voice.setParams(p);
        voice.noteOn(60);
        double hz=voice.process().highPassCutoffHz;
        for (double res:{0.,.5,1.}) {
            p6::CandidateHighPass2Pole hp;
            p6::CandidateLowPass4Pole lp;
            hp.prepare(96000);
            lp.prepare(96000);
            std::array bins{Bin(50),Bin(110),Bin(440),Bin(1000)};
            Bin series(110);
            for (int i=0;i<480000;++i) {
                double y=hp.process(i==0 ? .01 : 0.,hz,res);
                for (auto& bin:bins) bin.push(y*100);
                series.push(lp.process(y,440.,0.,1.)*100);
            }
            std::cout<<raw<<','<<hz<<','<<res;
            for (auto& bin:bins) std::cout<<','<<bin.db();
            std::cout<<','<<series.db()<<'\n';
        }
    }
}
