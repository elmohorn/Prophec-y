#include "PluginProcessor.h"
#include "ui/web/WebParameters.h"
#include <set>
#include "PluginStateCodec.h"
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <functional>
#include <vector>
#include <thread>

struct PauseOnChange final : juce::AudioProcessorParameter::Listener {
    std::atomic<bool> entered{},proceed{};
    void parameterValueChanged(int,float) override {
        entered.store(true,std::memory_order_release);
        while(!proceed.load(std::memory_order_acquire))std::this_thread::yield();
    }
    void parameterGestureChanged(int,bool) override {}
};
struct StoppedHost final : juce::AudioPlayHead {
    juce::Optional<PositionInfo> getPosition() const override {
        PositionInfo position;
        position.setPpqPosition(0.0);
        position.setBpm(120.0);
        position.setIsPlaying(false);
        return position;
    }
};
struct Watchdog {
    std::atomic<bool> done{};
    std::thread thread{[this]{for(int i=0;i<800;++i){if(done.load(std::memory_order_acquire))return;std::this_thread::sleep_for(std::chrono::milliseconds(50));}std::cerr<<"restore probe timed out\n";std::_Exit(124);}};
    ~Watchdog(){done.store(true,std::memory_order_release);thread.join();}
};
static bool checkWebParameters()
{
    auto source = std::make_unique<P6AudioProcessor>();
    auto restored = std::make_unique<P6AudioProcessor>();
    juce::MemoryBlock init, session;
    source->getStateInformation(init);
    std::set<std::string> ids;
    p6plugin::visitWebParameters([&](const std::string& id){ ids.insert(id); });
    for (const auto& id : ids) {
        auto* from = source->parameters().getParameter(juce::String(id));
        auto* to = restored->parameters().getParameter(juce::String(id));
        if (!from || !to) {
            std::cerr << "Missing WebView parameter " << id << std::endl;
            return false;
        }
        // Isolate mutually exclusive FX selectors. Direct normalized writes can
        // retain 0.5 on a bool even though its effective value is true.
        // Exercise legal positions in the parameter’s own domain.
        source->setStateInformation(init.getData(), static_cast<int>(init.getSize()));
        for (float value : {0.f, .5f, 1.f}) {
            const float expected = from->convertTo0to1(from->convertFrom0to1(value));
            from->setValueNotifyingHost(expected);
            source->getStateInformation(session);
            restored->setStateInformation(session.getData(), static_cast<int>(session.getSize()));
            if (std::abs(expected-to->getValue()) > .0011f) {
                std::cerr << "WebView restore mismatch " << id << " expected " << expected
                          << " got " << to->getValue() << std::endl;
                return false;
            }
        }
    }
    std::cout << ids.size() << " WebView parameters checked at three positions" << std::endl;
    return ids.size()==163;
}

static int checkSessionIdentity()
{
    auto first = std::make_unique<P6AudioProcessor>();
    auto second = std::make_unique<P6AudioProcessor>();
    auto& processor = *first;
    auto& reference = *second;
    const auto initial=processor.presetSnapshot();
    if(!initial.character.autoLevel || !initial.character.matchedLevel)return 26;
    auto historical=initial;
    historical.character.matchedLevel=false;
    historical.character.autoLevel=false;
    const auto previous=p6plugin::encodeState(historical);
    reference.setStateInformation(previous.data(),static_cast<int>(previous.size()));
    reference.loadMusicalPreset(initial,"test","Profile");
    const auto retained=reference.presetSnapshot();
    if(retained.character.matchedLevel || retained.character.autoLevel)return 27;
    // No library access is needed, even if the original user entry has gone.
    // Use the same display name for two IDs and restore into another instance.
    for (int trim : {0, 35}) {
        auto source = processor.presetSnapshot();
        source.presetAttenuation = static_cast<std::uint8_t>(trim);
        processor.loadMusicalPreset(source, "user-a", "Duplicate");
        reference.loadMusicalPreset(source, "user-b", "Duplicate");
        juce::MemoryBlock session;
        processor.getStateInformation(session);
        auto reopen = [&] { reference.setStateInformation(session.getData(), static_cast<int>(session.getSize())); };
        reopen();
        if (reference.activePresetName() != "Duplicate" || reference.presetDirty() ||
            !reference.matchesPreset("user-a", source) || reference.matchesPreset("user-b", source)) return 21;
        const auto oldValue = processor.parameters().getParameter(p6plugin::kTubeIDs[0])->getValue();
        processor.parameters().getParameter(p6plugin::kTubeIDs[0])->setValueNotifyingHost(oldValue > .5f ? 0.f : 1.f);
        processor.getStateInformation(session);
        reopen();
        auto changed = reference.presetSnapshot();
        if (!reference.presetDirty() || reference.matchesPreset("user-a", changed) ||
            !reference.matchesPreset("user-a", source) ||
            p6plugin::encodeState(changed) != p6plugin::encodeState(processor.presetSnapshot())) return 22;
        reference.parameters().getParameter(p6plugin::kTubeIDs[0])->setValueNotifyingHost(oldValue);
        if (reference.presetDirty()) return 23;
        const auto legacy = p6plugin::encodeState(source);
        reference.setStateInformation(legacy.data(), static_cast<int>(legacy.size()));
        if (reference.activePresetId().isNotEmpty() || reference.presetDirty()) return 24;
    }
    return 0;
}

