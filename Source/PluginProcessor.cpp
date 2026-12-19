#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace audyo
{

namespace
{
float rawValueFor (const std::vector<std::atomic<float>*>& pointers, const char* id)
{
    const auto index = drench::parameterIndexForRawId (id);
    if (index < 0 || index >= (int) pointers.size() || pointers[(size_t) index] == nullptr)
        return 0.0f;

    return pointers[(size_t) index]->load();
}

juce::String buildUiStateJSON (const juce::StringArray& order)
{
    juce::String json;
    json << "{\"order\":[";

    for (int i = 0; i < order.size(); ++i)
    {
        if (i > 0)
            json << ",";
        json << "\"" << order[i] << "\"";
    }

    json << "],\"bpm\":120,\"presetIndex\":0,\"activeSlot\":\"A\",\"snapshots\":{\"A\":null,\"B\":null},\"userPresets\":[]}";
    return json;
}
} // namespace

AudyoRackAudioProcessor::AudyoRackAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                          .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "PARAMETERS", drench::createParameterLayout()),
      uiStateJSON (makeDefaultUiStateJSON())
{
    refreshParameterPointers();
    applyOrderFromJSON (uiStateJSON);
    engine.setParameters (buildParameterState());
}

AudyoRackAudioProcessor::~AudyoRackAudioProcessor() = default;

juce::String AudyoRackAudioProcessor::makeDefaultUiStateJSON()
{
    return "{\"order\":[\"tone\"],"
           "\"bpm\":120,\"presetIndex\":0,\"activeSlot\":\"A\","
           "\"snapshots\":{\"A\":null,\"B\":null},\"userPresets\":[]}";
}

void AudyoRackAudioProcessor::refreshParameterPointers()
{
    const auto& specs = drench::allParameters();
    parameterPointers.assign (specs.size(), nullptr);

    for (size_t i = 0; i < specs.size(); ++i)
        parameterPointers[i] = apvts.getRawParameterValue (specs[i].id);
}

