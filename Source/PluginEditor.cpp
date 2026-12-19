#include "PluginEditor.h"

#if JUCE_WEB_BROWSER

#include <cstring>
#include <optional>
#include "BinaryData.h"

namespace audyo
{

namespace
{
juce::var valueForHostParameter (const drench::ParamSpec& spec, float rawUnnormalised)
{
    switch (spec.type)
    {
        case drench::ParamType::boolValue:
            return juce::var (rawUnnormalised >= 0.5f);

        case drench::ParamType::choice:
            return drench::choiceRawForIndex (spec, juce::roundToInt (rawUnnormalised));

        case drench::ParamType::floatValue:
            return juce::var ((double) rawUnnormalised);
    }

    return {};
}
} // namespace

AudyoRackEditor::AudyoRackEditor (AudyoRackAudioProcessor& processorToEdit)
    : AudioProcessorEditor (processorToEdit),
      processor (processorToEdit)
{
    setOpaque (true);
    setSize (1264, 720);
    setResizable (true, true);
    setResizeLimits (948, 540, 1920, 1200);

    auto options = juce::WebBrowserComponent::Options{}
        .withNativeIntegrationEnabled()
        .withResourceProvider ([] (const juce::String& url) -> std::optional<juce::WebBrowserComponent::Resource>
        {
            if (url == "/" || url == "/index.html" || url.isEmpty())
            {
                const auto* source = BinaryData::DrenchVMR_final_html;
                std::vector<std::byte> bytes ((size_t) BinaryData::DrenchVMR_final_htmlSize);
                std::memcpy (bytes.data(), source, bytes.size());
                return juce::WebBrowserComponent::Resource { std::move (bytes), "text/html" };
            }

            return std::nullopt;
        })
        .withEventListener (juce::Identifier ("drenchReady"), [this] (const juce::var& p) { handleReady (p); })
        .withEventListener (juce::Identifier ("drenchParamBegin"), [this] (const juce::var& p) { handleParamBegin (p); })
        .withEventListener (juce::Identifier ("drenchParam"), [this] (const juce::var& p) { handleParam (p); })
        .withEventListener (juce::Identifier ("drenchParamEnd"), [this] (const juce::var& p) { handleParamEnd (p); })
        .withEventListener (juce::Identifier ("drenchUiState"), [this] (const juce::var& p) { handleUiState (p); });

    webView = std::make_unique<juce::WebBrowserComponent> (options);
    addAndMakeVisible (*webView);

    for (const auto& spec : drench::allParameters())
        processor.getValueTreeState().addParameterListener (spec.id, this);

    webView->goToURL (juce::WebBrowserComponent::getResourceProviderRoot());
    startTimerHz (30);
}

AudyoRackEditor::~AudyoRackEditor()
{
    stopTimer();

    for (const auto& spec : drench::allParameters())
        processor.getValueTreeState().removeParameterListener (spec.id, this);

    webView.reset();
}

void AudyoRackEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black);
}

void AudyoRackEditor::resized()
{
    if (webView != nullptr)
        webView->setBounds (getLocalBounds());
}

void AudyoRackEditor::evaluate (const juce::String& script)
{
    if (pageLoaded && webView != nullptr)
        webView->evaluateJavascript (script);
}

void AudyoRackEditor::handleReady (const juce::var&)
{
    pageLoaded = true;
    pushFullStateToWebView();
}

void AudyoRackEditor::handleParamBegin (const juce::var& payload)
{
    if (auto* object = payload.getDynamicObject())
    {
        const auto id = object->getProperty ("id").toString();
        if (auto* parameter = processor.getValueTreeState().getParameter (id))
        {
            parameter->beginChangeGesture();
            const juce::ScopedLock lock (gestureLock);
            if (! openGestures.contains (id))
                openGestures.add (id);
        }
    }
}

void AudyoRackEditor::handleParam (const juce::var& payload)
{
    if (auto* object = payload.getDynamicObject())
    {
        const auto id = object->getProperty ("id").toString();
        processor.setParameterFromUI (id, object->getProperty ("value"));
    }
}

void AudyoRackEditor::handleParamEnd (const juce::var& payload)
{
    if (auto* object = payload.getDynamicObject())
    {
        const auto id = object->getProperty ("id").toString();
        {
            const juce::ScopedLock lock (gestureLock);
            openGestures.removeString (id);
        }
        if (auto* parameter = processor.getValueTreeState().getParameter (id))
            parameter->endChangeGesture();
    }
}

