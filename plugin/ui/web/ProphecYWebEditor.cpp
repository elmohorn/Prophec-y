#include "ProphecYWebEditor.h"
#include "WebParameters.h"
#include "../../PluginProcessor.h"
#include "../../PluginEditor.h"
#include "BinaryData.h"
#include "../../CharacterFx.h"
#include "../../PresetLibrary.h"
#include "../preset/PresetBrowser.h"

#if !JUCE_WEB_BROWSER_RESOURCE_PROVIDER_AVAILABLE
 #error "Prophec-Y v3 requires a WebView resource provider; enable JUCE_USE_WIN_WEBVIEW2 on Windows"
#endif
#include <algorithm>
#include <array>
#include <cmath>

namespace {
juce::String property(const juce::var& object,const char* name){
    if(auto* o=object.getDynamicObject())return o->getProperty(name).toString();
    return {};
}
#if JUCE_WINDOWS
// Avoid the default profile beside the DAW executable. Hosts with different
// WebView2 settings must not contend for the same browser process.
juce::File profileForAttempt(int attempt)
{
    const auto root=juce::SystemStats::getEnvironmentVariable(
        attempt==0 ? "LOCALAPPDATA" : "TEMP", {});
    if(!juce::File::isAbsolutePath(root))return {};
    const auto host=juce::File::getSpecialLocation(juce::File::currentExecutableFile)
                         .getFullPathName().toLowerCase();
    const auto folder=juce::File(root).getChildFile("Prophec-Y/WebView2")
                        .getChildFile(juce::String::toHexString(host.hashCode64()));
    if(folder.createDirectory().failed())return {};
    // Test real write access even if the directory already exists.
    const auto probe=folder.getChildFile(juce::Uuid().toString()+".tmp");
    if(probe.create().failed() || !probe.deleteFile())return {};
    return folder;
}
#endif
} // namespace

class ProphecYWebEditor::PanelBrowser final : public juce::WebBrowserComponent
{
public:
    explicit PanelBrowser(const Options& options):WebBrowserComponent(options) {}
    bool failed{};
    bool pageLoadHadNetworkError(const juce::String&) override {
        // Recreate outside the platform callback, on the next UI timer tick.
        failed=true;
        return false;
    }
    bool pageAboutToLoad(const juce::String& url) override {
        const auto root=getResourceProviderRoot();
        return url=="about:blank" || url.startsWith(root)
            || (root.endsWithChar('/') && url==root.dropLastCharacters(1));
    }
};