drench::DrenchParamState AudyoRackAudioProcessor::buildParameterState() const
{
    const auto f = [this] (const char* id)
    {
        return rawValueFor (parameterPointers, id);
    };
    const auto b = [&f] (const char* id)
    {
        return f (id) >= 0.5f;
    };
    const auto ci = [&f] (const char* id)
    {
        return juce::roundToInt (f (id));
    };

    drench::DrenchParamState s;

    s.masterBypass = b ("master.bypass");
    s.magnitude = f ("master.magnitude");

    s.tone.enabled = b ("tone.enabled");
    s.tone.lowCut = f ("tone.lowCut");
    s.tone.highCut = f ("tone.highCut");
    static constexpr int slopes[3] { 12, 24, 36 };
    s.tone.slope = slopes[(size_t) juce::jlimit (0, 2, ci ("tone.slope"))];
    s.tone.tilt = f ("tone.tilt");
    s.tone.target = f ("tone.target");
    s.tone.focusEnabled = b ("tone.focusEnabled");
    s.tone.focusLow = f ("tone.focusLow");
    s.tone.focusHigh = f ("tone.focusHigh");

    s.movement.enabled = b ("movement.enabled");
    s.movement.mix = f ("movement.mix");
    s.movement.rate = f ("movement.rate");
    static constexpr int voices[3] { 2, 4, 6 };
    s.movement.voices = voices[(size_t) juce::jlimit (0, 2, ci ("movement.voices"))];
    s.movement.detune = f ("movement.detune");
    s.movement.spread = f ("movement.spread");

    s.space.enabled = b ("space.enabled");
    s.space.mix = f ("space.mix");
    s.space.reverbType = juce::jlimit (0, 4, ci ("space.reverbType"));
    s.space.delaySync = juce::jlimit (0, 4, ci ("space.delaySync"));
    s.space.feedback = f ("space.feedback");
    s.space.decay = f ("space.decay");
    s.space.preDelay = f ("space.preDelay");
    s.space.target = f ("space.target");
    s.space.focusEnabled = b ("space.focusEnabled");
    s.space.focusLow = f ("space.focusLow");
    s.space.focusHigh = f ("space.focusHigh");

    s.width.enabled = b ("width.enabled");
    s.width.width = f ("width.width");
    s.width.monoMaker = f ("width.monoMaker");
    s.width.msBal = f ("width.msBal");
    s.width.pan = f ("width.pan");

    s.underwater.enabled = b ("underwater.enabled");
    s.underwater.depth = f ("underwater.depth");
    static constexpr int sweeps[5] { 0, 1, 2, 4, 8 };
    s.underwater.sweepBars = sweeps[(size_t) juce::jlimit (0, 4, ci ("underwater.sweep"))];
    s.underwater.resonance = f ("underwater.res");
    s.underwater.drive = f ("underwater.drive");
    s.underwater.curveLog = ci ("underwater.curve") == 0;

    s.output.enabled = b ("output.enabled");
    s.output.trim = f ("output.trim");
    static constexpr float ceilings[4] { -0.1f, -0.3f, -1.0f, 0.0f };
    s.output.ceiling = ceilings[(size_t) juce::jlimit (0, 3, ci ("output.ceiling"))];
    s.output.lufsMomentary = ci ("output.lufsMode") == 0;
    s.output.threshold = f ("output.threshold");
    s.output.releaseMs = f ("output.release");
    s.output.softClip = b ("output.softClip");
    s.output.masterMix = f ("output.masterMix");
    s.output.monoCheck = b ("output.monoCheck");

    s.tapeDrive.enabled = b ("tapeDrive.enabled");
    s.tapeDrive.drive = f ("tapeDrive.drive");
    s.tapeDrive.tone = f ("tapeDrive.tone");
    s.tapeDrive.speed = juce::jlimit (0, 2, ci ("tapeDrive.speed"));
    s.tapeDrive.trim = f ("tapeDrive.trim");
    s.tapeDrive.target = f ("tapeDrive.target");
    s.tapeDrive.focusEnabled = b ("tapeDrive.focusEnabled");
    s.tapeDrive.focusLow = f ("tapeDrive.focusLow");
    s.tapeDrive.focusHigh = f ("tapeDrive.focusHigh");

    s.glueComp.enabled = b ("glueComp.enabled");
    s.glueComp.threshold = f ("glueComp.thresh");
    static constexpr float ratios[3] { 2.0f, 4.0f, 10.0f };
    s.glueComp.ratio = ratios[(size_t) juce::jlimit (0, 2, ci ("glueComp.ratio"))];
    s.glueComp.attack = f ("glueComp.attack");
    s.glueComp.release = f ("glueComp.release");
    s.glueComp.makeup = f ("glueComp.makeup");
    s.glueComp.target = f ("glueComp.target");
    s.glueComp.focusEnabled = b ("glueComp.focusEnabled");
    s.glueComp.focusLow = f ("glueComp.focusLow");
    s.glueComp.focusHigh = f ("glueComp.focusHigh");

    s.pump.enabled = b ("pump.enabled");
    s.pump.depth = f ("pump.depth");
    static constexpr float pumpRates[3] { 1.0f, 2.0f, 4.0f };
    s.pump.rateBeats = pumpRates[(size_t) juce::jlimit (0, 2, ci ("pump.rate"))];
    s.pump.shape = f ("pump.shape");
    s.pump.mix = f ("pump.mix");
    s.pump.filterEnabled = b ("pump.filterEnabled");
    s.pump.cutoffLow = f ("pump.cutoffLow");
    s.pump.cutoffHigh = f ("pump.cutoffHigh");
    s.pump.resonance = f ("pump.resonance");
    s.pump.filterAmount = f ("pump.filterAmount");
    s.pump.smoothMs = f ("pump.smooth");
    s.pump.phaseDegrees = f ("pump.phase");

    s.lofiDrift.enabled = b ("lofiDrift.enabled");
    s.lofiDrift.wobble = f ("lofiDrift.wobble");
    s.lofiDrift.noise = f ("lofiDrift.noise");
    s.lofiDrift.bitCrush = f ("lofiDrift.bitCrush");
    s.lofiDrift.lowPass = f ("lofiDrift.lowPass");

    s.autoPan.enabled = b ("autoPan.enabled");
    s.autoPan.depth = f ("autoPan.depth");
    static constexpr float autoPanRates[4] { 0.5f, 1.0f, 2.0f, 4.0f };
    s.autoPan.rateBeats = autoPanRates[(size_t) juce::jlimit (0, 3, ci ("autoPan.rate"))];
    s.autoPan.phaseDegrees = f ("autoPan.phase");
    s.autoPan.smooth = f ("autoPan.smooth");
    s.autoPan.wave = juce::jlimit (0, 4, ci ("autoPan.wave"));
    s.delay.enabled = b ("delay.enabled");
    s.delay.sync = juce::jlimit (0, 4, ci ("delay.sync"));
    s.delay.feedback = f ("delay.feedback");
    s.delay.mix = f ("delay.mix");
    s.reverb.enabled = b ("reverb.enabled");
    s.reverb.type = juce::jlimit (0, 4, ci ("reverb.type"));
    s.reverb.decay = f ("reverb.decay");
    s.reverb.preDelay = f ("reverb.preDelay");
    s.reverb.damping = f ("reverb.damping");
    s.reverb.mix = f ("reverb.mix");

    s.input.enabled = b ("input.enabled");
    s.input.gainDb = f ("input.gain");
    s.input.invert = b ("input.polarity");
    s.input.pan = f ("input.pan");
    s.input.mono = b ("input.mono");

    s.eq.enabled = b ("eq.enabled");
    s.eq.outGainDb = f ("eq.outGain");
    static constexpr int eqSlopes[4] { 12, 24, 36, 48 };
    const auto eqSlope = [&] (const char* id)
    {
        return eqSlopes[(size_t) juce::jlimit (0, 3, ci (id))];
    };
    s.eq.hp.on = b ("eq.hpOn");
    s.eq.hp.freq = f ("eq.hpFreq");
    s.eq.hp.slopeDbPerOct = eqSlope ("eq.hpSlope");
    s.eq.lowShelf.on = b ("eq.lsOn");
    s.eq.lowShelf.freq = f ("eq.lsFreq");
    s.eq.lowShelf.gainDb = f ("eq.lsGain");
    s.eq.lowShelf.q = f ("eq.lsQ");
    s.eq.bell1.on = b ("eq.b1On");
    s.eq.bell1.freq = f ("eq.b1Freq");
    s.eq.bell1.gainDb = f ("eq.b1Gain");
    s.eq.bell1.q = f ("eq.b1Q");
    s.eq.bell2.on = b ("eq.b2On");
    s.eq.bell2.freq = f ("eq.b2Freq");
    s.eq.bell2.gainDb = f ("eq.b2Gain");
    s.eq.bell2.q = f ("eq.b2Q");
    s.eq.highShelf.on = b ("eq.hsOn");
    s.eq.highShelf.freq = f ("eq.hsFreq");
    s.eq.highShelf.gainDb = f ("eq.hsGain");
    s.eq.highShelf.q = f ("eq.hsQ");
    s.eq.lp.on = b ("eq.lpOn");
    s.eq.lp.freq = f ("eq.lpFreq");
    s.eq.lp.slopeDbPerOct = eqSlope ("eq.lpSlope");
    s.eq.target = f ("eq.target");
    s.eq.focusEnabled = b ("eq.focusEnabled");
    s.eq.focusLow = f ("eq.focusLow");
    s.eq.focusHigh = f ("eq.focusHigh");

    s.comp.enabled = b ("comp.enabled");
    s.comp.thresholdDb = f ("comp.thresh");
    s.comp.ratio = f ("comp.ratio");
    s.comp.attackMs = f ("comp.attack");
    s.comp.releaseMs = f ("comp.release");
    s.comp.kneeDb = f ("comp.knee");
    s.comp.scHpfHz = f ("comp.scHpf");
    s.comp.mixPct = f ("comp.mix");
    s.comp.rmsDetect = ci ("comp.detect") == 1;
    s.comp.makeupDb = f ("comp.makeup");
    s.comp.target = f ("comp.target");
    s.comp.useSidechain = b ("comp.useSc");
    s.comp.focusEnabled = b ("comp.focusEnabled");
    s.comp.focusLow = f ("comp.focusLow");
    s.comp.focusHigh = f ("comp.focusHigh");

    s.gate.useSidechain = b ("gate.useSc");
    s.gate.enabled = b ("gate.enabled");
    s.gate.thresholdDb = f ("gate.thresh");
    s.gate.rangeDb = f ("gate.range");
    s.gate.attackMs = f ("gate.attack");
    s.gate.holdMs = f ("gate.hold");
    s.gate.releaseMs = f ("gate.release");
    s.gate.scHpfHz = f ("gate.scHpf");
    s.gate.target = f ("gate.target");
    s.gate.focusEnabled = b ("gate.focusEnabled");
    s.gate.focusLow = f ("gate.focusLow");
    s.gate.focusHigh = f ("gate.focusHigh");

    s.transient.enabled = b ("transient.enabled");
    s.transient.attack = f ("transient.attack");
    s.transient.sustain = f ("transient.sustain");
    s.transient.target = f ("transient.target");
    s.transient.focusEnabled = b ("transient.focusEnabled");
    s.transient.focusLow = f ("transient.focusLow");
    s.transient.focusHigh = f ("transient.focusHigh");

    s.deEsser.useSidechain = b ("deEsser.useSc");
    s.deEsser.enabled = b ("deEsser.enabled");
    s.deEsser.thresholdDb = f ("deEsser.thresh");
    s.deEsser.freqHz = f ("deEsser.freq");
    s.deEsser.ratio = f ("deEsser.ratio");
    s.deEsser.attackMs = f ("deEsser.attack");
    s.deEsser.releaseMs = f ("deEsser.release");
    s.deEsser.mixPct = f ("deEsser.mix");
    s.deEsser.target = f ("deEsser.target");
    s.deEsser.focusEnabled = b ("deEsser.focusEnabled");
    s.deEsser.focusLow = f ("deEsser.focusLow");
    s.deEsser.focusHigh = f ("deEsser.focusHigh");

    s.rider.enabled = b ("rider.enabled");
    s.rider.targetDb = f ("rider.target");
    s.rider.rangeDb = f ("rider.range");
    s.rider.speedMs = f ("rider.speed");
    s.rider.floorDb = f ("rider.floor");
    s.rider.useSidechain = b ("rider.useSc");

    s.spacer.enabled = b ("spacer.enabled");
    s.spacer.amount = f ("spacer.amount");
    s.spacer.rangeDb = f ("spacer.range");
    s.spacer.attackMs = f ("spacer.attack");
    s.spacer.releaseMs = f ("spacer.release");

    s.multiband.enabled = b ("multiband.enabled");
    s.multiband.x1 = f ("multiband.x1");
    s.multiband.x2 = f ("multiband.x2");
    s.multiband.x3 = f ("multiband.x3");
    s.multiband.threshDb[0] = f ("multiband.th1");
    s.multiband.ratio[0] = f ("multiband.ra1");
    s.multiband.gainDb[0] = f ("multiband.g1");
    s.multiband.threshDb[1] = f ("multiband.th2");
    s.multiband.ratio[1] = f ("multiband.ra2");
    s.multiband.gainDb[1] = f ("multiband.g2");
    s.multiband.threshDb[2] = f ("multiband.th3");
    s.multiband.ratio[2] = f ("multiband.ra3");
    s.multiband.gainDb[2] = f ("multiband.g3");
    s.multiband.threshDb[3] = f ("multiband.th4");
    s.multiband.ratio[3] = f ("multiband.ra4");
    s.multiband.gainDb[3] = f ("multiband.g4");
    s.multiband.attackMs = f ("multiband.attack");
    s.multiband.releaseMs = f ("multiband.release");
    s.multiband.mixPct = f ("multiband.mix");

    s.resonance.enabled = b ("resonance.enabled");
    s.resonance.depth = f ("resonance.depth");
    s.resonance.focusLow = f ("resonance.low");
    s.resonance.focusHigh = f ("resonance.high");
    s.resonance.speedMs = f ("resonance.speed");
    s.resonance.mixPct = f ("resonance.mix");

    s.voice.enabled = b ("voice.enabled");
    s.voice.amount = f ("voice.amount");
    s.voice.tone = f ("voice.tone");
    s.voice.doubler = f ("voice.doubler");
    s.voice.space = f ("voice.space");

    return s;
}

void AudyoRackAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    setLatencySamples (engine.getLatencySamples());
    engine.setParameters (buildParameterState());
    applyOrderFromJSON (getUiStateJSON());
}

void AudyoRackAudioProcessor::releaseResources()
{
    engine.releaseResources();
}

bool AudyoRackAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& output = layouts.getMainOutputChannelSet();
    const auto& input = layouts.getMainInputChannelSet();

    if (input != output)
        return false;

    if (input != juce::AudioChannelSet::mono() && input != juce::AudioChannelSet::stereo())
        return false;

    if (layouts.inputBuses.size() > 1)
    {
        const auto& sc = layouts.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != juce::AudioChannelSet::mono() && sc != juce::AudioChannelSet::stereo())
            return false;
    }

    return true;
}

void AudyoRackAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);
    juce::ScopedNoDenormals noDenormals;

    const auto totalInputChannels = getTotalNumInputChannels();
    const auto totalOutputChannels = getTotalNumOutputChannels();

    for (int ch = totalInputChannels; ch < totalOutputChannels; ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    drench::TransportState transport;
    transport.bpm = 120.0;

    if (auto* playHead = getPlayHead())
    {
        if (const auto position = playHead->getPosition())
        {
            if (const auto bpm = position->getBpm())
                if (*bpm > 0.0)
                    transport.bpm = *bpm;

            if (const auto ppq = position->getPpqPosition())
            {
                transport.ppqPosition = *ppq;
                transport.hostPositionValid = true;
                hostPpq.store (*ppq);
            }

            transport.isPlaying = position->getIsPlaying();
        }
    }

    hostBpm.store (transport.bpm);
    hostPlaying.store (transport.isPlaying);

    engine.setParameters (buildParameterState());

    auto mainBuffer = getBusBuffer (buffer, true, 0);
    const bool hasSc = getBusCount (true) > 1 && getChannelCountOfBus (true, 1) > 0;
    auto scBuffer = getBusBuffer (buffer, true, hasSc ? 1 : 0);
    engine.process (mainBuffer, transport, hasSc ? &scBuffer : nullptr);

    if (visualsEnabled.load (std::memory_order_relaxed) && mainBuffer.getNumChannels() > 0)
    {
        auto w = visualWrite.load (std::memory_order_relaxed);
        const auto r = visualRead.load (std::memory_order_acquire);
        const int count = juce::jmin (mainBuffer.getNumSamples(), (int) (8192u - (w - r)));
        const auto* left = mainBuffer.getReadPointer (0);
        const auto* right = mainBuffer.getNumChannels() > 1 ? mainBuffer.getReadPointer (1) : left;
        for (int i = 0; i < count; ++i)
        {
            visualRing[(w + (uint32_t) i) & 8191u] = left[i];
            visualRingRight[(w + (uint32_t) i) & 8191u] = right[i];
        }
        visualWrite.store (w + (uint32_t) count, std::memory_order_release);
    }
}

