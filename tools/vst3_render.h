// Included only in the dedicated test host. Never link the plugin's shared
// code here: the binary under test must come from the downloaded VST3.
struct Render {
    juce::AudioPluginFormatManager manager;
    std::unique_ptr<juce::AudioPluginInstance> plugin;
    std::unique_ptr<juce::AudioProcessorEditor> editor;
    juce::AudioBuffer<float> buffer{2,block};
    juce::MidiBuffer midi;
    Audio firstBlock{};

    void set(const char* name,float value) {
        for (auto* p : plugin->getParameters()) {
            if (p->getName(128) != name) continue;
            p->beginChangeGesture();
            p->setValueNotifyingHost(value);
            p->endChangeGesture();
            if (std::abs(p->getValue()-value) > .001f)
                throw std::runtime_error(std::string("Parameter rejected: ")+name);
            return;
        }
        throw std::runtime_error(std::string("Missing parameter: ")+name);
    }

    Render(int type,bool visible,const char* path) {
        auto format=std::make_unique<juce::VST3PluginFormat>();
        juce::OwnedArray<juce::PluginDescription> types;
        format->findAllTypesForFile(types,juce::String::fromUTF8(path));
        if (types.size()!=1 || types[0]->name!="P6 Core")
            throw std::runtime_error("Unexpected VST3 class");
        manager.addFormat(std::move(format));
        juce::String error;
        plugin=manager.createPluginInstance(*types[0],rate,block,error);
        if (!plugin) throw std::runtime_error(error.toStdString());
        set("DSP Oversampling",1.f/3);
        set("Prophec-y Module",type==1 ? 1.f : 0.f);
        set("Character Custom Module",type>=2 && type<=5 ? (type-1)/4.f : 0.f);
        set("Rotary Selected",type==6 ? 1.f : 0.f);
        set("Prophec-y Bypass",0);
        plugin->setRateAndBufferSizeDetails(rate,block);
        plugin->prepareToPlay(rate,block);
        if (plugin->getTotalNumOutputChannels()!=2) throw std::runtime_error("Expected stereo");
        midi.ensureSize(2048);
        // Flush pending parameter changes through the VST3 process queue
        // before the WebView subscribes. Identical pre-roll for both runs.
        process(firstBlock,false);
        if (visible) {
            editor.reset(plugin->createEditorAndMakeActive());
            if (!editor) throw std::runtime_error("No WebView editor");
            editor->addToDesktop(juce::ComponentPeer::windowHasTitleBar);
            editor->setTopLeftPosition(0,0);
            editor->setVisible(true);
        }
    }
    void process(Audio& audio,bool start) {
        juce::ScopedNoDenormals guard;
        midi.clear();
        if(start) for (int n:notes) midi.addEvent(juce::MidiMessage::noteOn(1,n,.85f),0);
        buffer.clear();
        plugin->processBlock(buffer,midi);
        for(int i=0;i<block;++i) {
            audio[2*i]=buffer.getSample(0,i);
            audio[2*i+1]=buffer.getSample(1,i);
        }
    }
    void telemetry(float) {} // Native 20 Hz JUCE bridge is already running.
    ~Render() {
        editor.reset();
        plugin->releaseResources();
    }
};