juce::WebBrowserComponent::Options ProphecYWebEditor::makeOptions()
{
    auto options=juce::WebBrowserComponent::Options{}
        .withKeepPageLoadedWhenBrowserIsHidden()
        .withNativeIntegrationEnabled()
        .withUserScript(juce::String::fromUTF8(BinaryData::CharacterVoices_js,
                                              BinaryData::CharacterVoices_jsSize))
        .withEventListener("prophecyParameter",[this](juce::var v){handleParameter(v);})
        .withEventListener("prophecyResetClips",[this](juce::var){processor_.resetOutputClips();})
        .withEventListener("prophecyGesture",[this](juce::var v){handleGesture(v);})
        .withEventListener("prophecyTubeScope",[this](juce::var v){
            scopeRequested_=static_cast<bool>(v.getProperty("active",false));
        })
        .withEventListener("prophecyResize",[this](juce::var v){handleResize(v);})
        .withEventListener("prophecyPresetNavigate",[this](juce::var v){handlePresetNavigate(v);})
        .withEventListener("prophecyPresetCatalogRequest",[this](juce::var){
            // Another plugin instance may have updated favorites or User presets.
            // Refresh only on an explicit UI request, never from the audio thread.
            juce::Result result=juce::Result::ok();
            if(presetLibrary_)result=presetLibrary_->scan();
            forceFullState_=true;
            emitPresetCatalog();
            if(result.failed()){
                auto* error=new juce::DynamicObject;
                error->setProperty("message",result.getErrorMessage());
                browser_->emitEventIfBrowserIsVisible("prophecyPresetError",juce::var(error));
            }
        })
        .withEventListener("prophecyPresetLoad",[this](juce::var v){handlePresetLoad(v);})
        .withEventListener("prophecyPresetFavorite",[this](juce::var v){handlePresetFavorite(v);})
        .withEventListener("prophecyPresetManage",[this](juce::var){openPresetManager();})
        .withEventListener("prophecySequenceMask",[this](juce::var v){
            processor_.setSequenceTrackMask(static_cast<unsigned>(property(v,"mask").getIntValue()));
        })
        .withEventListener("prophecySequenceBatch",[this](juce::var v){
            // One reply per page, using the same flag-preserving path as individual edits.
            const auto edits = v.getProperty("cells", juce::var{});
            if (const auto* cells = edits.getArray(); cells && cells->size() <= 96) {
                for (const auto& cell : *cells) {
                    if (!cell.getDynamicObject()) continue;
                    processor_.editSequenceCell(property(cell,"track").getIntValue(),
                                                property(cell,"step").getIntValue(),
                                                property(cell,"note").getIntValue(),
                                                property(cell,"velocity").getIntValue());
                }
                emitSequenceState();
            }
        })
        .withEventListener("prophecySequenceEdit",[this](juce::var v){handleSequenceEdit(v);})
        .withEventListener("prophecySequenceRequest",[this](juce::var){emitSequenceState();})
        .withEventListener("prophecyReady",[this](juce::var){ready_=true;forceFullState_=true;repaint();});
#if JUCE_WINDOWS
    options=options.withBackend(juce::WebBrowserComponent::Options::Backend::webview2);
#endif
#if JUCE_WEB_BROWSER_RESOURCE_PROVIDER_AVAILABLE
    options=options.withResourceProvider([](const juce::String& path)
        ->std::optional<juce::WebBrowserComponent::Resource> {
        if(path!="/"&&path!="/index.html")return std::nullopt;
        const auto* first=reinterpret_cast<const std::byte*>(BinaryData::ProphecY_v3_0_html);
        return juce::WebBrowserComponent::Resource{
            std::vector<std::byte>(first,first+BinaryData::ProphecY_v3_0_htmlSize),"text/html"};
    });
#endif
    return options;
}

ProphecYWebEditor::ProphecYWebEditor(P6AudioProcessor& p)
    :juce::AudioProcessorEditor(p),processor_(p)
{
    presetLibrary_=std::make_unique<p6plugin::PresetLibrary>(
        p6plugin::PresetLibrary::defaultRoot(),P6AudioProcessor::factoryInitPreset());
    (void)presetLibrary_->scan();
    setSize(1670,865);
    bindParameters();
    openPanel();
}

void ProphecYWebEditor::openPanel()
{
    while(attempts_<2) {
        ++attempts_;
        auto options=makeOptions();
#if JUCE_WINDOWS
        const auto folder=profileForAttempt(attempts_-1);
        if(folder==juce::File{})continue;
        options=options.withWinWebView2Options(juce::WebBrowserComponent::Options::WinWebView2{}
            .withUserDataFolder(folder)
            .withBackgroundColour(juce::Colour{0xff17191c})
            .withBuiltInErrorPageDisabled());
        if(!juce::WebBrowserComponent::areOptionsSupported(options))continue;
#endif
        visibleTicks_=0;
        browser_=std::make_unique<PanelBrowser>(options);
        browser_->setBounds(getLocalBounds());
        addAndMakeVisible(*browser_);
        browser_->goToURL(juce::WebBrowserComponent::getResourceProviderRoot());
        startTimerHz(20);
        return;
    }
    openNativeEditor();
}

void ProphecYWebEditor::closePanel()
{
    stopTimer();
    presetManager_.reset();
    browser_.reset();
    processor_.setSequenceTrackMask(63u);
    for(const auto& id:gestures_)
        if(auto* p=processor_.parameters().getParameter(id))p->endChangeGesture();
    gestures_.clear();
    processor_.setTubeView(0);
    scopeRequested_=false;
    drawer_=Drawer::closed;
    ready_=false;
    lastSequenceRevision_=0;
    lastPresetId_.clear();
}

