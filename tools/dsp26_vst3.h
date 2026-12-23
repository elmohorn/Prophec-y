// Same process, serial audio thread, one shared block deadline. Only the
// first instance opens an editor. No browser polling or disk IO in the loop.
namespace dsp26 {
inline std::uint64_t cpuTicks() {
    FILETIME created{}, exited{}, kernel{}, user{};
    if (!GetThreadTimes(GetCurrentThread(),&created,&exited,&kernel,&user))
        throw std::runtime_error("GetThreadTimes");
    auto ticks=[](FILETIME t) {
        return (std::uint64_t(t.dwHighDateTime)<<32) | t.dwLowDateTime;
    };
    return ticks(kernel)+ticks(user);
}
inline int run(int type, bool visible, int count, const char* audio, const char* path) {
    if(count!=1 && count!=4) return 2;
    std::vector<std::unique_ptr<Render>> hosts;
    for(int i=0;i<count;++i)
        hosts.push_back(std::make_unique<Render>(type,visible && i==0,path));
    constexpr int warm=750, measured=11250; // 2 s + 30 s at 48 kHz / 128
    static_assert(rate==48000 && block==128);
    const auto score=dsp25::score(rate);
    std::vector<dsp25::Event> events;
    for(int repeat=0;repeat<16;++repeat) for(auto e:score) {
        e.frame+=repeat*2*rate;
        events.push_back(e);
    }
    struct Row { double us, startLag; bool sent; };
    std::vector<Row> rows(measured);
    std::vector<Audio> samples(measured*count);
    std::atomic<bool> done{};
    std::exception_ptr failure;
    double cpuMs=0, elapsedMs=0;
    std::cout<<"READY"<<std::endl;
    std::thread worker([&] {
        try {
            juce::ScopedNoDenormals guard;
            std::string line;
            if(!std::getline(std::cin,line) || line!="GO") throw std::runtime_error("Missing GO");
            size_t next=0;
            auto origin=Clock::now();
            std::uint64_t initial=0;
            for(int i=-warm;i<measured;++i) {
                if(i==0) {initial=cpuTicks(); origin=Clock::now();}
                const auto target=origin+std::chrono::nanoseconds((i<0?i+warm:i)*1000000000LL*block/rate);
                const int frame=(i+warm)*block;
                const auto first=next;
                while(next<events.size() && events[next].frame<frame+block) ++next;
                for(auto& h:hosts) {
                    h->buffer.clear();
                    h->midi.clear();
                    for(auto j=first;j<next;++j) {
                        auto e=events[j];
                        const std::uint8_t msg[]{std::uint8_t(e.status),std::uint8_t(e.number),std::uint8_t(e.value)};
                        if(!h->midi.addEvent(msg,3,e.frame-frame)) throw std::runtime_error("MIDI");
                    }
                }
                std::this_thread::sleep_until(target);
                const auto start=Clock::now();
                for(auto& h:hosts) h->plugin->processBlock(h->buffer,h->midi);
                const auto end=Clock::now();
                if(i<0) continue;
                rows[i]={std::chrono::duration<double,std::micro>(end-start).count(),
                         std::chrono::duration<double,std::micro>(start-target).count(),first!=next};
                for(int n=0;n<count;++n) for(int ch=0;ch<2;++ch)
                    for(int j=0;j<block;++j)
                        samples[i*count+n][2*j+ch]=hosts[n]->buffer.getSample(ch,j);
            }
            elapsedMs=std::chrono::duration<double,std::milli>(Clock::now()-origin).count();
            cpuMs=(cpuTicks()-initial)*.0001; // coarse on Windows, whole take only
            if(next!=events.size()) throw std::runtime_error("Incomplete score");
            if(visible) {
                std::cout<<"FINISHED"<<std::endl;
                if(!std::getline(std::cin,line)||line!="ACK") throw std::runtime_error("Missing ACK");
            }
        } catch(...) {failure=std::current_exception();}
        done=true;
    });
    while(!done) juce::MessageManager::getInstance()->runDispatchLoopUntil(10);
    worker.join();
    if(failure) std::rethrow_exception(failure);
    for(int n=0;n<count;++n) {
        float peak=0;
        for(int i=0;i<measured;++i) for(float v:samples[i*count+n]) {
            if(!std::isfinite(v)) throw std::runtime_error("Nonfinite sample");
            peak=std::max(peak,std::abs(v));
        }
        if(peak==0) throw std::runtime_error("Silent instance");
    }
    std::ofstream raw(audio,std::ios::binary);
    raw.write(reinterpret_cast<const char*>(samples.data()),samples.size()*sizeof(Audio));
    raw.close();
    std::ofstream log(std::string(audio)+".csv");
    log<<"us,start_lag_us,midi\n";
    for(auto r:rows) log<<r.us<<','<<r.startLag<<','<<r.sent<<'\n';
    log.close();
    if(!raw||!log) throw std::runtime_error("Write");
    std::cout<<"RESULT "<<cpuMs<<','<<elapsedMs<<std::endl;
    return 0;
}
}
