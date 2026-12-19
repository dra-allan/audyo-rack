#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include <iostream>
#include <set>
#include "../Source/PluginProcessor.h"
#include "../Source/Drench/DrenchParameters.h"
#include "../Source/Drench/DrenchEngine.h"

using namespace audyo;

namespace
{
int checks = 0;
int failures = 0;

void check (bool condition, const juce::String& message)
{
    ++checks;
    if (! condition)
    {
        ++failures;
        std::cerr << "  FAIL: " << message << std::endl;
    }
}

void checkClose (double actual, double expected, double tolerance, const juce::String& message)
{
    check (std::abs (actual - expected) <= tolerance,
           message + " (expected " + juce::String (expected, 5) + ", got " + juce::String (actual, 5) + ")");
}

juce::AudioBuffer<float> makeSine (int channels, int samples, double frequency, double sampleRate, float amplitude)
{
    juce::AudioBuffer<float> buffer (channels, samples);
    for (int ch = 0; ch < channels; ++ch)
        for (int i = 0; i < samples; ++i)
            buffer.setSample (ch, i, amplitude * (float) std::sin (juce::MathConstants<double>::twoPi * frequency
                                                                   * (double) i / sampleRate));
    return buffer;
}

juce::AudioBuffer<float> makeConstant (int channels, int samples, float left, float right)
{
    juce::AudioBuffer<float> buffer (channels, samples);
    for (int i = 0; i < samples; ++i)
    {
        buffer.setSample (0, i, left);
        if (channels > 1)
            buffer.setSample (1, i, right);
    }
    return buffer;
}

float rms (const juce::AudioBuffer<float>& buffer, int channel, int start, int end)
{
    start = juce::jmax (0, start);
    end = juce::jmin (buffer.getNumSamples(), end);
    if (end <= start)
        return 0.0f;

    double sum = 0.0;
    for (int i = start; i < end; ++i)
        sum += (double) buffer.getSample (channel, i) * buffer.getSample (channel, i);

    return (float) std::sqrt (sum / (double) (end - start));
}

bool isFinite (const juce::AudioBuffer<float>& buffer)
{
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        for (int i = 0; i < buffer.getNumSamples(); ++i)
            if (! std::isfinite (buffer.getSample (ch, i)))
                return false;

    return true;
}

void disableAll (drench::DrenchParamState& state)
{
    state.masterBypass = false;
    state.tone.enabled = false;
    state.movement.enabled = false;
    state.space.enabled = false;
    state.width.enabled = false;
    state.underwater.enabled = false;
    state.output.enabled = false;
    state.tapeDrive.enabled = false;
    state.glueComp.enabled = false;
    state.pump.enabled = false;
    state.lofiDrift.enabled = false;
    state.autoPan.enabled = false;
}

drench::TransportState makeTransport (double ppq = 0.0, bool playing = true, bool valid = true)
{
    drench::TransportState t;
    t.bpm = 120.0;
    t.ppqPosition = ppq;
    t.isPlaying = playing;
    t.hostPositionValid = valid;
    return t;
}

//==============================================================================
void testParameterManifest()
{
    const auto& specs = drench::allParameters();
    check ((int) specs.size() == 63, "manifest has 63 parameters");

    std::set<juce::String> ids;
    for (const auto& spec : specs)
    {
        check (ids.insert (spec.id).second, "duplicate parameter id: " + spec.id);
        check (drench::parameterIndexForId (spec.id) >= 0, "parameter index resolves: " + spec.id);
        check (drench::findParameter (spec.id) != nullptr, "findParameter resolves: " + spec.id);
    }

    AudyoRackAudioProcessor processor;
    check (processor.getParameters().size() == 63, "APVTS has 63 parameters");

    const auto lowCut = dynamic_cast<juce::AudioParameterFloat*> (processor.getValueTreeState().getParameter ("tone.lowCut"));
    check (lowCut != nullptr, "tone.lowCut is a float parameter");
    if (lowCut != nullptr)
    {
        checkClose (lowCut->convertFrom0to1 (0.5f), std::sqrt (20.0 * 500.0), 0.05, "tone.lowCut log midpoint");
        checkClose (lowCut->convertTo0to1 (100.0f), std::log (5.0) / std::log (25.0), 0.0001, "tone.lowCut log inverse");
        checkClose (lowCut->get(), 55.0, 0.001, "tone.lowCut default");
    }

    const auto highCut = dynamic_cast<juce::AudioParameterFloat*> (processor.getValueTreeState().getParameter ("tone.highCut"));
    check (highCut != nullptr, "tone.highCut is a float parameter");
    if (highCut != nullptr)
        checkClose (highCut->convertFrom0to1 (0.5f), std::sqrt (1000.0 * 20000.0), 0.5, "tone.highCut log midpoint");

    const auto decay = dynamic_cast<juce::AudioParameterFloat*> (processor.getValueTreeState().getParameter ("space.decay"));
    check (decay != nullptr, "space.decay is a float parameter");
    if (decay != nullptr)
        checkClose (decay->convertFrom0to1 (0.5f), std::sqrt (0.4 * 12.0), 0.001, "space.decay log midpoint");

    const auto slope = dynamic_cast<juce::AudioParameterChoice*> (processor.getValueTreeState().getParameter ("tone.slope"));
    check (slope != nullptr && slope->getIndex() == 1, "tone.slope defaults to 24 dB");

    const auto delaySync = dynamic_cast<juce::AudioParameterChoice*> (processor.getValueTreeState().getParameter ("space.delaySync"));
    check (delaySync != nullptr && delaySync->getIndex() == 2, "space.delaySync defaults to 1/4");

    const auto sweep = dynamic_cast<juce::AudioParameterChoice*> (processor.getValueTreeState().getParameter ("underwater.sweep"));
    check (sweep != nullptr && sweep->getIndex() == 3, "underwater.sweep defaults to 4 bars");

    const auto ceiling = dynamic_cast<juce::AudioParameterChoice*> (processor.getValueTreeState().getParameter ("output.ceiling"));
    check (ceiling != nullptr && ceiling->getIndex() == 1, "output.ceiling defaults to -0.3");

    check ((bool) processor.getParameterValueForUI ("tone.enabled"), "tone.enabled UI raw is bool true");
    check (processor.getParameterValueForUI ("tone.slope").equals (24.0), "tone.slope UI raw is 24");
    check (processor.getParameterValueForUI ("space.reverbType").toString() == "HALL", "space.reverbType UI raw is HALL");
    check (processor.getParameterValueForUI ("space.delaySync").toString() == "1/4", "space.delaySync UI raw is 1/4");
    checkClose ((double) processor.getParameterValueForUI ("output.ceiling"), -0.3, 0.0001, "output.ceiling UI raw is -0.3");

    processor.setParameterFromUI ("tone.slope", juce::var (36.0));
    check (slope != nullptr && slope->getIndex() == 2, "tone.slope maps raw 36 to index 2");
    check (processor.getParameterValueForUI ("tone.slope").equals (36.0), "tone.slope round trips raw 36");

    processor.setParameterFromUI ("space.reverbType", juce::var ("SPRING"));
    const auto reverb = dynamic_cast<juce::AudioParameterChoice*> (processor.getValueTreeState().getParameter ("space.reverbType"));
    check (reverb != nullptr && reverb->getIndex() == 4, "space.reverbType maps SPRING to index 4");
    check (processor.getParameterValueForUI ("space.reverbType").toString() == "SPRING", "space.reverbType round trips SPRING");

    processor.setParameterFromUI ("tone.highCut", juce::var (12000.0));
    checkClose ((double) processor.getParameterValueForUI ("tone.highCut"), 12000.0, 0.01, "float parameter round trips");
}

void testEngineBasics()
{
    constexpr double sr = 48000.0;
    constexpr int block = 4096;

    // Pure bypass with every module disabled.
    {
        drench::DrenchEngine engine;
        engine.prepare (sr, block);
        engine.setOrder (drench::moduleIds());
        drench::DrenchParamState state;
        disableAll (state);
        engine.setParameters (state);

        auto input = makeSine (2, block, 440.0, sr, 0.4f);
        auto output = input;
        engine.process (output, makeTransport());
        check (isFinite (output), "disabled engine output is finite");
        check (std::abs (output.getSample (0, 2000) - input.getSample (0, 2000)) < 1e-6f,
               "disabled chain passes audio unchanged");
    }

    // Master bypass crossfades back to input.
    {
        drench::DrenchEngine engine;
        engine.prepare (sr, block);
        engine.setOrder (drench::moduleIds());
        drench::DrenchParamState state;
        disableAll (state);
        state.masterBypass = true;
        engine.setParameters (state);

        auto input = makeSine (2, block, 440.0, sr, 0.4f);
        auto output = input;
        engine.process (output, makeTransport());
        checkClose ((double) output.getSample (0, block - 1), (double) input.getSample (0, block - 1), 1e-6, "master bypass settles to dry");
    }

    // Tone low-cut attenuates low frequencies.
    {
        drench::DrenchEngine engine;
        engine.prepare (sr, block);
        engine.setOrder ({ "tone" });
        drench::DrenchParamState state;
        disableAll (state);
        state.tone.enabled = true;
        state.tone.lowCut = 500.0f;
        state.tone.highCut = 1000.0f;
        state.tone.slope = 24;
        state.tone.tilt = 0.0f;
        engine.setParameters (state);

        auto output = makeSine (2, block, 100.0, sr, 0.5f);
        engine.process (output, makeTransport());
        check (rms (output, 0, block / 2, block) < 0.08f, "tone low-cut attenuates 100 Hz");
        check (isFinite (output), "tone output finite");
    }

    // Width 0 collapses side energy.
    {
        drench::DrenchEngine engine;
        engine.prepare (sr, block);
        engine.setOrder ({ "width" });
        drench::DrenchParamState state;
        disableAll (state);
        state.width.enabled = true;
        state.width.width = 0.0f;
        state.width.monoMaker = 300.0f;
        state.width.msBal = 0.0f;
        state.width.pan = 0.0f;
        engine.setParameters (state);

        auto output = makeConstant (2, block, 0.5f, -0.25f);
        engine.process (output, makeTransport());
        float maxDiff = 0.0f;
        for (int i = block / 2; i < block; ++i)
            maxDiff = juce::jmax (maxDiff, std::abs (output.getSample (0, i) - output.getSample (1, i)));
        check (maxDiff < 1e-4f, "width 0 collapses stereo to mono");
    }

    // Output limiter and mono check.
    {
        drench::DrenchEngine engine;
        engine.prepare (sr, block);
        engine.setOrder ({ "output" });
        drench::DrenchParamState state;
        disableAll (state);
        state.output.enabled = true;
        state.output.trim = 0.0f;
        state.output.softClip = false;
        state.output.ceiling = -1.0f;
        state.output.masterMix = 100.0f;
        state.output.monoCheck = false;
        engine.setParameters (state);

        auto output = makeSine (2, block, 1000.0, sr, 1.8f);
        engine.process (output, makeTransport());
        float peak = 0.0f;
        for (int i = block / 2; i < block; ++i)
            peak = juce::jmax (peak, std::abs (output.getSample (0, i)));
        check (peak <= 0.95f, "output limiter holds peak below -0.3 dBFS region");
        check (engine.getGainReductionDb() > 1.0f, "limiter reports gain reduction");

        state.output.ceiling = 0.0f;
        state.output.monoCheck = true;
        engine.setParameters (state);
        auto mono = makeConstant (2, block, 0.5f, 0.25f);
        engine.process (mono, makeTransport());
        checkClose (mono.getSample (0, block - 1), mono.getSample (1, block - 1), 1e-6, "mono check makes L and R equal");
        checkClose (mono.getSample (0, block - 1), 0.375, 0.01, "mono check averages channels");
    }

    // Space creates a tail from an impulse.
    {
        drench::DrenchEngine engine;
        engine.prepare (sr, block);
        engine.setOrder ({ "space" });
        drench::DrenchParamState state;
        disableAll (state);
        state.space.enabled = true;
        state.space.mix = 100.0f;
        state.space.feedback = 50.0f;
        state.space.decay = 4.0f;
        state.space.preDelay = 5.0f;
        state.space.reverbType = 0;
        state.space.delaySync = 2;
        engine.setParameters (state);

        juce::AudioBuffer<float> impulse (2, block);
        impulse.clear();
        impulse.setSample (0, 0, 0.8f);
        impulse.setSample (1, 0, 0.8f);
        engine.process (impulse, makeTransport());
        check (isFinite (impulse), "space output is finite");
        check (rms (impulse, 0, 1000, block) > 1e-4f, "space produces a reverb/delay tail");
    }

    // Underwater static and tempo-synced sweep.
    {
        drench::DrenchEngine engine;
        engine.prepare (sr, block);
        engine.setOrder ({ "underwater" });
        drench::DrenchParamState state;
        disableAll (state);
        state.underwater.enabled = true;
        state.underwater.depth = 100.0f;
        state.underwater.sweepBars = 0;
        state.underwater.drive = 0.0f;
        state.underwater.resonance = 0.0f;
        state.underwater.curveLog = true;
        engine.setParameters (state);

        auto high = makeSine (2, block, 4000.0, sr, 0.5f);
        engine.process (high, makeTransport());
        check (rms (high, 0, block / 2, block) < 0.2f, "underwater static sweep attenuates 4 kHz at full depth");

        state.underwater.sweepBars = 4;
        engine.setParameters (state);
        auto open = makeSine (2, block, 4000.0, sr, 0.5f);
        engine.process (open, makeTransport (0.0));
        auto closed = makeSine (2, block, 4000.0, sr, 0.5f);
        engine.process (closed, makeTransport (8.0));
        check (rms (closed, 0, block / 2, block) < rms (open, 0, block / 2, block) * 0.5f,
               "underwater sweep closes at bar midpoint");
    }

    // Movement, TapeDrive, GlueComp, Pump, LofiDrift, AutoPan produce finite audio.
    {
        drench::DrenchEngine engine;
        engine.prepare (sr, block);
        engine.setOrder (drench::moduleIds());
        drench::DrenchParamState state;
        disableAll (state);
        state.movement.enabled = true;
        state.movement.mix = 70.0f;
        state.movement.rate = 2.0f;
        state.movement.voices = 4;
        state.movement.detune = 50.0f;
        state.movement.spread = 80.0f;
        state.tapeDrive.enabled = true;
        state.tapeDrive.drive = 80.0f;
        state.tapeDrive.tone = 60.0f;
        state.tapeDrive.speed = 0;
        state.glueComp.enabled = true;
        state.glueComp.threshold = -30.0f;
        state.glueComp.ratio = 10.0f;
        state.glueComp.attack = 5.0f;
        state.glueComp.release = 80.0f;
        state.glueComp.makeup = 0.0f;
        state.pump.enabled = true;
        state.pump.depth = 80.0f;
        state.pump.rateBeats = 1.0f;
        state.pump.shape = 50.0f;
        state.pump.mix = 100.0f;
        state.lofiDrift.enabled = true;
        state.lofiDrift.wobble = 50.0f;
        state.lofiDrift.noise = 20.0f;
        state.lofiDrift.bitCrush = 8.0f;
        state.lofiDrift.lowPass = 5000.0f;
        state.autoPan.enabled = true;
        state.autoPan.depth = 100.0f;
        state.autoPan.rateBeats = 0.5f;
        state.autoPan.phaseDegrees = 0.0f;
        state.autoPan.smooth = 100.0f;
        engine.setParameters (state);

        auto output = makeSine (2, block, 220.0, sr, 0.3f);
        engine.process (output, makeTransport (0.125));
        check (isFinite (output), "all remaining modules produce finite output");
        check (std::abs (output.getSample (0, block - 1)) < 20.0f, "all modules output bounded amplitude");

        // Glue comp should reduce a hot signal with zero makeup.
        drench::DrenchEngine glue;
        glue.prepare (sr, block);
        glue.setOrder ({ "glueComp" });
        drench::DrenchParamState glueState;
        disableAll (glueState);
        glueState.glueComp.enabled = true;
        glueState.glueComp.threshold = -30.0f;
        glueState.glueComp.ratio = 10.0f;
        glueState.glueComp.attack = 1.0f;
        glueState.glueComp.release = 20.0f;
        glueState.glueComp.makeup = 0.0f;
        glue.setParameters (glueState);
        auto glueOut = makeSine (2, block, 440.0, sr, 0.5f);
        glue.process (glueOut, makeTransport());
        check (rms (glueOut, 0, block / 2, block) < 0.2f, "glue comp reduces a hot sine");

        // Auto-pan swings energy when depth is full.
        drench::DrenchEngine pan;
        pan.prepare (sr, block);
        pan.setOrder ({ "autoPan" });
        drench::DrenchParamState panState;
        disableAll (panState);
        panState.autoPan.enabled = true;
        panState.autoPan.depth = 100.0f;
        panState.autoPan.rateBeats = 0.5f;
        panState.autoPan.phaseDegrees = 0.0f;
        panState.autoPan.smooth = 100.0f;
        pan.setParameters (panState);
        auto panRight = makeConstant (2, block, 0.5f, 0.5f);
        pan.process (panRight, makeTransport (0.125));
        check (rms (panRight, 1, block - 1000, block) > rms (panRight, 0, block - 1000, block) * 2.0f,
               "auto-pan moves energy to the right at phase 0.25");
    }

    // Pump at beat phase zero is fully ducked.
    {
        drench::DrenchEngine pump;
        pump.prepare (sr, block);
        pump.setOrder ({ "pump" });
        drench::DrenchParamState state;
        disableAll (state);
        state.pump.enabled = true;
        state.pump.depth = 100.0f;
        state.pump.rateBeats = 1.0f;
        state.pump.shape = 0.0f;
        state.pump.mix = 100.0f;
        pump.setParameters (state);

        auto onBeat = makeConstant (2, block, 0.5f, 0.5f);
        pump.process (onBeat, makeTransport (0.0));
        check (rms (onBeat, 0, block / 2, block) < 0.01f, "pump fully ducks at beat phase zero");

        auto offBeat = makeConstant (2, block, 0.5f, 0.5f);
        pump.process (offBeat, makeTransport (0.5));
        check (rms (offBeat, 0, block / 2, block) > 0.05f, "pump recovers off the beat");
    }

    // Lo-fi noise floor and wobble.
    {
        drench::DrenchEngine lofi;
        lofi.prepare (sr, block);
        lofi.setOrder ({ "lofiDrift" });
        drench::DrenchParamState state;
        disableAll (state);
        state.lofiDrift.enabled = true;
        state.lofiDrift.wobble = 40.0f;
        state.lofiDrift.noise = 100.0f;
        state.lofiDrift.bitCrush = 8.0f;
        state.lofiDrift.lowPass = 18000.0f;
        lofi.setParameters (state);

        juce::AudioBuffer<float> silence (2, block);
        silence.clear();
        lofi.process (silence, makeTransport());
        check (rms (silence, 0, block / 2, block) > 1e-5f, "lo-fi noise adds a floor to silence");
        check (isFinite (silence), "lo-fi output is finite");
    }
}

void testStateRoundTrip()
{
    AudyoRackAudioProcessor first;
    first.setParameterFromUI ("tone.lowCut", juce::var (120.0));
    first.setParameterFromUI ("tone.slope", juce::var (36.0));
    first.setParameterFromUI ("space.reverbType", juce::var ("PLATE"));
    first.setParameterFromUI ("output.monoCheck", juce::var (true));
    first.setParameterFromUI ("autoPan.rate", juce::var ("1B"));
    first.setUiStateJSON ("{\"order\":[\"tone\",\"tapeDrive\",\"output\",\"space\"],"
                          "\"bpm\":120,\"presetIndex\":2,\"activeSlot\":\"B\","
                          "\"snapshots\":{\"A\":null,\"B\":null},"
                          "\"userPresets\":[{\"name\":\"Mine\",\"order\":[\"tone\",\"output\"]}]}");

    juce::MemoryBlock block;
    first.getStateInformation (block);

    AudyoRackAudioProcessor second;
    second.setStateInformation (block.getData(), (int) block.getSize());

    checkClose ((double) second.getParameterValueForUI ("tone.lowCut"), 120.0, 0.01, "state restores float parameter");
    check (second.getParameterValueForUI ("tone.slope").equals (36.0), "state restores choice parameter");
    check (second.getParameterValueForUI ("space.reverbType").toString() == "PLATE", "state restores string choice");
    check ((bool) second.getParameterValueForUI ("output.monoCheck"), "state restores bool parameter");
    check (second.getParameterValueForUI ("autoPan.rate").toString() == "1B", "state restores autoPan rate");

    const auto order = second.getEngine().getOrder();
    check (order.size() == 4 && order[0] == "tone" && order[1] == "tapeDrive"
           && order[2] == "output" && order[3] == "space", "state restores chain order");

    const auto ui = second.getUiStateVar();
    auto* object = ui.getDynamicObject();
    check (object != nullptr && (int) object->getProperty ("presetIndex") == 2, "state restores UI preset index");
    check (object != nullptr && object->getProperty ("activeSlot").toString() == "B", "state restores active snapshot slot");
    check (object != nullptr && object->getProperty ("userPresets").size() == 1, "state restores user presets");
}

} // namespace

int main()
{
    testParameterManifest();
    testEngineBasics();
    testStateRoundTrip();

    std::cout << (failures == 0 ? "ALL TESTS PASSED" : "SOME TESTS FAILED")
              << " (" << (checks - failures) << "/" << checks << " checks)" << std::endl;

    return failures == 0 ? 0 : 1;
}