void ProphecYWebEditor::openNativeEditor()
{
    presetLibrary_.reset();
    native_=std::make_unique<P6PluginEditor>(processor_);
    native_->setComponentID("prophecy-native-fallback");
    addAndMakeVisible(*native_);
    setSize(native_->getWidth(),native_->getHeight());
    resized();
}

ProphecYWebEditor::~ProphecYWebEditor()
{
    closePanel();
}

void ProphecYWebEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour{0xff17191c});
}

void ProphecYWebEditor::childBoundsChanged(juce::Component* child)
{
    if(child==native_.get() && child!=nullptr)
        setSize(child->getWidth(),child->getHeight());
}

void ProphecYWebEditor::resized()
{
    if(browser_)browser_->setBounds(getLocalBounds());
    if(native_)native_->setBounds(getLocalBounds());
    if(presetManager_)presetManager_->setBounds(getLocalBounds().reduced(24));
}

void ProphecYWebEditor::openPresetManager()
{
    if(!presetManager_){
        presetManager_=std::make_unique<PresetBrowser>(processor_);
        presetManager_->onClose=[this]{presetManager_->setVisible(false);if(presetLibrary_)presetLibrary_->scan();emitPresetCatalog();forceFullState_=true;};
        addChildComponent(*presetManager_);
    }
    presetManager_->refreshLibrary();presetManager_->setBounds(getLocalBounds().reduced(24));
    presetManager_->setVisible(true);presetManager_->toFront(true);
}

void ProphecYWebEditor::handleParameter(const juce::var& payload)
{
    const auto id=property(payload,"id");
    auto* object=payload.getDynamicObject();
    if(!object||id.isEmpty())return;
    const auto value=object->getProperty("value");
    if(!value.isDouble()&&!value.isInt()&&!value.isInt64())return;
    const float normalized=static_cast<float>(static_cast<double>(value));
    if(!std::isfinite(normalized))return;
    if(auto* p=processor_.parameters().getParameter(id))
        p->setValueNotifyingHost(std::clamp(normalized,0.f,1.f));
}

void ProphecYWebEditor::handleGesture(const juce::var& payload)
{
    const auto id=property(payload,"id"),phase=property(payload,"phase");
    if(auto* p=processor_.parameters().getParameter(id)){
        if(phase=="begin"&&gestures_.insert(id).second)p->beginChangeGesture();
        else if(phase=="end"&&gestures_.erase(id)>0){
            p->endChangeGesture();
            // Even if rounding returned the previous value, reflect the host's
            // accepted value in every linked control when the gesture ends.
            for(auto& binding:bindings_)
                if(binding.parameter==p)binding.last=-1.f;
        }
    }
}

void ProphecYWebEditor::handleResize(const juce::var& payload)
{
    if(auto* object=payload.getDynamicObject()){
        const bool shown=static_cast<bool>(object->getProperty("character"));
        drawer_ = !shown ? Drawer::closed
                         : (property(payload,"mode") == "analog" ? Drawer::analog : Drawer::fx);
        const int desiredWidth=shown?2040:1670;
        const int requested = static_cast<int>(object->getProperty("height"));
        const int desiredHeight = juce::jlimit(865, 1400, requested);
        if(getWidth()!=desiredWidth || getHeight()!=desiredHeight)
            setSize(desiredWidth,desiredHeight);
    }
}

void ProphecYWebEditor::handlePresetNavigate(const juce::var& payload)
{
    if (!presetLibrary_) return;
    const auto& entries=presetLibrary_->entries();
    if (entries.empty()) return;
    const int delta=property(payload,"delta").getIntValue();
    if (delta==0) return;
    const auto current=linkedPresetId();
    int index=-1;
    for (int i=0;i<static_cast<int>(entries.size());++i)
        if (entries[static_cast<std::size_t>(i)].id==current){index=i;break;}
    const int count=static_cast<int>(entries.size());
    const int next=index<0?(delta>0?0:count-1):(index+(delta>0?1:-1)+count)%count;
    loadPresetSafely(entries[static_cast<std::size_t>(next)].id);
}

