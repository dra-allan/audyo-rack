#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#if JUCE_WEB_BROWSER
#include <juce_gui_extra/juce_gui_extra.h>
#include <juce_dsp/juce_dsp.h>
#include "PluginProcessor.h"

namespace audyo
{

class NativeRackPanel;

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
    void setNativeMode (bool enabled);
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
    std::unique_ptr<NativeRackPanel> nativePanel;
    juce::TextButton modeButton { "Native controls" };
    juce::dsp::FFT visualFFT { 11 };
    std::array<float, 8192> visualSamples {}, visualRightSamples {};
    std::array<float, 2048> visualHistory {}, visualRightHistory {};
    std::array<float, 4096> fftWork {};
    std::array<float, 2048> fftWindow {};
    struct ModuleVisualHistory
    {
        std::array<float, 2048> mono {}, right {};
        int position = 0, silentTicks = 5;
    };
    std::array<ModuleVisualHistory, 24> moduleVisuals {};
    std::array<drench::DrenchEngine::GateVisualBlock, 8192> gateBlocks {};
    std::array<float, 256> gateInputHistory {}, gateOutputHistory {};
    int gatePosition = 0, gateBucketSamples = 0, gateSilentTicks = 5;
    int visualPosition = 0;
    int silentTicks = 0;
    bool nativeMode = false;
    int loadingTicks = 0;
    bool pageLoaded = false;
    juce::CriticalSection gestureLock;
    juce::StringArray openGestures;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudyoRackEditor)
};

} // namespace audyo

#endif // JUCE_WEB_BROWSER
