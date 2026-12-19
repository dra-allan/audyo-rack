#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#if JUCE_WEB_BROWSER
#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"

namespace audyo
{

class AudyoRackEditor : public juce::AudioProcessorEditor,
                        private juce::Timer,
                        private juce::AudioProcessorValueTreeState::Listener
{
public:
    explicit AudyoRackEditor (AudyoRackAudioProcessor& processorToEdit);
    ~AudyoRackEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void parameterChanged (const juce::String& parameterID, float newValue) override;

    void handleReady (const juce::var& payload);
    void handleParamBegin (const juce::var& payload);
    void handleParam (const juce::var& payload);
    void handleParamEnd (const juce::var& payload);
    void handleUiState (const juce::var& payload);

    void pushFullStateToWebView();
    void pushUiStateToWebView();
    void pushAllParameters();
    void pushParameterToWebView (const juce::String& id, const juce::var& value);
    void pushMeterData();
    void pushHostTransport();
    void evaluate (const juce::String& script);

    AudyoRackAudioProcessor& processor;
    std::unique_ptr<juce::WebBrowserComponent> webView;
    bool pageLoaded = false;
    juce::CriticalSection gestureLock;
    juce::StringArray openGestures;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudyoRackEditor)
};

} // namespace audyo

#endif // JUCE_WEB_BROWSER
