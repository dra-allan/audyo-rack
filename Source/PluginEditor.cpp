#include "PluginEditor.h"

#if JUCE_WEB_BROWSER

#include <cstring>
#include <optional>
#include "BinaryData.h"
#include "NativeRackPanel.h"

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
    processor.enableVisuals (true);
    for (int i = 0; i < 2048; ++i)
        fftWindow[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / 2047.0f);
    setOpaque (true);
    setResizable (true, true);
    setResizeLimits (800, 480, 1920, 1200);
    setSize (1000, 600);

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
        .withEventListener (juce::Identifier ("drenchResetCopy"), [this] (const juce::var& p)
        {
            if (auto* obj = p.getDynamicObject())
            {
                const auto id = obj->getProperty ("id").toString();
                processor.resetCopyBank (id.fromFirstOccurrenceOf ("~", false, false).getIntValue() - 1);
            }
        })
        .withEventListener (juce::Identifier ("drenchParamBegin"), [this] (const juce::var& p) { handleParamBegin (p); })
        .withEventListener (juce::Identifier ("drenchParam"), [this] (const juce::var& p) { handleParam (p); })
        .withEventListener (juce::Identifier ("drenchParamEnd"), [this] (const juce::var& p) { handleParamEnd (p); })
        .withEventListener (juce::Identifier ("drenchUiState"), [this] (const juce::var& p) { handleUiState (p); });

    webView = std::make_unique<juce::WebBrowserComponent> (options);
    addAndMakeVisible (*webView);

    for (const auto& spec : drench::allParameters())
        processor.getValueTreeState().addParameterListener (spec.id, this);

    addAndMakeVisible (modeButton);
    modeButton.onClick = [this] { setNativeMode (! nativeMode); };
    resized();
    webView->goToURL (juce::WebBrowserComponent::getResourceProviderRoot());
    startTimerHz (30);
}

AudyoRackEditor::~AudyoRackEditor()
{
    processor.enableVisuals (false);
    stopTimer();

    for (const auto& spec : drench::allParameters())
        processor.getValueTreeState().removeParameterListener (spec.id, this);

    webView.reset();
}

void AudyoRackEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff161b23));
    g.setColour (juce::Colour (0xffc9d3df));
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText ("AUDYO MACHINE  /  DRENCH", 12, 0, 280, 30, juce::Justification::centredLeft);
    if (! pageLoaded && ! nativeMode)
    {
        g.setColour (juce::Colours::white);
        g.drawText ("Loading rack view. Native controls are available above.",
                    getLocalBounds().reduced (20), juce::Justification::centred);
    }
}

void AudyoRackEditor::resized()
{
    auto area = getLocalBounds();
    auto header = area.removeFromTop (30);
    modeButton.setBounds (header.removeFromRight (132).reduced (3));
    if (webView != nullptr)
        webView->setBounds (area);
    if (nativePanel != nullptr)
        nativePanel->setBounds (area);
}

void AudyoRackEditor::setNativeMode (bool enabled)
{
    nativeMode = enabled;
    if (enabled)
    {
        if (nativePanel == nullptr)
            nativePanel = std::make_unique<NativeRackPanel> (processor);
        else
            nativePanel->refresh();
        addAndMakeVisible (*nativePanel);
        if (webView != nullptr) webView->setVisible (false);
        modeButton.setButtonText ("Rack view");
    }
    else
    {
        if (nativePanel != nullptr) nativePanel->setVisible (false);
        if (webView != nullptr)
        {
            webView->setVisible (true);
            if (! pageLoaded)
            {
                loadingTicks = 0;
                webView->goToURL (juce::WebBrowserComponent::getResourceProviderRoot());
            }
        }
        modeButton.setButtonText ("Native controls");
        if (pageLoaded) pushFullStateToWebView();
    }
    resized();
    repaint();
}

void AudyoRackEditor::evaluate (const juce::String& script)
{
    if (pageLoaded && webView != nullptr)
        webView->evaluateJavascript (script);
}