juce::AudioProcessorEditor* AudyoRackAudioProcessor::createEditor()
{
#if JUCE_WEB_BROWSER
    return new AudyoRackEditor (*this);
#else
    return new juce::GenericAudioProcessorEditor (*this);
#endif
}

juce::String AudyoRackAudioProcessor::getUiStateJSON() const
{
    const juce::ScopedLock lock (uiStateLock);
    return uiStateJSON;
}

juce::var AudyoRackAudioProcessor::getUiStateVar() const
{
    return juce::JSON::parse (getUiStateJSON());
}

void AudyoRackAudioProcessor::applyOrderFromJSON (const juce::String& json)
{
    const auto parsed = juce::JSON::parse (json);
    if (auto* object = parsed.getDynamicObject())
    {
        const auto order = object->getProperty ("order");
        if (order.isArray())
        {
            juce::StringArray ids;
            const auto solo = object->getProperty ("solo").toString();
            for (const auto& item : *order.getArray())
                ids.add (item.toString());

            if (solo.isNotEmpty() && ids.contains (solo))
                ids = juce::StringArray { solo };

            engine.setOrder (ids);
        }
    }
}

void AudyoRackAudioProcessor::setUiStateJSON (const juce::String& json)
{
    auto normalized = json;
    auto parsedUi = juce::JSON::parse (json);
    if (auto* object = parsedUi.getDynamicObject())
    {
        auto order = object->getProperty ("order");
        if (order.isArray())
        {
            juce::StringArray ids;
            for (const auto& item : *order.getArray())
                ids.add (item.toString());

            if (ids.contains ("space"))
            {
                const auto copyParameter = [this] (const char* from, const char* to)
                {
                    auto* source = apvts.getRawParameterValue (from);
                    auto* dest = apvts.getParameter (to);
                    if (source != nullptr && dest != nullptr)
                        dest->setValueNotifyingHost (dest->convertTo0to1 (source->load()));
                };
                if (! ids.contains ("delay"))
                {
                    copyParameter ("space.enabled", "delay.enabled");
                    copyParameter ("space.delaySync", "delay.sync");
                    copyParameter ("space.feedback", "delay.feedback");
                    copyParameter ("space.mix", "delay.mix");
                }
                if (! ids.contains ("reverb"))
                {
                    copyParameter ("space.enabled", "reverb.enabled");
                    copyParameter ("space.reverbType", "reverb.type");
                    copyParameter ("space.decay", "reverb.decay");
                    copyParameter ("space.preDelay", "reverb.preDelay");
                    copyParameter ("space.mix", "reverb.mix");
                }
                juce::Array<juce::var> migrated;
                juce::StringArray seen;
                for (const auto& id : ids)
                {
                    const auto expanded = id == "space" ? juce::StringArray { "delay", "reverb" }
                                                        : juce::StringArray { id };
                    for (const auto& next : expanded)
                        if (! seen.contains (next) && seen.size() < 25)
                        {
                            seen.add (next);
                            migrated.add (next);
                        }
                }
                object->setProperty ("order", juce::var (migrated));
                if (object->getProperty ("solo").toString() == "space")
                    object->setProperty ("solo", juce::var());
                normalized = juce::JSON::toString (parsedUi, false);
            }
        }
    }
    {
        const juce::ScopedLock lock (uiStateLock);
        uiStateJSON = normalized.isNotEmpty() ? normalized : makeDefaultUiStateJSON();
    }

    applyOrderFromJSON (normalized);

    const auto parsed = juce::JSON::parse (json);
    if (auto* object = parsed.getDynamicObject())
    {
        if (object->getProperty ("reason").toString() == "presetApply")
        {
            if (auto* magnitude = apvts.getParameter ("master.magnitude"))
                magnitude->setValueNotifyingHost (magnitude->convertTo0to1 (100.0f));
        }
    }
}

