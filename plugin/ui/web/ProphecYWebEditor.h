#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <vector>
#include <memory>
#include <set>
class P6AudioProcessor;
namespace p6plugin { class PresetLibrary; }
class PresetBrowser;

// Experimental JUCE 9 WebView editor. Native DSP and host state stay in C++.
class ProphecYWebEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ProphecYWebEditor(P6AudioProcessor&);
    ~ProphecYWebEditor() override;
    void resized() override;
    void paint(juce::Graphics&) override;
    void childBoundsChanged(juce::Component*) override;
private:
    void bindParameters();
    void timerCallback() override;
    void handleParameter(const juce::var&);
    void handleGesture(const juce::var&);
    void handleResize(const juce::var&);
    void handlePresetNavigate(const juce::var&);
    void handlePresetLoad(const juce::var&);
    void handlePresetFavorite(const juce::var&);
    void loadPresetSafely(const juce::String& id);
    void openPresetManager();
    void emitPresetCatalog();
    void emitSequenceState();
    void handleSequenceEdit(const juce::var&);
    juce::WebBrowserComponent::Options makeOptions();
    P6AudioProcessor& processor_;
    class PanelBrowser;
    void openPanel();
    void closePanel();
    void openNativeEditor();
    std::unique_ptr<PanelBrowser> browser_;
    std::unique_ptr<juce::AudioProcessorEditor> native_;
    int attempts_{}, visibleTicks_{};
    std::unique_ptr<p6plugin::PresetLibrary> presetLibrary_;
    std::unique_ptr<PresetBrowser> presetManager_;
    juce::String linkedPresetId() const;
    int presetTicks_{};
    bool lastDirty_{};
    juce::String lastPresetId_, lastPresetName_;
    bool scopeRequested_{};
    std::uint32_t scopeRevision_{};
    bool ready_{false};
    bool forceFullState_{true};
    std::uint32_t lastSequenceRevision_{0};
    enum class Drawer { closed, analog, fx };
    Drawer drawer_{Drawer::closed};
    struct Binding {
        juce::Identifier id;
        juce::RangedAudioParameter* parameter;
        float last{};
    };
    std::vector<Binding> bindings_;
    std::set<juce::String> gestures_;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ProphecYWebEditor)
};