void ProphecYWebEditor::emitPresetCatalog()
{
    if(!presetLibrary_)return;
    juce::Array<juce::var> list;
    for(const auto& entry:presetLibrary_->entries()){
        auto* item=new juce::DynamicObject;
        item->setProperty("id",entry.id);
        item->setProperty("name",entry.name);
        item->setProperty("category",entry.category);
        item->setProperty("bank",entry.bankLabel);
        item->setProperty("source",entry.source==p6plugin::PresetSource::Factory?"FACTORY":
                                    entry.source==p6plugin::PresetSource::Imported?"IMPORTED":"USER");
        item->setProperty("bankNumber",entry.bank);
        item->setProperty("program",entry.program);
        if(entry.state.presetAttenuation)
            item->setProperty("trimDb", -0.1 * entry.state.presetAttenuation);
        item->setProperty("favorite",entry.favorite);
        list.add(juce::var(item));
    }
    browser_->emitEventIfBrowserIsVisible("prophecyPresetCatalog",juce::var(list));
}

void ProphecYWebEditor::handlePresetLoad(const juce::var& payload)
{
    const auto id=property(payload,"id");
    if(id.isNotEmpty())loadPresetSafely(id);
}

void ProphecYWebEditor::loadPresetSafely(const juce::String& id)
{
    const juce::Component::SafePointer<ProphecYWebEditor> safe(this);
    auto load=[safe,id]{
        if(!safe||!safe->browser_||!safe->presetLibrary_)return;
        if(const auto* preset=safe->presetLibrary_->find(id)){
            safe->processor_.loadMusicalPreset(preset->state,preset->id,preset->name);
            safe->forceFullState_=true;safe->lastPresetId_.clear();return;
        }
        auto* error=new juce::DynamicObject;error->setProperty("message","Preset not found; refresh the library");
        safe->browser_->emitEventIfBrowserIsVisible("prophecyPresetError",juce::var(error));
    };
    if(!processor_.presetDirty()){load();return;}
    juce::AlertWindow::showAsync(juce::MessageBoxOptions{}.withIconType(juce::MessageBoxIconType::WarningIcon)
        .withTitle("Unsaved preset edits").withMessage("Cancel to save your changes, or discard them and load the selected preset.")
        .withButton("Discard and load").withButton("Cancel"),[safe,load=std::move(load)](int result){
            if(!safe||!safe->browser_)return;
            if(result==1)load();else {auto* error=new juce::DynamicObject;error->setProperty("message","Preset load cancelled; edits retained");safe->browser_->emitEventIfBrowserIsVisible("prophecyPresetError",juce::var(error));}
        });
}

void ProphecYWebEditor::handlePresetFavorite(const juce::var& payload)
{
    if(!presetLibrary_)return;
    const auto id=property(payload,"id");
    auto* object=payload.getDynamicObject();
    if(!object||id.isEmpty())return;
    const bool favorite=static_cast<bool>(object->getProperty("favorite"));
    const auto result=presetLibrary_->setFavorite(id,favorite);
    if(result.wasOk())emitPresetCatalog();
    else{
        auto* error=new juce::DynamicObject;
        error->setProperty("message",result.getErrorMessage());
        browser_->emitEventIfBrowserIsVisible("prophecyPresetError",juce::var(error));
        emitPresetCatalog();
    }
}

void ProphecYWebEditor::handleSequenceEdit(const juce::var& payload)
{
    if(!payload.getDynamicObject())return;
    const int track=property(payload,"track").getIntValue();
    const int step=property(payload,"step").getIntValue();
    const int note=property(payload,"note").getIntValue();
    const int velocity=property(payload,"velocity").getIntValue();
    if(processor_.editSequenceCell(track,step,note,velocity))
        emitSequenceState();
}