juce::var AudyoRackAudioProcessor::getParameterValueForUI (juce::StringRef id) const
{
    const auto spec = drench::findParameter (id);
    if (spec == nullptr)
        return {};

    const auto index = drench::parameterIndexForRawId (id);
    if (! juce::isPositiveAndBelow (index, (int) parameterPointers.size())
        || parameterPointers[(size_t) index] == nullptr)
        return {};

    const auto raw = parameterPointers[(size_t) index]->load();

    switch (spec->type)
    {
        case drench::ParamType::boolValue:
            return juce::var (raw >= 0.5f);

        case drench::ParamType::choice:
            return drench::choiceRawForIndex (*spec, juce::roundToInt (raw));

        case drench::ParamType::floatValue:
            return juce::var ((double) raw);
    }

    return {};
}

void AudyoRackAudioProcessor::setParameterFromUI (juce::StringRef id, const juce::var& value)
{
    const auto spec = drench::findParameter (id);
    auto* parameter = apvts.getParameter (id);
    if (spec == nullptr || parameter == nullptr)
        return;

    switch (spec->type)
    {
        case drench::ParamType::boolValue:
        {
            const auto on = value.isBool() ? (bool) value : value.isInt() || value.isDouble() ? ((double) value >= 0.5) : value.toString().equalsIgnoreCase ("true");
            parameter->setValueNotifyingHost (on ? 1.0f : 0.0f);
            break;
        }

        case drench::ParamType::choice:
        {
            const auto index = drench::choiceIndexForRaw (*spec, value);
            if (index >= 0)
                parameter->setValueNotifyingHost (parameter->convertTo0to1 ((float) index));
            break;
        }

        case drench::ParamType::floatValue:
        {
            const auto raw = value.isDouble() || value.isInt() ? (float) (double) value : value.toString().getFloatValue();
            parameter->setValueNotifyingHost (parameter->convertTo0to1 (raw));
            break;
        }
    }
}

void AudyoRackAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree wrapper ("DRENCH_STATE");
    wrapper.setProperty ("version", 2, nullptr);
    wrapper.setProperty ("uiState", getUiStateJSON(), nullptr);
    wrapper.appendChild (apvts.copyState(), nullptr);

    if (auto xml = wrapper.createXml())
        copyXmlToBinary (*xml, destData);
}

void AudyoRackAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr)
        return;

    const auto tree = juce::ValueTree::fromXml (*xml);
    if (! tree.isValid())
        return;

    if (tree.hasType ("DRENCH_STATE"))
    {
        if (const auto params = tree.getChildWithName ("PARAMETERS"); params.isValid())
            apvts.replaceState (params);

        const auto ui = tree.getProperty ("uiState").toString();
        if (ui.isNotEmpty())
            setUiStateJSON (ui);
    }
    else if (tree.hasType ("PARAMETERS"))
    {
        apvts.replaceState (tree);
    }
    else if (tree.hasType ("AUDYORACK"))
    {
        migrateV1State (tree);
    }

    engine.setParameters (buildParameterState());
}

void AudyoRackAudioProcessor::migrateV1State (const juce::ValueTree& state)
{
    juce::StringArray order;

    for (const auto& slot : state)
    {
        if (! slot.hasType ("SLOT"))
            continue;

        const auto type = slot.getProperty ("type").toString();
        juce::String mapped;

        if (type == "cut") mapped = "tone";
        else if (type == "move") mapped = "movement";
        else if (type == "space") mapped = "space";
        else if (type == "underwater") mapped = "underwater";

        if (mapped.isNotEmpty() && ! order.contains (mapped))
            order.add (mapped);
    }

    if (order.isEmpty())
        order = { "tone", "movement", "space", "width", "underwater" };

    if (! order.contains ("output"))
        order.add ("output");

    setUiStateJSON (buildUiStateJSON (order));
}

} // namespace audyo

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new audyo::AudyoRackAudioProcessor();
}
