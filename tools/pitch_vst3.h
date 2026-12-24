// Independent VST3 host. Measure the fundamental at the audio output,
// including host MIDI mapping, transport to the plugin and its voice DSP.
static int pitchSweep(const char* path) {
    juce::ScopedJuceInitialiser_GUI gui;
    auto host=std::make_unique<Render>(0,false,path);
    double centre=0.;
    for(int raw:{8192,8193,8256,8319,8320,8448,9216,10240,12288,14336,16383,
                 14336,12288,8192,8191,8064,6144,4096,2048,0,8192}) {
        double last=0.,first=0.,end=0.;
        int count=0;
        for(int b=0;b<128;++b){
            host->buffer.clear();
            host->midi.clear();
            if(!b){
                if(!centre)host->midi.addEvent(juce::MidiMessage::noteOn(1,69,.8f),0);
                host->midi.addEvent(juce::MidiMessage::pitchWheel(1,raw),17);
            }
            host->plugin->processBlock(host->buffer,host->midi);
            for(int i=0;i<block;++i) {
                const double x=host->buffer.getSample(0,i);
                if(!std::isfinite(x))return 2;
                if(b>=48 && last<0 && x>=0){
                    end=b*block+i-x/(x-last);
                    if(!count)first=end;
                    ++count;
                }
                last=x;
            }
        }
        if(count<4)return 3;
        const double hz=rate*(count-1)/(end-first);
        if(!centre)centre=hz;
        const double cents=1200.*std::log2(hz/centre);
        const double expected=200.*(raw-8192)/(raw>=8192?8191.:8192.);
        std::cout<<"Pitch raw="<<raw<<" Hz="<<hz<<" cents="<<cents<<" expected="<<expected<<std::endl;
        if(std::abs(cents-expected)>2.)return 4;
    }
    return 0;
}