int main(int argc, char** argv)
{
    Watchdog watchdog;
    juce::ScopedJuceInitialiser_GUI gui;
    if(argc==2 && juce::String(argv[1])=="--blocked-profiles") {
        auto synth=std::make_unique<P6AudioProcessor>();
        synth->prepareToPlay(48000,128);
        auto* master=synth->parameters().getParameter(p6plugin::kMasterOutputID);
        if(!master)return 40;
        master->setValueNotifyingHost(.42f);
        const float before=master->getValue();
        for(int pass=0;pass<2;++pass) {
            std::unique_ptr<juce::AudioProcessorEditor> panel(synth->createEditor());
            if(!panel)return 41;
            auto* child=panel->findChildWithID("prophecy-native-fallback");
            if(!child || !child->isVisible() || child->getNumChildComponents()<5)return 42;
            panel->setSize(1500,900);
            if(child->getBounds()!=panel->getLocalBounds() || master->getValue()!=before)return 43;
        }
        std::cout<<"Native editor opened twice with both profile paths blocked"<<std::endl;
        return 0;
    }
    if (!checkWebParameters()) return 25;
    if (const int result = checkSessionIdentity()) {
        std::cerr << "Session identity regression " << result << std::endl;
        return result;
    }
    P6AudioProcessor processor,reference;processor.prepareToPlay(48000,128);reference.prepareToPlay(48000,128);
    auto state=processor.presetSnapshot();state.character.type=4;state.masterOutputDb=-42.f;state.extras[6]=1;
    const auto bytes=p6plugin::encodeState(state);
    auto* selector=processor.parameters().getParameter(p6plugin::kMasterOutputID);
    PauseOnChange pause;selector->addListener(&pause);
    std::thread restore([&]{processor.setStateInformation(bytes.data(),static_cast<int>(bytes.size()));});
    const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(5);
    while(!pause.entered.load(std::memory_order_acquire)&&std::chrono::steady_clock::now()<deadline)std::this_thread::yield();
    if(!pause.entered.load(std::memory_order_acquire)){pause.proceed=true;restore.join();selector->removeListener(&pause);std::cerr<<"restore did not reach the controlled pause\n";return 2;}
    juce::AudioBuffer<float> audio(2,128),referenceAudio(2,128);juce::MidiBuffer midi;
    // NRPN arriving mid-restore must use the old calibration too. Compare the
    // complete audio with an untouched reference instance receiving the same MIDI.
    for(const auto& cc:std::array<std::pair<int,int>,4>{{{99,0},{98,67},{6,0},{38,80}}})
        midi.addEvent(juce::MidiMessage::controllerEvent(1,cc.first,cc.second),0);
    midi.addEvent(juce::MidiMessage::noteOn(1,60,.8f),1);
    bool audioMatchesOldState=true;
    for(int i=0;i<20;++i){
        processor.processBlock(audio,midi);reference.processBlock(referenceAudio,midi);
        for(int channel=0;channel<2;++channel)for(int n=0;n<128;++n)
            audioMatchesOldState=audioMatchesOldState&&std::abs(audio.getSample(channel,n)-referenceAudio.getSample(channel,n))<1.e-6f;
        midi.clear();
    }
    const auto type=processor.characterTelemetry().type;
    const auto rawMaster=processor.parameters().getRawParameterValue(p6plugin::kMasterOutputID)->load();
    const auto meters=processor.consumeOutputReadings();
    const float observedGain=meters.prePeak[0]>1.e-8f?meters.peak[0]/meters.prePeak[0]:-1.f;
    // A simultaneous save must wait for the writer and receive the complete
    // restored state. No host or GUI callback is made while holding the audio gate.
    std::atomic<bool> saveStarted{},saveFinished{};juce::MemoryBlock saved;
    std::thread saver([&]{saveStarted.store(true,std::memory_order_release);processor.getStateInformation(saved);saveFinished.store(true,std::memory_order_release);});
    while(!saveStarted.load(std::memory_order_acquire))std::this_thread::yield();
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    const bool coherentBefore=audioMatchesOldState && type==0 && observedGain>0.f && std::abs(observedGain-std::pow(10.f,p6plugin::kNewMasterDb/20.f))<.001f;
    const bool saveWaited=!saveFinished.load(std::memory_order_acquire);
    pause.proceed.store(true,std::memory_order_release);restore.join();saver.join();selector->removeListener(&pause);
    p6plugin::WrapperState savedState;const bool savedOk=p6plugin::decodeState({static_cast<const std::uint8_t*>(saved.getData()),saved.getSize()},savedState);
    for(int i=0;i<20;++i)processor.processBlock(audio,midi);
    const bool coherentAfter=processor.characterTelemetry().type==4
        && std::abs(processor.parameters().getRawParameterValue(p6plugin::kMasterOutputID)->load()+42.f)<.01f;
    const bool completeSave=savedOk&&savedState.character.type==4&&savedState.extras[6]==1&&std::abs(savedState.masterOutputDb+42.f)<.01f;
    std::cout<<"During paused restore: Character="<<type<<", host Master="<<rawMaster<<" dB, audio gain="<<observedGain
             <<"; audio matches old state="<<audioMatchesOldState<<", save waited="<<saveWaited<<", complete save="<<completeSave<<", coherent after="<<coherentAfter<<'\n';
    // Competing state writers must publish one complete state, never a
    // combination, while the stream continues to process blocks.
    auto a=processor.presetSnapshot(),b=a;
    a.character.type=2;a.masterOutputDb=-12.f;a.midiInputChannel=1;a.patch.rawPayload[1023]=31;
    b.character.type=5;b.masterOutputDb=-54.f;b.midiInputChannel=2;b.patch.rawPayload[1023]=213;
    a.character.plasmaMode=1;b.character.plasmaMode=0;
    const auto bytesA=p6plugin::encodeState(a),bytesB=p6plugin::encodeState(b);
    bool competingWritersCoherent=true;
    for(int iteration=0;iteration<24;++iteration) {
        std::atomic<bool> start{};std::atomic<int> finished{};
        auto load=[&](const std::vector<std::uint8_t>& data){
            while(!start.load(std::memory_order_acquire))std::this_thread::yield();
            processor.setStateInformation(data.data(),static_cast<int>(data.size()));finished.fetch_add(1,std::memory_order_release);
        };
        std::thread first(load,std::cref(bytesA)),second(load,std::cref(bytesB));
        start.store(true,std::memory_order_release);
        for(int n=0;n<500 && finished.load(std::memory_order_acquire)<2;++n)processor.processBlock(audio,midi);
        first.join();second.join();const auto current=processor.presetSnapshot();
        const bool matchesA=current.character.type==2&&current.character.plasmaMode==1&&std::abs(current.masterOutputDb+12.f)<.01f&&current.midiInputChannel==1&&current.patch.rawPayload[1023]==31;
        const bool matchesB=current.character.type==5&&current.character.plasmaMode==0&&std::abs(current.masterOutputDb+54.f)<.01f&&current.midiInputChannel==2&&current.patch.rawPayload[1023]==213;
        competingWritersCoherent=competingWritersCoherent&&(matchesA||matchesB);
    }
    std::cout<<"24 competing-writer rounds: "<<(competingWritersCoherent?"coherent":"mixed state observed")<<'\n';
    P6AudioProcessor sequencer;
    sequencer.prepareToPlay(48000,128);
    const auto sendSequenceNote = [&](int note) {
        midi.clear();
        for (const auto& [cc,value] : std::array<std::pair<int,int>,4>{{{99,2},{98,0},{6,0},{38,note}}})
            midi.addEvent(juce::MidiMessage::controllerEvent(1,cc,value),0);
        sequencer.processBlock(audio,midi);
        midi.clear();
    };
    sendSequenceNote(60);
    const bool edited = sequencer.editSequenceCell(0,0,72,100);
    const bool uiWon = sequencer.sequenceSnapshot().tracks[0][0].noteRaw == 72;
    sendSequenceNote(65);
    const bool midiWon = p6::decodeSequence(sequencer.presetSnapshot().patch).tracks[0][0].noteRaw == 65;
    auto qualityState=sequencer.presetSnapshot();
    qualityState.extras[0]=2; // saved 4× quality
    const auto qualityBytes=p6plugin::encodeState(qualityState);
    sequencer.setStateInformation(qualityBytes.data(),static_cast<int>(qualityBytes.size()));
    sequencer.processBlock(audio,midi);
    const bool deferredQuality=sequencer.activeOversampling()==2 && sequencer.presetSnapshot().extras[0]==2;
    sequencer.releaseResources();
    sequencer.prepareToPlay(48000,128);
    const bool appliedQuality=sequencer.activeOversampling()==4;
    sequencer.releaseResources();
    std::cout<<"Oversampling restoration: "<<(deferredQuality&&appliedQuality?"verified":"failed")<<'\n';
    std::cout<<"Sequence edit ordering: "<<(edited&&uiWon&&midiWon?"verified":"failed")<<'\n';
    P6AudioProcessor preview;
    StoppedHost stoppedHost;
    preview.setPlayHead(&stoppedHost);
    preview.prepareToPlay(48000,128);
    const bool previewEdited = preview.editSequenceCell(0,0,60,100);
    auto* play = preview.parameters().getParameter("runtime_sequence_play");
    play->setValueNotifyingHost(1.f);
    double previewEnergy = 0.0;
    for (int block = 0; block < 100; ++block) {
        midi.clear();
        preview.processBlock(audio,midi);
        for (int sample = 0; sample < audio.getNumSamples(); ++sample)
            previewEnergy += std::abs(audio.getSample(0,sample));
    }
    const bool stoppedHostPlay = previewEdited && previewEnergy > 0.001;
    // Browsing replaces the pattern but must preserve the live transport,
    // even when the incoming snapshot contains the opposite Play value.
    auto original = preview.presetSnapshot();
    original.extras[7] = 0;
    original.sequenceControls[1] = 3;
    const bool changed = preview.editSequenceCell(0,0,72,100);
    preview.processBlock(audio,midi);
    auto alternate = preview.presetSnapshot();
    alternate.extras[7] = 1;
    preview.loadMusicalPreset(original,"probe-a","Probe A");
    preview.processBlock(audio,midi);
    const bool restarted = preview.sequencePlaybackStep() == 0
        && preview.sequenceSnapshot().tracks[0][0].noteRaw == 60;
    bool advanced = false;
    for (int block = 0; block < 400; ++block) {
        preview.processBlock(audio,midi);
        advanced |= preview.sequencePlaybackStep() == 1;
    }
    play->setValueNotifyingHost(0.f);
    preview.processBlock(audio,midi);
    preview.loadMusicalPreset(alternate,"probe-b","Probe B");
    preview.processBlock(audio,midi);
    const bool browseTransport = changed && restarted && advanced
        && preview.sequencePlaybackStep() == -1 && play->getValue() < 0.5f
        && preview.sequenceSnapshot().tracks[0][0].noteRaw == 72;
    std::cout << "Preset browsing during Play and Stop: " << browseTransport << '\n';
    // The stopped host supplies 120 BPM. Returning to Internal must use
    // the stored 60 BPM without another patch edit. At 48 kHz, sixteenths
    // then advance at sample 12000 rather than 6000.
    const auto setRaw = [&](const char* id, float value) {
        auto* parameter=preview.parameters().getParameter(id);
        parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
    };
    setRaw("nrpn_0167",60.f);
    setRaw("nrpn_0163",6.f);
    setRaw("wrapper_clock_source",1.f);
    preview.processBlock(audio,midi);
    setRaw("wrapper_clock_source",0.f);
    play->setValueNotifyingHost(1.f);
    for(int block=0;block<80;++block)preview.processBlock(audio,midi);
    const bool firstStep=preview.sequencePlaybackStep()==0;
    for(int block=0;block<20;++block)preview.processBlock(audio,midi);
    const bool internalTempo=firstStep && preview.sequencePlaybackStep()==1;
    std::cout<<"Internal tempo after host clock: "<<internalTempo<<std::endl;
    preview.releaseResources();
    preview.setPlayHead(nullptr);
    std::cout << "Sequence Play with stopped host: " << stoppedHostPlay << '\n';
    processor.releaseResources();reference.releaseResources();
    return coherentBefore&&saveWaited&&completeSave&&coherentAfter&&competingWritersCoherent&&edited&&uiWon&&midiWon&&deferredQuality&&appliedQuality&&stoppedHostPlay&&browseTransport&&internalTempo?0:1;
}