void ProphecYWebEditor::emitSequenceState()
{
    const auto sequence=processor_.sequenceSnapshot();
    juce::Array<juce::var> tracks;
    for(const auto& track:sequence.tracks){
        juce::Array<juce::var> cells;
        for(const auto& cell:track){
            auto* item=new juce::DynamicObject;
            item->setProperty("note",cell.editorPitch());
            item->setProperty("velocity",cell.triggersNote() ? static_cast<int>(cell.velocity) : 0);
            // Firmware flag semantics are unknown. Preserve, never edit as tie.
            item->setProperty("flag",cell.highBitFlag);
            cells.add(juce::var(item));
        }
        tracks.add(juce::var(cells));
    }
    auto* state=new juce::DynamicObject;
    state->setProperty("tracks",juce::var(tracks));
    browser_->emitEventIfBrowserIsVisible("prophecySequenceState",juce::var(state));
    lastSequenceRevision_=processor_.sequenceRevision();
}

void ProphecYWebEditor::bindParameters()
{
    // The processor owns a fixed parameter layout for the editor lifetime.
    auto append=[&](const juce::String& id){
        if(auto* p=processor_.parameters().getParameter(id)){
            for(const auto& binding:bindings_)
                if(binding.parameter==p)return;
            bindings_.push_back({juce::Identifier(id),p,0.f});
        }
    };
    p6plugin::visitWebParameters([&](const std::string& id){ append(juce::String(id)); });
}

juce::String ProphecYWebEditor::linkedPresetId() const
{
    if (presetLibrary_)
        if (const auto* entry = presetLibrary_->find(processor_.activePresetId());
            entry && processor_.matchesPreset(entry->id, entry->state))
            return entry->id;
    return {};
}

