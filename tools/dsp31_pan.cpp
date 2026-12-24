// Compare the first stereo sample following a Pan Spread step with a
// sample-aligned control. Each pair starts with identical voice histories.
#include "p6/P6Engine.h"
#include <iostream>
#include <cmath>
#include <algorithm>
int main() {
    std::cout<<"rate,factor,voices,first_delta,settled_delta\n";
    for(int rate:{44100,48000,96000}) for(int factor:{1,2,4,8}) for(int count:{1,6}) {
        p6::P6Engine a,b;
        for(auto* engine:{&a,&b}) {
            engine->prepare(rate,factor);
            p6::VoiceParams p;
            p.ampSustain=1.;
            p.ampAttack=.001;
            engine->setVoiceParams(p);
            for(int j=0;j<count;++j) engine->noteOn(48+3*j,1.);
        }
        for(int i=0;i<rate/10;++i) { a.process(); b.process(); }
        a.setPanSpread(1.);
        double first=0.,settled=0.;
        for(int i=0;i<rate/40;++i) {
            if(i%16==0) a.setPanSpread(1.);
            const auto x=a.process(),y=b.process();
            const double d=std::max(std::abs(x.left-y.left),std::abs(x.right-y.right));
            if(!i) first=d;
            if(i>rate/100) settled=std::max(settled,d);
        }
        std::cout<<rate<<','<<factor<<','<<count<<','<<first<<','<<settled<<'\n';
    }
}
