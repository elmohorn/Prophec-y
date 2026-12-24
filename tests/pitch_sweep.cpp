#include "p6/P6MidiRouter.h"
#include "p6/NrpnCodec.h"
#include <cmath>
#include <iostream>

int main()
{
    p6::P6PatchState patch;
    for(auto m:{p6::NrpnUpdate{0,24},{2,110},{3,127},{31,12},{45,164},{62,110},
                {66,127},{69,127},{77,127}})
        p6::applyRawNrpn(patch,m);
    p6::P6Engine engine;
    engine.prepare(48000,2);
    p6::P6PerformanceScheduler player(engine);
    player.prepare(48000);
    player.loadPatch(patch);
    p6::P6MidiRouter router;
    player.noteOn(69,1.);
    for(int channel:{1,16}) {
        for(int direction:{1,-1}) for(int i=0;i<16384;++i) {
            const int v=direction>0?i:16383-i;
            const std::uint8_t message[]{std::uint8_t(0xe0+channel-1),std::uint8_t(v&127),std::uint8_t(v>>7)};
            if(!router.process(message,patch,player).consumed)return 1;
            const double expected=(v-8192)*12./(v<8192?8192:8191);
            const auto point=router.bendTrace().front();
            if(point.channel!=channel || point.raw!=v || point.controllerReset ||
               router.pitchBendRaw14()!=v || std::abs(engine.pitchBendSemitones()-expected)>1.e-9) {
                std::cerr<<"Pitch discontinuity at "<<v<<'\n';
                return 2;
            }
            if(!std::isfinite(player.process().left))return 3;
        }
    }
    router.resetNrpn();
    player.loadPatch(patch);
    if(router.pitchBendRaw14()!=0 || engine.pitchBendSemitones()!=-12.)return 4;
    const std::uint8_t reset[]{0xbf,121,0};
    router.process(reset,patch,player);
    if(!router.bendTrace().front().controllerReset || engine.pitchBendSemitones()!=0.)return 5;
    router.setInputChannel(1,player);
    const std::uint8_t other[]{0xef,127,127};
    router.process(other,patch,player);
    if(router.bendTrace().front().channel || engine.pitchBendSemitones()!=0.)return 6;
}
