// Included by the independent Windows test host after vst3_render.h.
#include "dsp25_events.h"

namespace dsp25 {
inline int windowsRun(const char* path, const char* csv) {
    juce::ScopedJuceInitialiser_GUI gui;
    std::ofstream out(csv);
    out.exceptions(std::ios::failbit | std::ios::badbit);
    out << "character,rate,block,frame,midi,wall_us,budget_us,peak\n";
    // DSP-31: compare the same absolute MIDI timeline with 64-frame output.
    // Capture after stopping the block timer. Never write files from the worker.
    std::ofstream parity(std::string(csv)+".parity.csv");
    parity.exceptions(std::ios::failbit | std::ios::badbit);
    parity << "character,rate,block,frames,different_frames,first_diff,max_delta,max_boundary_curvature,max_interior_curvature,late,late_marked,marked_blocks\n";
    std::vector<std::array<float,2>> reference;
    for (int type : {1,5,6}) for (int hz : {48000,96000}) for (int size : {64,128,256}) {
        auto host=std::make_unique<Render>(type,false,path);
        auto& processor=*host->plugin;
        processor.releaseResources();
        processor.setRateAndBufferSizeDetails(hz,size);
        processor.prepareToPlay(hz,size);
        const auto events=score(hz);
        juce::AudioBuffer<float> audio(2,size);
        auto& midi=host->midi;
        const int count=9*hz/4/size;
        std::vector<std::array<float,2>> capture(count*size);
        struct Row { bool sent; double us; float peak; };
        std::vector<Row> rows(count);
        std::exception_ptr error;
        std::atomic<bool> done{false};
        std::thread worker([&] {
            try {
                juce::ScopedNoDenormals guard;
                size_t index=0;
                for (int b=0;b<count;++b) {
                    const int frame=b*size;
                    midi.clear();
                    audio.clear();
                    const auto first=index;
                    while(index<events.size() && events[index].frame<frame+size) {
                        const auto e=events[index++];
                        const std::uint8_t bytes[]{std::uint8_t(e.status),std::uint8_t(e.number),std::uint8_t(e.value)};
                        if(!midi.addEvent(bytes,3,e.frame-frame)) throw std::runtime_error("MIDI");
                    }
                    const auto begin=Clock::now();
                    processor.processBlock(audio,midi);
                    const auto elapsed=Clock::now()-begin;
                    float peak=0;
                    for(int ch=0;ch<2;++ch) for(int i=0;i<size;++i) {
                        const float x=audio.getSample(ch,i);
                        if(!std::isfinite(x)) throw std::runtime_error("Nonfinite VST3 sample");
                        capture[frame+i][ch]=x;
                        peak=std::max(peak,std::abs(x));
                    }
                    rows[b]={first!=index,std::chrono::duration<double,std::micro>(elapsed).count(),peak};
                }
                if(index!=events.size()) throw std::runtime_error("Incomplete score");
            } catch(...) { error=std::current_exception(); }
            done=true;
        });
        while(!done) juce::MessageManager::getInstance()->runDispatchLoopUntil(10);
        worker.join();
        if(error) std::rethrow_exception(error);
        if(size==64) reference=capture;
        const int start=hz/4;
        // Compare a common prefix rounded down to the largest block size.
        const int end=(9*hz/4/256)*256;
        int different=0, firstDiff=-1, late=0, lateMarked=0, marked=0;
        double delta=0, boundary=0, interior=0;
        std::vector<bool> flags(count);
        for(int i=start;i<end;++i) {
            if(capture[i]!=reference[i]) {
                ++different;
                if(firstDiff<0) firstDiff=i;
            }
            for(int ch=0;ch<2;++ch) {
                const double x=capture[i][ch];
                delta=std::max(delta,std::abs(x-reference[i][ch]));
                const double d=std::abs(x-2.*capture[i-1][ch]+capture[i-2][ch]);
                auto& peak=(i%size<2)?boundary:interior;
                peak=std::max(peak,d);
                if(d>.01) flags[i/size]=true;
            }
        }
        for(int b=0;b<count;++b) {
            if(b*size<start || b*size>=end) continue;
            const bool missed=rows[b].us>1.e6*size/hz;
            late+=missed;
            marked+=flags[b]?1:0;
            lateMarked+=(missed && flags[b])?1:0;
        }
        parity<<type<<','<<hz<<','<<size<<','<<end-start<<','<<different<<','<<firstDiff<<','
              <<delta<<','<<boundary<<','<<interior<<','<<late<<','<<lateMarked<<','<<marked<<'\n';
        float maximum=0;
        for(int b=0;b<count;++b) {
            if(b*size<hz/4) continue;
            const auto& r=rows[b];
            maximum=std::max(maximum,r.peak);
            out<<type<<','<<hz<<','<<size<<','<<b*size<<','<<r.sent<<','<<r.us<<','
               <<1.e6*size/hz<<','<<r.peak<<'\n';
        }
        if(maximum==0) throw std::runtime_error("Silent VST3");
    }
    parity.close();
    out.close();
    return 0;
}
}
