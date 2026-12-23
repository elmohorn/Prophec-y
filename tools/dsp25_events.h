#pragma once
#include <vector>
#include <algorithm>

namespace dsp25 {
struct Event { int frame, status, number, value; };
// 250 ms warm-up, then two seconds of MIDI. Same absolute sample offsets
// for each block size, including events away from block boundaries.
inline std::vector<Event> score(int rate) {
    std::vector<Event> events;
    auto send = [&](int ms, int status, int n, int v) {
        events.push_back({rate*ms/1000,status,n,v});
    };
    constexpr int notes[]{48,52,55,60,64,67};
    send(0,144,36,80);
    send(135,128,36,0);
    send(250,176,1,96);
    send(337,176,64,127);
    send(393,144,72,127);
    send(447,128,72,0);
    for (int i=0; i<8; ++i) {
        for (int n:notes) {
            send(250+i*193,144,n+i%3,i%2?48:127);
            send(417+i*193,128,n+i%3,0);
        }
    }
    send(1837,176,64,0);
    std::stable_sort(events.begin(),events.end(),[](auto a,auto b){return a.frame<b.frame;});
    return events;
}
}
