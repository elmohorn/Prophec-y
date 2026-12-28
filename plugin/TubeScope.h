#pragma once
#include "RealtimeSnapshotMailbox.h"
#include "p6/P6Engine.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <algorithm>

namespace p6plugin {
// 60 ms at 10 kHz. Average into fixed-time bins, including fractional
// samples at rates such as 44.1 kHz. The UI finds a 38 ms triggered view.
struct TubeFrame {
    static constexpr int bins=600;
    std::array<float,bins> input{}, output{};
};
class TubeScope {
    RealtimeSnapshotMailbox<TubeFrame> mailbox;
    TubeFrame frame;
    int cursor{};
    double width{4.8}, remaining{4.8}, in{}, out{};
public:
    void prepare(double rate) noexcept {
        width=std::max(.8,rate/10000.);
        reset();
    }
    void reset() noexcept {
        cursor=0;remaining=width;
        in=out=0.;
    }
    void push(p6::StereoSample a,p6::StereoSample b) noexcept {
        const double x=.5*(a.left+a.right), y=.5*(b.left+b.right);
        double span=1.;
        while(span>=remaining){
            frame.input[cursor]=static_cast<float>((in+x*remaining)/width);
            frame.output[cursor]=static_cast<float>((out+y*remaining)/width);
            if(++cursor==TubeFrame::bins){
                (void)mailbox.publish(frame);
                cursor=0;
            }
            span-=remaining;
            remaining=width;
            in=out=0.;
        }
        in+=span*x;
        out+=span*y;
        remaining-=span;
    }
    bool read(TubeFrame& dst,std::uint32_t& generation) const noexcept {
        return mailbox.tryRead(dst,generation);
    }
};
}