void AudyoRackEditor::handleUiState (const juce::var& payload)
{
    if (payload.getDynamicObject() == nullptr)
        return;

    processor.setUiStateJSON (juce::JSON::toString (payload, false));
}

void AudyoRackEditor::pushUiStateToWebView()
{
    const auto uiState = processor.getUiStateVar();
    if (uiState.getDynamicObject() != nullptr)
        evaluate ("if (window.DrenchBridge) window.DrenchBridge.setUiState("
                  + juce::JSON::toString (uiState, false) + ");");
}

void AudyoRackEditor::pushAllParameters()
{
    juce::DynamicObject::Ptr map (new juce::DynamicObject());

    for (const auto& spec : drench::allParameters())
        map->setProperty (spec.id, processor.getParameterValueForUI (spec.id));

    juce::var mapVar (map.get());
    evaluate ("if (window.DrenchBridge) window.DrenchBridge.setAllParameters("
              + juce::JSON::toString (mapVar, false) + ");");
}

void AudyoRackEditor::pushFullStateToWebView()
{
    if (! pageLoaded)
        return;

    pushUiStateToWebView();
    pushAllParameters();
    pushHostTransport();
    pushMeterData();
}

void AudyoRackEditor::pushParameterToWebView (const juce::String& id, const juce::var& value)
{
    if (! pageLoaded)
        return;

    evaluate ("if (window.DrenchBridge) window.DrenchBridge.setParameterById("
              + juce::JSON::toString (juce::var (id)) + ","
              + juce::JSON::toString (value) + ");");
}

void AudyoRackEditor::pushMeterData()
{
    if (! pageLoaded)
        return;

    juce::DynamicObject::Ptr data (new juce::DynamicObject());
    data->setProperty ("peakL", (double) processor.getEngine().getPeakDbL());
    data->setProperty ("peakR", (double) processor.getEngine().getPeakDbR());

    const auto lufsMode = processor.getParameterValueForUI ("output.lufsMode").toString();
    const auto lufs = lufsMode == "S" ? processor.getEngine().getShortTermLufs()
                                     : processor.getEngine().getMomentaryLufs();
    data->setProperty ("lufs", (double) juce::jlimit (-60.0f, 0.0f, lufs));
    data->setProperty ("lufsI", (double) juce::jlimit (-60.0f, 0.0f, processor.getEngine().getIntegratedLufs()));
    data->setProperty ("lra", (double) juce::jlimit (0.0f, 40.0f, processor.getEngine().getLoudnessRange()));
    data->setProperty ("truePeak", (double) juce::jlimit (-60.0f, 6.0f, processor.getEngine().getTruePeakDb()));
    data->setProperty ("gr", (double) juce::jlimit (0.0f, 24.0f, processor.getEngine().getGainReductionDb()));

    juce::var dataVar (data.get());
    evaluate ("if (window.DrenchBridge) window.DrenchBridge.setMeterData("
              + juce::JSON::toString (dataVar, false) + ");");
}

void AudyoRackEditor::pushHostTransport()
{
    if (! pageLoaded)
        return;

    const auto ppq = processor.getHostPpq();
    auto barPhase = std::fmod (ppq / 4.0, 1.0);
    if (barPhase < 0.0)
        barPhase += 1.0;

    juce::DynamicObject::Ptr data (new juce::DynamicObject());
    data->setProperty ("bpm", processor.getHostBpm());
    data->setProperty ("barPhase", barPhase);
    data->setProperty ("isPlaying", processor.isHostPlaying());

    juce::var dataVar (data.get());
    evaluate ("if (window.DrenchBridge) window.DrenchBridge.setHostTransport("
              + juce::JSON::toString (dataVar, false) + ");");
}

void AudyoRackEditor::timerCallback()
{
    if (! pageLoaded)
        return;

    pushMeterData();
    pushHostTransport();
}

void AudyoRackEditor::parameterChanged (const juce::String& parameterID, float newValue)
{
    {
        const juce::ScopedLock lock (gestureLock);
        if (openGestures.contains (parameterID))
            return;
    }

    if (parameterID == "drenchMeterReset")
    {
        processor.getEngine().resetLoudnessHistory();
        return;
    }

    const auto spec = drench::findParameter (parameterID);
    if (spec == nullptr)
        return;

    const auto value = valueForHostParameter (*spec, newValue);
    juce::Component::SafePointer<AudyoRackEditor> safeThis (this);
    juce::MessageManager::callAsync ([safeThis, id = parameterID, value]
    {
        if (safeThis != nullptr)
            safeThis->pushParameterToWebView (id, value);
    });
}

} // namespace audyo

#endif // JUCE_WEB_BROWSER
