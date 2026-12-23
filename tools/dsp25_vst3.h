// Included by the independent Windows test host after vst3_render.h.
#include "dsp25_events.h"

namespace dsp25 {
inline int windowsRun(const char* path, const char* csv) {
    juce::ScopedJuceInitialiser_GUI gui;
    std::ofstream out(csv);
    out.exceptions(std::ios::failbit | std::ios::badbit);
    out << "character,rate,block,frame,midi,wall_us,budget_us,peak\n";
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
    out.close();
    return 0;
}
}