void ProphecYWebEditor::timerCallback()
{
    if(!browser_ || !isShowing()){processor_.setTubeView(0);return;}
    // Wait only while visible. A failed WebView may never report a network
    // error. The HTML bridge handshake is the actual startup signal.
    if(browser_->failed || (!ready_ && ++visibleTicks_>=120)) {
        closePanel();
        openPanel();
        return;
    }
    if(!ready_ || !browser_->isShowing())return;
    juce::DynamicObject::Ptr changes;
    for(auto& binding:bindings_){
        const float value=binding.parameter->getValue();
        if(forceFullState_ || std::abs(binding.last-value)>0.0001f){
            if(changes==nullptr)changes=new juce::DynamicObject;
            changes->setProperty(binding.id,value);
            binding.last=value;
        }
    }
    // Compare the musical snapshot at most four times per second while idle.
    // A host restore or catalog refresh must also work with an already open editor.
    if (forceFullState_ || lastSequenceRevision_!=processor_.sequenceRevision() || --presetTicks_<=0) {
        presetTicks_=5;
        const auto presetId=linkedPresetId();
        const auto presetName=processor_.activePresetName();
        const bool dirty=processor_.presetDirty();
        if(forceFullState_||presetId!=lastPresetId_||presetName!=lastPresetName_||dirty!=lastDirty_){
            auto* state=new juce::DynamicObject;
            state->setProperty("name",presetName);
            state->setProperty("dirty",dirty);
            state->setProperty("id",presetId);
            int index=-1,total=0;
            if(presetLibrary_){
                const auto& entries=presetLibrary_->entries();
                total=static_cast<int>(entries.size());
                for(int i=0;i<total;++i)
                    if(entries[static_cast<std::size_t>(i)].id==presetId){index=i;break;}
            }
            state->setProperty("index",index);
            state->setProperty("total",total);
            browser_->emitEventIfBrowserIsVisible("prophecyPresetState",juce::var(state));
            lastPresetId_=presetId;
            lastPresetName_=presetName;
            lastDirty_=dirty;
        }
    }
    forceFullState_=false;
    if(lastSequenceRevision_!=processor_.sequenceRevision())emitSequenceState();
    if(changes!=nullptr)browser_->emitEventIfBrowserIsVisible("prophecyHostState",juce::var(changes.get()));
    const auto levels=processor_.consumeOutputReadings();
    auto* meter=new juce::DynamicObject;
    meter->setProperty("leftPeak",levels.peak[0]);
    meter->setProperty("rightPeak",levels.peak[1]);
    meter->setProperty("leftRms",std::clamp(levels.rms[0],0.f,1.f));
    meter->setProperty("rightRms",std::clamp(levels.rms[1],0.f,1.f));
    meter->setProperty("clips",static_cast<int>(levels.clips));
    meter->setProperty("activeOversampling",processor_.activeOversampling());
    meter->setProperty("preMasterLeft",levels.prePeak[0]);
    meter->setProperty("preMasterRight",levels.prePeak[1]);
    juce::StringArray midiActivity;
    for (const auto& event : processor_.recentMidiEvents()) {
        if (!event.valid) continue;
        juce::String line = juce::String("Ch ") + juce::String(event.channel) + " · ";
        if (event.pitchBend) line += "Pitch bend";
        else line += juce::String("CC ") + juce::String(event.controller);
        line += juce::String(" · ") + juce::String(event.value);
        if (event.filtered) line += " · filtered";
        midiActivity.add(line);
    }
    const auto bends=processor_.bendTrace();
    if (bends.front().channel!=0) {
        midiActivity.add("BEND  " + juce::String(processor_.appliedBend(),3)
            + " st   /   ±" + juce::String(processor_.bendRange(),0) + " st");
        midiActivity.add("Recent bend · oldest first");
        for(auto it=bends.rbegin();it!=bends.rend();++it) {
            if(!it->channel)continue;
            auto line=juce::String("Ch ")+juce::String(it->channel)+"   "+juce::String(it->raw);
            if(it->controllerReset)line+="   CC 121 reset";
            else line+="   L "+juce::String(it->raw&127)+"   H "+juce::String(it->raw>>7);
            midiActivity.add(line);
        }
    }
    meter->setProperty("midiActivity",midiActivity.joinIntoString("\n"));
    meter->setProperty("playStep",processor_.arpPlaybackStep());
    meter->setProperty("sequenceStep",processor_.sequencePlaybackStep());
    // Panel visibility only controls transport to the editor. The audio
    // insert and the main meters keep running while the drawer is closed.
    if(drawer_ != Drawer::fx)processor_.setTubeView(0);
    if(drawer_ == Drawer::analog){
        const auto c=processor_.characterTelemetry();
        meter->setProperty("analogDrop",c.analogDrop);
        meter->setProperty("analogActive",static_cast<int>(c.analogActive));
        juce::Array<juce::var> drift;
        for (const auto cents:c.analogDrift) drift.add(cents);
        meter->setProperty("analogDrift",drift);
    } else if(drawer_ == Drawer::fx){
        const auto c=processor_.characterTelemetry();
        const bool tube=c.active && c.type==1;
        processor_.setTubeView(tube ? (scopeRequested_?2u:1u) : 0u);
        if(tube && scopeRequested_){
            p6plugin::TubeFrame frame;
            std::uint32_t revision{};
            if(processor_.readTubeFrame(frame,revision) && revision!=scopeRevision_){
                scopeRevision_=revision;
                juce::Array<juce::var> trace;
                trace.ensureStorageAllocated(2*p6plugin::TubeFrame::bins);
                for(int i=0;i<p6plugin::TubeFrame::bins;++i){
                    trace.add(frame.input[i]);
                    trace.add(frame.output[i]);
                }
                meter->setProperty("tubeTrace",trace);
            }
        }
        meter->setProperty("characterInput",c.inputRms);
        meter->setProperty("characterChange",c.changeRms);
        meter->setProperty("characterActive",c.active);
        meter->setProperty("characterType",c.type);
        meter->setProperty("characterSampleRate",processor_.getSampleRate());
        if(c.type==6){
            meter->setProperty("rotaryHorn",c.device.values[0]);
            meter->setProperty("rotaryDrum",c.device.values[1]);
        }
        juce::Array<juce::var> deviceValues;
        for(const auto value:c.device.values)deviceValues.add(value);
        meter->setProperty("characterDevice",deviceValues);
        if(c.type==5 && c.active){
            juce::Array<juce::var> wetTrace;
            for(const auto value:c.device.wet)wetTrace.add(value);
            meter->setProperty("characterWetTrace",wetTrace);
        }
    }
    browser_->emitEventIfBrowserIsVisible("prophecyTelemetry",juce::var(meter));
}