void AudyoRackEditor::handleReady (const juce::var&)
{
    pageLoaded = true;
    if (! nativeMode) pushFullStateToWebView();
    repaint();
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
    const auto ui = juce::JSON::parse (processor.getUiStateJSON());
    if (auto* obj = ui.getDynamicObject())
    {
        const auto order = obj->getProperty ("order");
        if (order.isArray())
            for (const auto& item : *order.getArray())
            {
                const auto id = item.toString();
                if (! id.containsChar ('~')) continue;
                const auto base = id.upToFirstOccurrenceOf ("~", false, false);
                for (const auto& spec : drench::allParameters())
                    if (spec.id.upToFirstOccurrenceOf (".", false, false) == base)
                    {
                        const auto copyId = id + spec.id.substring (base.length());
                        map->setProperty (juce::Identifier (copyId), processor.getParameterValueForUI (copyId));
                    }
            }
    }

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

    const int count = processor.readVisualSamples (visualSamples.data(), visualRightSamples.data(), (int) visualSamples.size());
    if (count > 0)
    {
        silentTicks = 0;
        for (int i = 0; i < count; ++i)
        {
            visualHistory[(size_t) visualPosition] = 0.5f * (visualSamples[(size_t) i] + visualRightSamples[(size_t) i]);
            visualRightHistory[(size_t) visualPosition] = visualRightSamples[(size_t) i];
            visualPosition = (visualPosition + 1) & 2047;
        }
    }
    else if (++silentTicks > 3)
    {
        visualHistory.fill (0.0f);
        visualRightHistory.fill (0.0f);
    }

    juce::Array<juce::var> wave, spectrum;
    for (int i = 0; i < 256; ++i)
    {
        const int start = (visualPosition + i * 8) & 2047;
        float peak = 0.0f;
        for (int j = 0; j < 8; ++j)
        {
            const float v = visualHistory[(size_t) ((start + j) & 2047)];
            if (std::abs (v) > std::abs (peak)) peak = v;
        }
        wave.add ((double) juce::jlimit (-1.0f, 1.0f, peak));
    }
    fftWork.fill (0.0f);
    for (int i = 0; i < 2048; ++i)
        fftWork[(size_t) i] = visualHistory[(size_t) ((visualPosition + i) & 2047)] * fftWindow[(size_t) i];
    visualFFT.performFrequencyOnlyForwardTransform (fftWork.data());
    const double rate = processor.getSampleRate() > 0.0 ? processor.getSampleRate() : 48000.0;
    const double upper = juce::jmin (20000.0, rate * 0.5);
    for (int i = 0; i < 64; ++i)
    {
        const auto bin = [rate, upper] (int n) {
            return juce::jlimit (1, 1023, (int) std::floor (20.0 * std::pow (upper / 20.0, n / 64.0) * 2048.0 / rate));
        };
        const int lo = bin (i), hi = juce::jmax (lo, bin (i + 1));
        float magnitude = 0.0f;
        for (int k = lo; k <= hi; ++k) magnitude = juce::jmax (magnitude, fftWork[(size_t) k]);
        const float db = 20.0f * std::log10 (juce::jmax (1.0e-7f, magnitude / 512.0f));
        spectrum.add ((double) juce::jlimit (0.0f, 1.0f, (db + 90.0f) / 90.0f));
    }
    juce::Array<juce::var> stereo;
    for (int i = 0; i < 128; ++i)
    {
        const int pos = (visualPosition + i * 16) & 2047;
        const float mid = visualHistory[(size_t) pos], right = visualRightHistory[(size_t) pos];
        stereo.add ((double) (2.0f * mid - right));
        stereo.add ((double) right);
    }
    const int gateCount = processor.getEngine().readGateVisual (gateBlocks.data(), (int) gateBlocks.size());
    const int bucketSize = juce::jmax (1, (int) (rate * 0.016));
    if (gateCount > 0)
    {
        gateSilentTicks = 0;
        for (int i = 0; i < gateCount; ++i)
        {
            const auto& block = gateBlocks[(size_t) i];
            int remaining = block.samples;
            while (remaining > 0)
            {
                gateInputHistory[(size_t) gatePosition] = juce::jmax (gateInputHistory[(size_t) gatePosition], block.input);
                gateOutputHistory[(size_t) gatePosition] = juce::jmax (gateOutputHistory[(size_t) gatePosition], block.output);
                const int consumed = juce::jmin (remaining, bucketSize - gateBucketSamples);
                remaining -= consumed;
                gateBucketSamples += consumed;
                if (gateBucketSamples >= bucketSize)
                {
                    gateBucketSamples = 0;
                    gatePosition = (gatePosition + 1) & 255;
                    gateInputHistory[(size_t) gatePosition] = 0.0f;
                    gateOutputHistory[(size_t) gatePosition] = 0.0f;
                }
            }
        }
    }
    else if (++gateSilentTicks > 3)
    {
        gateInputHistory.fill (0.0f);
        gateOutputHistory.fill (0.0f);
        gateBucketSamples = 0;
    }
    if (gateSilentTicks <= 3)
    {
        juce::Array<juce::var> inputEnvelope, outputEnvelope;
        for (int i = 0; i < 256; ++i)
        {
            const int pos = (gatePosition + 1 + i) & 255;
            inputEnvelope.add ((double) gateInputHistory[(size_t) pos]);
            outputEnvelope.add ((double) gateOutputHistory[(size_t) pos]);
        }
        juce::DynamicObject::Ptr gateData (new juce::DynamicObject());
        gateData->setProperty ("input", juce::var (inputEnvelope));
        gateData->setProperty ("output", juce::var (outputEnvelope));
        data->setProperty ("gateHistory", juce::var (gateData.get()));
    }
    juce::DynamicObject::Ptr moduleData (new juce::DynamicObject());
    const auto& ids = drench::moduleIds();
    for (int slot = 0; slot < (int) moduleVisuals.size(); ++slot)
    {
        const int bank = slot - drench::DrenchEngine::visualModuleCount;
        const int index = bank < 0 ? slot : processor.getEngine().getCopyType (bank);
        if (! juce::isPositiveAndBelow (index, ids.size())) continue;
        if (index == 26)
        {
            juce::DynamicObject::Ptr item (new juce::DynamicObject());
            item->setProperty ("left", (double) processor.getEngine().getClaMeter (bank, 0));
            item->setProperty ("right", (double) processor.getEngine().getClaMeter (bank, 1));
            const auto id = ids[index] + (bank < 0 ? juce::String() : "~" + juce::String (bank + 1));
            moduleData->setProperty (juce::Identifier (id), juce::var (item.get()));
            continue;
        }
        if (index == 29)
        {
            const auto v = processor.getEngine().getWlmValues (bank);
            juce::DynamicObject::Ptr item (new juce::DynamicObject());
            const char* keys[] = { "momentary", "shortTerm", "integrated", "range", "truePeak" };
            for (int k = 0; k < 5; ++k) item->setProperty (keys[k], (double) v[(size_t) k]);
            const auto id = ids[index] + (bank < 0 ? juce::String() : "~" + juce::String (bank + 1));
            moduleData->setProperty (juce::Identifier (id), juce::var (item.get()));
            continue;
        }
        if (! drench::DrenchEngine::hasVisualTap (index)) continue;
        auto& history = moduleVisuals[(size_t) slot];
        const int n = bank < 0
            ? processor.getEngine().readModuleVisual (index, visualSamples.data(), visualRightSamples.data(), (int) visualSamples.size())
            : processor.getEngine().readCopyVisual (bank, index, visualSamples.data(), visualRightSamples.data(), (int) visualSamples.size());
        if (n > 0)
        {
            history.silentTicks = 0;
            for (int i = 0; i < n; ++i)
            {
                history.mono[(size_t) history.position] = 0.5f * (visualSamples[(size_t) i] + visualRightSamples[(size_t) i]);
                history.right[(size_t) history.position] = visualRightSamples[(size_t) i];
                history.position = (history.position + 1) & 2047;
            }
        }
        else if (++history.silentTicks > 3) continue;

        juce::DynamicObject::Ptr item (new juce::DynamicObject());
        float peak = 0.0f;
        juce::Array<juce::var> moduleWave;
        for (int i = 0; i < 256; ++i)
        {
            float value = 0.0f;
            for (int j = 0; j < 8; ++j)
            {
                float v = history.mono[(size_t) ((history.position + i * 8 + j) & 2047)];
                if (std::abs (v) > std::abs (value)) value = v;
            }
            peak = juce::jmax (peak, std::abs (value));
            moduleWave.add ((double) juce::jlimit (-1.0f, 1.0f, value));
        }
        item->setProperty ("signal", peak > 0.0003f);
        item->setProperty ("wave", juce::var (moduleWave));
        if (index == 0 || index == 12 || index == 16 || index == 18 || index == 19 || index == 20)
        {
            fftWork.fill (0.0f);
            for (int i = 0; i < 2048; ++i)
                fftWork[(size_t) i] = history.mono[(size_t) ((history.position + i) & 2047)] * fftWindow[(size_t) i];
            visualFFT.performFrequencyOnlyForwardTransform (fftWork.data());
            juce::Array<juce::var> bins;
            const auto bin = [rate, upper] (int n) {
                return juce::jlimit (1, 1023, (int) std::floor (20.0 * std::pow (upper / 20.0, n / 64.0) * 2048.0 / rate));
            };
            for (int i = 0; i < 64; ++i)
            {
                float magnitude = 0.0f;
                for (int k = bin (i); k <= juce::jmax (bin (i), bin (i + 1)); ++k)
                    magnitude = juce::jmax (magnitude, fftWork[(size_t) k]);
                float db = 20.0f * std::log10 (juce::jmax (1.0e-7f, magnitude / 512.0f));
                bins.add ((double) juce::jlimit (0.0f, 1.0f, (db + 90.0f) / 90.0f));
            }
            item->setProperty ("spectrum", juce::var (bins));
        }
        if (index == 3)
        {
            juce::Array<juce::var> stereoModule;
            for (int i = 0; i < 128; ++i)
            {
                int pos = (history.position + i * 16) & 2047;
                float mid = history.mono[(size_t) pos], right = history.right[(size_t) pos];
                stereoModule.add ((double) (2.0f * mid - right));
                stereoModule.add ((double) right);
            }
            item->setProperty ("stereo", juce::var (stereoModule));
        }
        const auto visualId = ids[index] + (bank < 0 ? juce::String() : "~" + juce::String (bank + 1));
        moduleData->setProperty (juce::Identifier (visualId), juce::var (item.get()));
    }
    data->setProperty ("sampleRate", processor.getSampleRate() > 0 ? processor.getSampleRate() : 48000.0);
    data->setProperty ("modules", juce::var (moduleData.get()));
    data->setProperty ("stereo", juce::var (stereo));
    data->setProperty ("wave", juce::var (wave));
    data->setProperty ("spectrum", juce::var (spectrum));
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
    {
        if (! nativeMode && isShowing() && ++loadingTicks >= 180)
            setNativeMode (true);
        return;
    }

    if (nativeMode) return;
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
