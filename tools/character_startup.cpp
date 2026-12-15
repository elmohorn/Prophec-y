// First three seconds after preparing each insert with factory controls.
#include "CharacterFx.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

int main()
{
    std::puts("type,rate,start_peak,peak_after_100ms,peak_after_400ms,peak_after_1s,peak_after_2s");
    for (int rate : {44100,48000,96000}) {
        for (int type=1;type<p6plugin::kCharacterTypes;++type) {
            p6plugin::CharacterFx fx;
            fx.prepare(rate);
            p6plugin::CharacterState state;
            state.type=type;
            p6plugin::applyFactoryCharacterVoicings(state);
            fx.setState(state);
            std::printf("%d,%d",type,rate);
            int i=0;
            for (int end : {rate/10,rate*4/10,rate,rate*2,rate*3}) {
                double peak=0;
                for (;i<end;++i) {
                    fx.advanceRoute();
                    auto y=fx.process({0,0});
                    if (!std::isfinite(y.left) || !std::isfinite(y.right)) return 1;
                    peak=std::max({peak,std::abs(y.left),std::abs(y.right)});
                }
                std::printf(",%.9g",peak);
            }
            std::puts("");
        }
    }
}
