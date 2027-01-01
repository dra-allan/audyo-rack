#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include <iostream>
#include <set>
#include <functional>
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

juce::AudioBuffer<float> makePinkNoise (int channels, int samples, float gain, int seed)
{
    juce::AudioBuffer<float> buffer (channels, samples);
    for (int ch = 0; ch < channels; ++ch)
    {
        juce::Random random (seed + ch * 7919);
        float b0 = 0.0f, b1 = 0.0f, b2 = 0.0f;
        for (int i = 0; i < samples; ++i)
        {
            const auto white = random.nextFloat() * 2.0f - 1.0f;
            b0 = 0.99765f * b0 + white * 0.0990460f;
            b1 = 0.96300f * b1 + white * 0.2965164f;
            b2 = 0.57000f * b2 + white * 1.0526913f;
            const auto pink = (b0 + b1 + b2 + white * 0.1848f) * 0.25f;
            buffer.setSample (ch, i, pink * gain);
        }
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
    state.delay.enabled = false;
    state.reverb.enabled = false;
    state.width.enabled = false;
    state.underwater.enabled = false;
    state.output.enabled = false;
    state.tapeDrive.enabled = false;
    state.glueComp.enabled = false;
    state.pump.enabled = false;
    state.lofiDrift.enabled = false;
    state.autoPan.enabled = false;
    state.input.enabled = false;
    state.eq.enabled = false;
    state.comp.enabled = false;
    state.comp.model = 0; // Generic compressor tests use the clean circuit.
    state.gate.enabled = false;
    state.transient.enabled = false;
    state.deEsser.enabled = false;
    state.rider.enabled = false;
    state.spacer.enabled = false;
    state.multiband.enabled = false;
    state.resonance.enabled = false;
    state.voice.enabled = false;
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
    check ((int) specs.size() == 501, "manifest has 501 parameters");

    std::set<juce::String> ids;
    for (const auto& spec : specs)
    {
        check (ids.insert (spec.id).second, "duplicate parameter id: " + spec.id);
        check (drench::parameterIndexForId (spec.id) >= 0, "parameter index resolves: " + spec.id);
        check (drench::findParameter (spec.id) != nullptr, "findParameter resolves: " + spec.id);
    }

    AudyoRackAudioProcessor processor;
    check (processor.getParameters().size() == 501, "APVTS has 501 parameters");
    check (drench::moduleIds().size() == 31, "manifest has 31 module ids");
    check (drench::parameterIndexForId ("input.enabled") == 63, "suite parameters append at index 63");
    check (drench::parameterIndexForId ("deEsser.mix") == 118, "suite ends at index 118");
    check (drench::parameterIndexForId ("master.magnitude") == 119, "master.magnitude appends at index 119");
    check (drench::parameterIndexForId ("tapeDrive.target") == 120, "tapeDrive.target appends at index 120");
    check (drench::parameterIndexForId ("glueComp.target") == 121, "glueComp.target appends at index 121");
    check (drench::parameterIndexForId ("space.target") == 122, "space.target appends at index 122");
    check (drench::parameterIndexForId ("tone.target") == 123, "tone.target appends at index 123");
    check (drench::parameterIndexForId ("eq.target") == 124, "eq.target appends at index 124");
    check (drench::parameterIndexForId ("comp.target") == 125, "comp.target appends at index 125");
    check (drench::parameterIndexForId ("gate.target") == 126, "gate.target appends at index 126");
    check (drench::parameterIndexForId ("transient.target") == 127, "transient.target appends at index 127");
    check (drench::parameterIndexForId ("deEsser.target") == 128, "deEsser.target appends at index 128");
    check (drench::parameterIndexForId ("tone.focusEnabled") == 129, "tone.focusEnabled appends at index 129");
    check (drench::parameterIndexForId ("glueComp.focusHigh") == 155, "glueComp.focusHigh appends at index 155");
    checkClose ((double) processor.getParameterValueForUI ("master.magnitude"), 100.0, 0.001, "master.magnitude defaults to 100");
    checkClose ((double) processor.getParameterValueForUI ("tapeDrive.target"), 0.0, 0.001, "tapeDrive.target defaults to 0");
    checkClose ((double) processor.getParameterValueForUI ("tone.target"), 0.0, 0.001, "tone.target defaults to 0");
    checkClose ((double) processor.getParameterValueForUI ("eq.target"), 0.0, 0.001, "eq.target defaults to 0");
    checkClose ((double) processor.getParameterValueForUI ("comp.target"), 0.0, 0.001, "comp.target defaults to 0");
    checkClose ((double) processor.getParameterValueForUI ("gate.target"), 0.0, 0.001, "gate.target defaults to 0");
    checkClose ((double) processor.getParameterValueForUI ("transient.target"), 0.0, 0.001, "transient.target defaults to 0");
    checkClose ((double) processor.getParameterValueForUI ("deEsser.target"), 0.0, 0.001, "deEsser.target defaults to 0");
    check ((bool) processor.getParameterValueForUI ("rider.enabled"), "rider.enabled defaults to true");
    checkClose ((double) processor.getParameterValueForUI ("rider.target"), -18.0, 0.001, "rider.target defaults to -18");
    checkClose ((double) processor.getParameterValueForUI ("rider.range"), 6.0, 0.001, "rider.range defaults to 6");
    checkClose ((double) processor.getParameterValueForUI ("rider.speed"), 300.0, 0.001, "rider.speed defaults to 300");
    checkClose ((double) processor.getParameterValueForUI ("rider.floor"), -50.0, 0.001, "rider.floor defaults to -50");
    check ((bool) processor.getParameterValueForUI ("rider.useSc") == false, "rider.useSc defaults to false");
    check ((bool) processor.getParameterValueForUI ("spacer.enabled"), "spacer.enabled defaults to true");
    checkClose ((double) processor.getParameterValueForUI ("spacer.amount"), 50.0, 0.001, "spacer.amount defaults to 50");
    checkClose ((double) processor.getParameterValueForUI ("spacer.range"), 12.0, 0.001, "spacer.range defaults to 12");
    checkClose ((double) processor.getParameterValueForUI ("spacer.attack"), 5.0, 0.001, "spacer.attack defaults to 5");
    checkClose ((double) processor.getParameterValueForUI ("spacer.release"), 120.0, 0.001, "spacer.release defaults to 120");
    check ((bool) processor.getParameterValueForUI ("multiband.enabled"), "multiband.enabled defaults to true");
    checkClose ((double) processor.getParameterValueForUI ("multiband.x1"), 120.0, 0.001, "multiband.x1 defaults to 120");
    checkClose ((double) processor.getParameterValueForUI ("multiband.th1"), -20.0, 0.001, "multiband.th1 defaults to -20");
    checkClose ((double) processor.getParameterValueForUI ("multiband.ra1"), 2.0, 0.001, "multiband.ra1 defaults to 2");
    checkClose ((double) processor.getParameterValueForUI ("multiband.g1"), 0.0, 0.001, "multiband.g1 defaults to 0");
    check ((bool) processor.getParameterValueForUI ("resonance.enabled"), "resonance.enabled defaults to true");
    checkClose ((double) processor.getParameterValueForUI ("resonance.depth"), 40.0, 0.001, "resonance.depth defaults to 40");
    checkClose ((double) processor.getParameterValueForUI ("resonance.low"), 250.0, 0.001, "resonance.low defaults to 250");
    checkClose ((double) processor.getParameterValueForUI ("resonance.high"), 9000.0, 0.001, "resonance.high defaults to 9000");
    checkClose ((double) processor.getParameterValueForUI ("resonance.speed"), 80.0, 0.001, "resonance.speed defaults to 80");
    checkClose ((double) processor.getParameterValueForUI ("resonance.mix"), 100.0, 0.001, "resonance.mix defaults to 100");
    check ((bool) processor.getParameterValueForUI ("voice.enabled"), "voice.enabled defaults to true");
    checkClose ((double) processor.getParameterValueForUI ("voice.amount"), 50.0, 0.001, "voice.amount defaults to 50");
    checkClose ((double) processor.getParameterValueForUI ("voice.tone"), 0.0, 0.001, "voice.tone defaults to 0");
    checkClose ((double) processor.getParameterValueForUI ("voice.doubler"), 30.0, 0.001, "voice.doubler defaults to 30");
    checkClose ((double) processor.getParameterValueForUI ("voice.space"), 25.0, 0.001, "voice.space defaults to 25");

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
    checkClose ((double) processor.getParameterValueForUI ("input.gain"), 0.0, 0.0001, "input.gain default is 0 dB");
    check (processor.getParameterValueForUI ("eq.hpSlope").equals (12.0), "eq.hpSlope default is 12 dB/oct");
    check (processor.getParameterValueForUI ("comp.detect").toString() == "PEAK", "comp.detect default is PEAK");
    checkClose ((double) processor.getParameterValueForUI ("deEsser.freq"), 6500.0, 0.01, "deEsser.freq default is 6500 Hz");

    processor.setParameterFromUI ("tone.slope", juce::var (36.0));
    check (slope != nullptr && slope->getIndex() == 2, "tone.slope maps raw 36 to index 2");
    check (processor.getParameterValueForUI ("tone.slope").equals (36.0), "tone.slope round trips raw 36");

    processor.setParameterFromUI ("space.reverbType", juce::var ("SPRING"));
    const auto reverb = dynamic_cast<juce::AudioParameterChoice*> (processor.getValueTreeState().getParameter ("space.reverbType"));
    check (reverb != nullptr && reverb->getIndex() == 4, "space.reverbType maps SPRING to index 4");
    check (processor.getParameterValueForUI ("space.reverbType").toString() == "SPRING", "space.reverbType round trips SPRING");

    processor.setParameterFromUI ("tone.highCut", juce::var (12000.0));
    checkClose ((double) processor.getParameterValueForUI ("tone.highCut"), 12000.0, 0.01, "float parameter round trips");

    processor.setParameterFromUI ("eq.hpSlope", juce::var (36.0));
    check (processor.getParameterValueForUI ("eq.hpSlope").equals (36.0), "eq.hpSlope maps raw 36 dB/oct");
    processor.setParameterFromUI ("comp.detect", juce::var ("RMS"));
    check (processor.getParameterValueForUI ("comp.detect").toString() == "RMS", "comp.detect maps RMS");
    processor.setParameterFromUI ("input.polarity", juce::var (true));
    check ((bool) processor.getParameterValueForUI ("input.polarity"), "input.polarity bool round trips");

    AudyoRackAudioProcessor mapped;
    mapped.setParameterFromUI ("input.gain", juce::var (6.0));
    mapped.setParameterFromUI ("input.polarity", juce::var (true));
    mapped.setParameterFromUI ("input.pan", juce::var (-20.0));
    mapped.setParameterFromUI ("input.mono", juce::var (true));
    mapped.setParameterFromUI ("eq.hpOn", juce::var (true));
    mapped.setParameterFromUI ("eq.hpFreq", juce::var (120.0));
    mapped.setParameterFromUI ("eq.hpSlope", juce::var (36.0));
    mapped.setParameterFromUI ("eq.lsGain", juce::var (3.5));
    mapped.setParameterFromUI ("eq.b1Q", juce::var (2.0));
    mapped.setParameterFromUI ("eq.x18On", juce::var (true));
    mapped.setParameterFromUI ("eq.x18Freq", juce::var (4500.0));
    mapped.setParameterFromUI ("eq.x18Range", juce::var (-6.0));
    mapped.setParameterFromUI ("eq.x18Shape", juce::var ("NOTCH"));
    mapped.setParameterFromUI ("comp.thresh", juce::var (-24.0));
    mapped.setParameterFromUI ("comp.ratio", juce::var (8.0));
    mapped.setParameterFromUI ("comp.knee", juce::var (4.0));
    mapped.setParameterFromUI ("comp.detect", juce::var ("RMS"));
    mapped.setParameterFromUI ("comp.makeup", juce::var (2.0));
    mapped.setParameterFromUI ("gate.mode", juce::var ("NOISE"));
    mapped.setParameterFromUI ("gate.reduction", juce::var (82.0));
    mapped.setParameterFromUI ("gate.hold", juce::var (80.0));
    mapped.setParameterFromUI ("gate.range", juce::var (-40.0));
    mapped.setParameterFromUI ("transient.attack", juce::var (40.0));
    mapped.setParameterFromUI ("transient.sustain", juce::var (-30.0));
    mapped.setParameterFromUI ("deEsser.freq", juce::var (5000.0));
    mapped.setParameterFromUI ("deEsser.ratio", juce::var (6.0));
    mapped.setParameterFromUI ("master.magnitude", juce::var (35.0));
    mapped.setParameterFromUI ("tapeDrive.target", juce::var (-50.0));
    mapped.setParameterFromUI ("glueComp.target", juce::var (100.0));
    mapped.setParameterFromUI ("space.target", juce::var (-25.0));
    mapped.setParameterFromUI ("tone.target", juce::var (35.0));
    mapped.setParameterFromUI ("eq.target", juce::var (-25.0));
    mapped.setParameterFromUI ("comp.target", juce::var (45.0));
    mapped.setParameterFromUI ("gate.target", juce::var (-55.0));
    mapped.setParameterFromUI ("transient.target", juce::var (65.0));
    mapped.setParameterFromUI ("deEsser.target", juce::var (-75.0));

    juce::AudioBuffer<float> silent (2, 512);
    silent.clear();
    juce::MidiBuffer midi;
    mapped.prepareToPlay (48000.0, 512);
    mapped.processBlock (silent, midi);
    const auto mappedState = mapped.getEngine().getParameters();
    checkClose (mappedState.input.gainDb, 6.0, 0.001, "input.gain maps to engine state");
    check (mappedState.input.invert && mappedState.input.mono, "input booleans map to engine state");
    checkClose (mappedState.input.pan, -20.0, 0.001, "input.pan maps to engine state");
    check (mappedState.eq.hp.on && mappedState.eq.hp.slopeDbPerOct == 36, "eq.hp choice maps to engine state");
    checkClose (mappedState.eq.lowShelf.gainDb, 3.5, 0.001, "eq.lsGain maps to engine state");
    checkClose (mappedState.eq.bell1.q, 2.0, 0.001, "eq.b1Q maps to engine state");
    check (mappedState.eq.extra[17].shape == 3, "EQ shape maps to engine state");
    check (mappedState.eq.extra[17].band.on, "last EQ band maps to engine state");
    checkClose (mappedState.eq.extra[17].band.freq, 4500.0, 0.001, "last EQ band frequency maps");
    checkClose (mappedState.eq.extra[17].rangeDb, -6.0, 0.001, "last EQ band dynamic range maps");
    checkClose (mappedState.comp.thresholdDb, -24.0, 0.001, "comp.thresh maps to engine state");
    check (mappedState.comp.rmsDetect, "comp.detect RMS maps to engine state");
    checkClose (mappedState.comp.makeupDb, 2.0, 0.001, "comp.makeup maps to engine state");
    check (mappedState.gate.noiseReduction, "noise mode maps to engine");
    checkClose (mappedState.gate.reduction, 82.0, 0.001, "noise reduction maps to engine");
    checkClose (mappedState.gate.holdMs, 80.0, 0.001, "gate.hold maps to engine state");
    checkClose (mappedState.gate.rangeDb, -40.0, 0.001, "gate.range maps to engine state");
    checkClose (mappedState.transient.attack, 40.0, 0.001, "transient.attack maps to engine state");
    checkClose (mappedState.transient.sustain, -30.0, 0.001, "transient.sustain maps to engine state");
    checkClose (mappedState.deEsser.freqHz, 5000.0, 0.001, "deEsser.freq maps to engine state");
    checkClose (mappedState.deEsser.ratio, 6.0, 0.001, "deEsser.ratio maps to engine state");
    // Rider parameters are not set in this test
    checkClose (mappedState.magnitude, 35.0, 0.001, "master.magnitude maps to engine state");
    checkClose (mappedState.tapeDrive.target, -50.0, 0.001, "tapeDrive.target maps to engine state");
    checkClose (mappedState.glueComp.target, 100.0, 0.001, "glueComp.target maps to engine state");
    checkClose (mappedState.space.target, -25.0, 0.001, "space.target maps to engine state");
    checkClose (mappedState.tone.target, 35.0, 0.001, "tone.target maps to engine state");
    checkClose (mappedState.eq.target, -25.0, 0.001, "eq.target maps to engine state");
    checkClose (mappedState.comp.target, 45.0, 0.001, "comp.target maps to engine state");
    checkClose (mappedState.gate.target, -55.0, 0.001, "gate.target maps to engine state");
    checkClose (mappedState.transient.target, 65.0, 0.001, "transient.target maps to engine state");
    checkClose (mappedState.deEsser.target, -75.0, 0.001, "deEsser.target maps to engine state");
}

void testEngineBasics()
{
    constexpr double sr = 48000.0;
    constexpr int block = 4096;

    {
        AudyoRackAudioProcessor processor;
        processor.prepareToPlay (sr, 512);
        check (processor.getLatencySamples() == (int) (sr * 0.0015),
               "processor reports 1.5 ms lookahead latency to the host");
        processor.releaseResources();
    }

    // Pure bypass with every module disabled.
    {
        drench::DrenchEngine engine;
        engine.prepare (sr, block);
        engine.setOrder (drench::moduleIds());
        drench::DrenchParamState state;
        disableAll (state);
        engine.setParameters (state);

        const int latency = engine.getLatencySamples();
        check (latency == (int) (sr * 0.0015), "engine reports 1.5 ms limiter latency");
        auto input = makeSine (2, block, 440.0, sr, 0.4f);
        auto output = input;
        engine.process (output, makeTransport());
        check (isFinite (output), "disabled engine output is finite");
        check (std::abs (output.getSample (0, 2000) - input.getSample (0, 2000 - latency)) < 1e-6f,
               "disabled chain passes audio unchanged after reported latency");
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

        const int latency = engine.getLatencySamples();
        auto input = makeSine (2, block, 440.0, sr, 0.4f);
        auto output = input;
        engine.process (output, makeTransport());
        checkClose ((double) output.getSample (0, block - 1), (double) input.getSample (0, block - 1 - latency), 1e-6, "master bypass settles to dry");
    }

    // Master bypass stays aligned when the output limiter's lookahead is active.
    {
        drench::DrenchEngine engine;
        engine.prepare (sr, block);
        engine.setOrder ({ "output" });
        drench::DrenchParamState state;
        disableAll (state);
        state.masterBypass = true;
        state.output.enabled = true;
        state.output.trim = 0.0f;
        state.output.ceiling = -0.3f;
        state.output.softClip = false;
        state.output.masterMix = 100.0f;
        state.output.monoCheck = false;
        engine.setParameters (state);

        auto input = makeSine (2, block, 440.0, sr, 0.4f);
        auto output = input;
        engine.process (output, makeTransport());
        const int latency = engine.getLatencySamples();
        checkClose ((double) output.getSample (0, block - 1),
                    (double) input.getSample (0, block - 1 - latency), 1e-5,
                    "master bypass with active limiter matches delayed input");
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

    // Stereo imager matrix, independent of the legacy crossover.
    {
        drench::WidthModule imager;
        imager.prepare (sr, block);
        drench::WidthParams p;
        p.width = 100;
        auto audio = makeConstant (2, block, 0.4f, -0.2f);
        imager.process (audio, p);
        checkClose (audio.getSample (0, 0), 0.4, 1e-5, "imager unity left");
        checkClose (audio.getSample (1, 0), -0.2, 1e-5, "imager unity right");
        p.width = 0;
        audio = makeConstant (2, block, 0.4f, -0.2f);
        imager.process (audio, p);
        checkClose (audio.getSample (0, 0), 0.1, 1e-5, "imager mono left");
        checkClose (audio.getSample (1, 0), 0.1, 1e-5, "imager mono right");
        p.width = 100; p.gain = 6; p.rotation = 45;
        audio = makeConstant (2, block, 0.4f, 0.0f);
        imager.process (audio, p);
        check (std::abs (audio.getSample (0, 0)) < 1e-5f && audio.getSample (1, 0) > 0.79f,
               "imager rotation and gain");
        p.gain = 0; p.rotation = 0; p.msInput = true;
        audio = makeConstant (2, block, 0.4f, 0.2f);
        imager.process (audio, p);
        checkClose (audio.getSample (0, 0), 0.6 * std::sqrt (0.5), 1e-5, "imager M/S decode left");
        checkClose (audio.getSample (1, 0), 0.2 * std::sqrt (0.5), 1e-5, "imager M/S decode right");
        p.msInput = false; p.asymmetry = 100;
        audio = makeConstant (2, block, 0.4f, -0.2f);
        imager.process (audio, p);
        checkClose (audio.getSample (0, 0), 0.7, 1e-5, "imager asymmetry shifts side");
    }

    // Independent delay timing, routing and wet processing.
    {
        drench::DelayModule delay;
        delay.prepare (sr, block);
        drench::DelayParams p;
        p.timing = 2; p.ms = 10; p.rightMs = 20; p.routing = 2;
        p.feedback = 0; p.mix = 100;
        auto warm = makeConstant (2, 4096, 0, 0);
        delay.process (warm, p, makeTransport());
        auto impulse = makeConstant (2, 2048, 0, 0);
        impulse.setSample (0, 0, 0.5f); impulse.setSample (1, 0, 0.5f);
        delay.process (impulse, p, makeTransport());
        check (std::abs (impulse.getSample (0, 481)) > 0.45f, "dual delay left time");
        check (std::abs (impulse.getSample (1, 961)) > 0.45f, "dual delay right time");
        check (std::abs (impulse.getSample (1, 481)) < 0.01f, "dual delay independent channels");
        delay.reset(); p.routing = 1; p.feedback = 60;
        warm = makeConstant (2, 4096, 0, 0); delay.process (warm, p, makeTransport());
        impulse = makeConstant (2, 2048, 0, 0); impulse.setSample (0, 0, 0.5f);
        delay.process (impulse, p, makeTransport());
        check (std::abs (impulse.getSample (0, 481)) > 0.2f &&
               std::abs (impulse.getSample (1, 962)) > 0.1f, "ping pong alternates repeats");
        check (isFinite (impulse), "delay output finite");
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
        state.glueComp.voxMode = false;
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
        glueState.glueComp.voxMode = false;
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
        panState.autoPan.wave = 1;
        panState.autoPan.rateBeats = 8.0f;
        panState.autoPan.smooth = 100.0f;
        pan.setParameters (panState);
        auto panRight = makeConstant (2, block, 0.5f, 0.5f);
        pan.process (panRight, makeTransport (2.0));
        check (rms (panRight, 1, 1500, 2000) > rms (panRight, 0, 1500, 2000) * 2.0f,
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
        check (rms (onBeat, 0, 150, 350) < 0.25f, "pump smoothly ducks near beat phase zero");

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

void testSuiteModules()
{
    constexpr double sr = 48000.0;
    constexpr int block = 8192;

    // Input stage: gain, pan, mono sum, polarity and mono-buffer safety.
    {
        drench::DrenchEngine engine;
        engine.prepare (sr, block);
        engine.setOrder ({ "input" });
        drench::DrenchParamState state;
        disableAll (state);
        state.input.enabled = true;
        state.input.gainDb = 6.0f;
        engine.setParameters (state);

        auto output = makeSine (2, block, 440.0, sr, 0.25f);
        const auto before = output;
        engine.process (output, makeTransport());
        const double inRms = rms (before, 0, block / 2, block);
        const double outRms = rms (output, 0, block / 2, block);
        check (isFinite (output), "input stage output is finite");
        checkClose (outRms / inRms, 2.0, 0.03, "input +6 dB doubles level");

        state.input.gainDb = 0.0f;
        state.input.pan = 100.0f;
        engine.setParameters (state);
        auto panned = makeSine (2, block, 440.0, sr, 0.25f);
        engine.process (panned, makeTransport());
        check (rms (panned, 0, block / 2, block) < rms (panned, 1, block / 2, block) * 0.05,
               "input full-right pan removes left channel");
        checkClose (rms (panned, 1, block / 2, block) / (0.25 / std::sqrt (2.0)), std::sqrt (2.0), 0.05,
                    "input equal-power pan is unity at centre and sqrt(2) at hard right");

        state.input.pan = 0.0f;
        state.input.mono = true;
        engine.setParameters (state);
        auto monoSum = makeConstant (2, block, 0.5f, -0.5f);
        engine.process (monoSum, makeTransport());
        check (rms (monoSum, 0, block / 2, block) < 1e-4f, "input mono sum cancels opposite channels");

        state.input.mono = false;
        state.input.invert = true;
        engine.setParameters (state);
        auto polarity = makeConstant (2, block, 0.25f, 0.25f);
        engine.process (polarity, makeTransport());
        checkClose ((double) polarity.getSample (0, block - 1), -0.25, 0.002, "input polarity inverts phase");

        state.input.invert = false;
        state.input.gainDb = 6.0f;
        engine.setParameters (state);
        auto monoBuffer = makeSine (1, block, 440.0, sr, 0.25f);
        engine.process (monoBuffer, makeTransport());
        check (isFinite (monoBuffer), "input stage mono buffer is finite");
        checkClose (rms (monoBuffer, 0, block / 2, block) / (0.25 / std::sqrt (2.0)), 2.0, 0.03,
                    "input stage works on a mono buffer");
    }

    // EQ: low shelf boost, high-pass attenuation, 48 dB/oct slope, output gain.
    {
        drench::DrenchEngine engine;
        engine.prepare (sr, block);
        engine.setOrder ({ "eq" });
        drench::DrenchParamState state;
        disableAll (state);
        state.eq.enabled = true;
        state.eq.lowShelf.on = true;
        state.eq.lowShelf.freq = 200.0f;
        state.eq.lowShelf.gainDb = 12.0f;
        state.eq.lowShelf.q = 0.71f;
        engine.setParameters (state);

        auto low = makeSine (2, block, 50.0, sr, 0.2f);
        engine.process (low, makeTransport());
        const double lowRms = rms (low, 0, block / 2, block);
        check (isFinite (low), "EQ output is finite");
        check (lowRms > (0.2 / std::sqrt (2.0)) * 2.8, "EQ low shelf boosts 50 Hz by roughly 12 dB");
        check (lowRms < (0.2 / std::sqrt (2.0)) * 5.0, "EQ low shelf boost stays near +12 dB");

        drench::DrenchEngine hp;
        hp.prepare (sr, block);
        hp.setOrder ({ "eq" });
        drench::DrenchParamState hpState;
        disableAll (hpState);
        hpState.eq.enabled = true;
        hpState.eq.hp.on = true;
        hpState.eq.hp.freq = 1000.0f;
        hpState.eq.hp.slopeDbPerOct = 12;
        hp.setParameters (hpState);
        auto hpOut = makeSine (2, block, 100.0, sr, 0.5f);
        hp.process (hpOut, makeTransport());
        const double hpRms = rms (hpOut, 0, block / 2, block);
        check (isFinite (hpOut), "EQ high-pass output is finite");
        check (hpRms < (0.5 / std::sqrt (2.0)) * 0.1, "EQ 12 dB/oct high-pass attenuates 100 Hz");

        drench::DrenchEngine steep;
        steep.prepare (sr, block);
        steep.setOrder ({ "eq" });
        drench::DrenchParamState steepState;
        disableAll (steepState);
        steepState.eq.enabled = true;
        steepState.eq.hp.on = true;
        steepState.eq.hp.freq = 1000.0f;
        steepState.eq.hp.slopeDbPerOct = 48;
        steep.setParameters (steepState);
        auto steepOut = makeSine (2, block, 100.0, sr, 0.5f);
        steep.process (steepOut, makeTransport());
        const double steepRms = rms (steepOut, 0, block / 2, block);
        check (isFinite (steepOut), "EQ 48 dB/oct high-pass output is finite");
        check (steepRms < hpRms * 0.1, "EQ 48 dB/oct slope attenuates more than 12 dB/oct");

        drench::DrenchEngine gain;
        gain.prepare (sr, block);
        gain.setOrder ({ "eq" });
        drench::DrenchParamState gainState;
        disableAll (gainState);
        gainState.eq.enabled = true;
        gainState.eq.outGainDb = 6.0f;
        gain.setParameters (gainState);
        auto gainOut = makeSine (2, block, 440.0, sr, 0.25f);
        gain.process (gainOut, makeTransport());
        checkClose (rms (gainOut, 0, block / 2, block) / (0.25 / std::sqrt (2.0)), 2.0, 0.03,
                    "EQ output gain applies +6 dB");

        auto monoEq = makeSine (1, block, 440.0, sr, 0.25f);
        engine.process (monoEq, makeTransport());
        check (isFinite (monoEq), "EQ processes a mono buffer");
    }

    // Additional EQ bells and their independent dynamics.
    {
        auto renderBand = [&] (float gain, float range)
        {
            drench::DrenchEngine engine;
            engine.prepare (sr, block);
            engine.setOrder ({ "eq" });
            drench::DrenchParamState state;
            disableAll (state);
            state.eq.enabled = true;
            auto& band = state.eq.extra[17];
            band.band.on = true;
            band.band.freq = 1000.0f;
            band.band.gainDb = gain;
            band.band.q = 1.0f;
            band.rangeDb = range;
            band.thresholdDb = -40.0f;
            engine.setParameters (state);
            auto audio = makeSine (2, block, 1000.0, sr, 0.25f);
            for (int n = 0; n < 40; ++n)
            {
                audio = makeSine (2, block, 1000.0, sr, 0.25f);
                engine.process (audio, makeTransport());
            }
            return rms (audio, 0, block / 2, block);
        };
        const auto flat = renderBand (0, 0);
        const auto boost = renderBand (6, 0);
        const auto dynamic = renderBand (6, -6);
        check (boost > flat * 1.8f, "additional EQ band boosts its center");
        check (dynamic < boost * 0.8f, "dynamic EQ range changes the band gain");
        check (isFinite (makeSine (1, block, 1000.0, sr, dynamic)), "dynamic EQ remains finite");
    }

    // Shape selection changes the actual filter response.
    {
        auto response = [&] (int shape, double frequency)
        {
            drench::EqModule eq; eq.prepare (sr, 8192);
            drench::EqParams p;
            p.extra[0].band.on = true; p.extra[0].band.freq = 1000;
            p.extra[0].band.q = 0.707f; p.extra[0].shape = shape;
            auto x = makeSine (2, 8192, frequency, sr, 0.25f);
            eq.process (x, p);
            return rms (x, 0, 4096, 8192);
        };
        check (response (5, 100) < response (5, 5000) * 0.05f, "high pass shape rejects lows");
        check (response (6, 5000) < response (6, 100) * 0.06f, "low pass shape rejects highs");
        check (response (3, 1000) < response (3, 5000) * 0.02f, "notch shape rejects center");
        check (response (4, 100) < response (4, 1000) * 0.2f, "band pass shape rejects lows");
    }

    // Dynamic EQ must follow the same envelope at different host block sizes.
    {
        constexpr int count = 8192;
        juce::AudioBuffer<float> input (2, count), small (2, count), large (2, count);
        for (int i = 0; i < count; ++i)
            for (int ch = 0; ch < 2; ++ch)
                input.setSample (ch, i, (0.12f + 0.10f * std::sin (i * 0.003f))
                    * std::sin (i * 0.1309f + ch * 0.2f));
        drench::EqParams p;
        auto& band = p.extra[0];
        band.band.on = true; band.band.freq = 1000; band.band.q = 1.2f;
        band.band.gainDb = 5; band.rangeDb = -9; band.thresholdDb = -24;
        auto render = [&] (juce::AudioBuffer<float>& result, int chunk)
        {
            drench::EqModule eq;
            eq.prepare (sr, chunk);
            for (int offset = 0; offset < count; offset += chunk)
            {
                const int n = juce::jmin (chunk, count - offset);
                juce::AudioBuffer<float> part (2, n);
                for (int ch = 0; ch < 2; ++ch)
                    part.copyFrom (ch, 0, input, ch, offset, n);
                eq.process (part, p);
                for (int ch = 0; ch < 2; ++ch)
                    result.copyFrom (ch, offset, part, ch, 0, n);
            }
        };
        render (small, 64); render (large, 511);
        small.applyGain (0.5f);
        large.applyGain (-0.5f);
        small.addFrom (0, 0, large, 0, 0, count);
        small.addFrom (1, 0, large, 1, 0, count);
        check (small.getMagnitude (0, 0, count) < 1.0e-5f
            && small.getMagnitude (1, 0, count) < 1.0e-5f,
            "dynamic EQ is independent of host block size");
    }

    // Compressor: peak detection, ratio/knee, parallel mix, makeup and RMS mode.
    {
        drench::DrenchEngine engine;
        engine.prepare (sr, block);
        engine.setOrder ({ "comp" });
        drench::DrenchParamState state;
        disableAll (state);
        state.comp.enabled = true;
        state.comp.thresholdDb = -30.0f;
        state.comp.ratio = 10.0f;
        state.comp.attackMs = 1.0f;
        state.comp.releaseMs = 20.0f;
        state.comp.kneeDb = 0.0f;
        state.comp.scHpfHz = 20.0f;
        state.comp.mixPct = 100.0f;
        state.comp.rmsDetect = false;
        state.comp.makeupDb = 0.0f;
        engine.setParameters (state);

        auto hot = makeSine (2, block, 440.0, sr, 0.5f);
        const auto hotInput = hot;
        engine.process (hot, makeTransport());
        const double hotInRms = rms (hotInput, 0, block / 2, block);
        const double hotOutRms = rms (hot, 0, block / 2, block);
        check (isFinite (hot), "compressor output is finite");
        check (hotOutRms < hotInRms * 0.2, "compressor reduces a hot sine with zero makeup");

        state.comp.mixPct = 0.0f;
        engine.setParameters (state);
        auto parallel = makeSine (2, block, 440.0, sr, 0.5f);
        engine.process (parallel, makeTransport());
        checkClose (rms (parallel, 0, block / 2, block), hotInRms, 0.01, "compressor mix 0 is dry");

        state.comp.mixPct = 100.0f;
        state.comp.thresholdDb = 0.0f;
        state.comp.makeupDb = 6.0f;
        engine.setParameters (state);
        auto makeup = makeSine (2, block, 440.0, sr, 0.1f);
        engine.process (makeup, makeTransport());
        checkClose (rms (makeup, 0, block / 2, block) / (0.1 / std::sqrt (2.0)), 2.0, 0.04,
                    "compressor makeup applies below threshold");

        state.comp.thresholdDb = -30.0f;
        state.comp.makeupDb = 0.0f;
        state.comp.rmsDetect = true;
        engine.setParameters (state);
        auto rmsMode = makeSine (2, block, 440.0, sr, 0.5f);
        engine.process (rmsMode, makeTransport());
        check (isFinite (rmsMode), "compressor RMS mode is finite");
        check (rms (rmsMode, 0, block / 2, block) < hotInRms * 0.5, "compressor RMS mode still compresses");

        auto monoComp = makeSine (1, block, 440.0, sr, 0.5f);
        engine.process (monoComp, makeTransport());
        check (isFinite (monoComp), "compressor processes a mono buffer");
        check (rms (monoComp, 0, block / 2, block) < hotInRms * 0.5, "compressor compresses a mono buffer once");
    }

    // FET-style mode responds to input drive, ratio selection and parallel mix.
    {
        auto renderFet = [&] (int model, int ratio, float drive, float mix)
        {
            drench::DrenchEngine engine;
            engine.prepare (sr, block);
            engine.setOrder ({ "comp" });
            drench::DrenchParamState state;
            disableAll (state);
            state.comp.enabled = true;
            state.comp.model = model;
            state.comp.ratioMode = ratio;
            state.comp.inputDb = drive;
            state.comp.attackMs = 0.1f;
            state.comp.releaseMs = 20.0f;
            state.comp.mixPct = mix;
            engine.setParameters (state);
            auto audio = makeSine (2, block, 440.0, sr, 0.3f);
            for (int n = 0; n < 12; ++n)
            {
                audio = makeSine (2, block, 440.0, sr, 0.3f);
                engine.process (audio, makeTransport());
            }
            return rms (audio, 0, block / 2, block);
        };
        const auto low = renderFet (1, 0, 0.0f, 100.0f);
        const auto high = renderFet (1, 3, 12.0f, 100.0f);
        const auto dry = renderFet (1, 3, 12.0f, 0.0f);
        check (std::isfinite (low) && std::isfinite (high), "FET modes produce finite audio");
        check (std::abs (low - high) > 0.001f, "FET drive and ratio change the output");
        check (dry > high, "FET parallel mix preserves the dry signal");
    }

    // Gate: closed on quiet input, open on loud input, mono-safe.
    {
        drench::DrenchEngine engine;
        engine.prepare (sr, block);
        engine.setOrder ({ "gate" });
        drench::DrenchParamState state;
        disableAll (state);
        state.gate.enabled = true;
        state.gate.thresholdDb = -40.0f;
        state.gate.rangeDb = -60.0f;
        state.gate.attackMs = 0.5f;
        state.gate.holdMs = 0.0f;
        state.gate.releaseMs = 10.0f;
        state.gate.scHpfHz = 20.0f;
        engine.setParameters (state);

        auto quiet = makeConstant (2, block, 0.003f, -0.003f);
        engine.process (quiet, makeTransport());
        check (isFinite (quiet), "gate output is finite");
        check (rms (quiet, 0, block / 2, block) < 0.003f * 0.01f, "gate closes on quiet input");

        auto loud = makeConstant (2, block, 0.5f, -0.5f);
        engine.process (loud, makeTransport());
        checkClose (rms (loud, 0, block / 2, block), 0.5, 0.02, "gate opens on loud input");

        auto monoGate = makeConstant (1, block, 0.5f, 0.0f);
        engine.process (monoGate, makeTransport());
        check (isFinite (monoGate), "gate processes a mono buffer");
        checkClose (rms (monoGate, 0, block / 2, block), 0.5, 0.02, "gate mono buffer opens");
    }

    // Transient shaper: attack lifts an onset, sustain lifts a decay tail.
    {
        drench::DrenchEngine engine;
        engine.prepare (sr, block);
        engine.setOrder ({ "transient" });
        drench::DrenchParamState state;
        disableAll (state);
        state.transient.enabled = true;
        state.transient.attack = 100.0f;
        state.transient.sustain = 0.0f;
        engine.setParameters (state);

        auto onset = makeConstant (2, block, 0.2f, 0.2f);
        engine.process (onset, makeTransport());
        float maxOnset = 0.0f;
        for (int i = 0; i < 1000; ++i)
            maxOnset = juce::jmax (maxOnset, std::abs (onset.getSample (0, i)));
        check (isFinite (onset), "transient attack output is finite");
        check (maxOnset > 0.25f, "transient attack lifts an onset above input");

        state.transient.attack = 0.0f;
        state.transient.sustain = 100.0f;
        engine.setParameters (state);
        auto tail = makeConstant (2, block, 0.5f, 0.5f);
        for (int i = 2000; i < block; ++i)
        {
            tail.setSample (0, i, 0.05f);
            tail.setSample (1, i, 0.05f);
        }
        engine.process (tail, makeTransport());
        float maxTail = 0.0f;
        for (int i = 2500; i < 6000; ++i)
            maxTail = juce::jmax (maxTail, std::abs (tail.getSample (0, i)));
        check (maxTail > 0.075f, "transient sustain lifts a decay tail above input");

        state.transient.attack = 0.0f;
        state.transient.sustain = 0.0f;
        engine.setParameters (state);
        auto flat = makeConstant (2, block, 0.2f, 0.2f);
        engine.process (flat, makeTransport());
        checkClose (rms (flat, 0, block / 2, block), 0.2, 0.001, "transient at zero is transparent");

        auto monoTransient = makeConstant (1, block, 0.2f, 0.2f);
        engine.process (monoTransient, makeTransport());
        check (isFinite (monoTransient), "transient processes a mono buffer");
    }

    // De-esser: compresses the selected band, leaves other frequencies alone.
    {
        drench::DrenchEngine engine;
        engine.prepare (sr, block);
        engine.setOrder ({ "deEsser" });
        drench::DrenchParamState state;
        disableAll (state);
        state.deEsser.enabled = true;
        state.deEsser.thresholdDb = -30.0f;
        state.deEsser.freqHz = 6000.0f;
        state.deEsser.ratio = 8.0f;
        state.deEsser.attackMs = 0.5f;
        state.deEsser.releaseMs = 20.0f;
        state.deEsser.mixPct = 100.0f;
        engine.setParameters (state);

        auto sibilant = makeSine (2, block, 6000.0, sr, 0.5f);
        engine.process (sibilant, makeTransport());
        const double sibilantIn = 0.5 / std::sqrt (2.0);
        check (isFinite (sibilant), "de-esser output is finite");
        check (rms (sibilant, 0, block / 2, block) < sibilantIn * 0.4,
               "de-esser attenuates its target band");

        auto body = makeSine (2, block, 200.0, sr, 0.5f);
        engine.process (body, makeTransport());
        const double bodyRms = rms (body, 0, block / 2, block);
        checkClose (bodyRms / (0.5 / std::sqrt (2.0)), 1.0, 0.03, "de-esser leaves off-band audio unchanged");

        auto monoDeEsser = makeSine (1, block, 6000.0, sr, 0.5f);
        engine.process (monoDeEsser, makeTransport());
        check (isFinite (monoDeEsser), "de-esser processes a mono buffer");
        check (rms (monoDeEsser, 0, block / 2, block) < sibilantIn * 0.4,
               "de-esser attenuates a mono sibilant band");
    }

    // All six suite modules in a channel-strip chain stay finite.
    {
        drench::DrenchEngine engine;
        engine.prepare (sr, block);
        engine.setOrder ({ "input", "gate", "eq", "comp", "deEsser", "transient", "output" });
        drench::DrenchParamState state;
        state.input.enabled = true;
        state.input.gainDb = 3.0f;
        state.eq.enabled = true;
        state.eq.hp.on = true;
        state.eq.hp.freq = 80.0f;
        state.comp.enabled = true;
        state.comp.thresholdDb = -24.0f;
        state.comp.ratio = 4.0f;
        state.gate.enabled = true;
        state.gate.thresholdDb = -60.0f;
        state.transient.enabled = true;
        state.transient.attack = 30.0f;
        state.transient.sustain = 20.0f;
        state.deEsser.enabled = true;
        state.deEsser.freqHz = 6000.0f;
        state.output.enabled = true;
        state.output.ceiling = -0.3f;
        engine.setParameters (state);

        auto chain = makeSine (2, block, 440.0, sr, 0.4f);
        engine.process (chain, makeTransport());
        check (isFinite (chain), "full suite channel strip output is finite");
    }
}


void testMagnitudeAndTarget()
{
    constexpr double sr = 48000.0;
    const int latencySamples = (int) (sr * 0.0015);

    // Magnitude 0 should bring every scaled creative control back to neutral.
    struct MagnitudeCase
    {
        const char* id;
        std::function<void (drench::DrenchParamState&)> setup;
    };

    const std::vector<MagnitudeCase> cases {
        { "tone", [] (drench::DrenchParamState& s)
          { s.tone.enabled = true; s.tone.lowCut = 20.0f; s.tone.highCut = 20000.0f; s.tone.slope = 12; s.tone.tilt = 4.0f; } },
        { "movement", [] (drench::DrenchParamState& s)
          { s.movement.enabled = true; s.movement.mix = 80.0f; } },
        { "space", [] (drench::DrenchParamState& s)
          { s.space.enabled = true; s.space.mix = 85.0f; } },
        { "width", [] (drench::DrenchParamState& s)
          { s.width.enabled = true; s.width.width = 180.0f; s.width.monoMaker = 20.0f; s.width.msBal = 0.0f; s.width.pan = 0.0f; } },
        { "underwater", [] (drench::DrenchParamState& s)
          { s.underwater.enabled = true; s.underwater.depth = 90.0f; s.underwater.sweepBars = 0; s.underwater.resonance = 0.0f; s.underwater.drive = 0.0f; } },
        { "tapeDrive", [] (drench::DrenchParamState& s)
          { s.tapeDrive.enabled = true; s.tapeDrive.drive = 80.0f; s.tapeDrive.tone = 50.0f; s.tapeDrive.speed = 2; s.tapeDrive.trim = 0.0f; } },
        { "glueComp", [] (drench::DrenchParamState& s)
          { s.glueComp.enabled = true; s.glueComp.threshold = -30.0f; s.glueComp.ratio = 10.0f; s.glueComp.attack = 1.0f; s.glueComp.release = 20.0f; s.glueComp.makeup = 6.0f; } },
        { "pump", [] (drench::DrenchParamState& s)
          { s.pump.enabled = true; s.pump.depth = 90.0f; s.pump.mix = 100.0f; } },
        { "lofiDrift", [] (drench::DrenchParamState& s)
          { s.lofiDrift.enabled = true; s.lofiDrift.wobble = 60.0f; s.lofiDrift.noise = 50.0f; s.lofiDrift.bitCrush = 6.0f; s.lofiDrift.lowPass = 18000.0f; } },
        { "autoPan", [] (drench::DrenchParamState& s)
          { s.autoPan.enabled = true; s.autoPan.depth = 90.0f; } },
        { "input", [] (drench::DrenchParamState& s)
          { s.input.enabled = true; s.input.gainDb = 12.0f; } },
        { "eq", [] (drench::DrenchParamState& s)
          { s.eq.enabled = true; s.eq.outGainDb = 6.0f; s.eq.lowShelf.on = true; s.eq.lowShelf.gainDb = 4.0f;
            s.eq.bell1.on = true; s.eq.bell1.gainDb = 9.0f; s.eq.bell2.on = true; s.eq.bell2.gainDb = -3.0f;
            s.eq.highShelf.on = true; s.eq.highShelf.gainDb = 5.0f; } },
        { "comp", [] (drench::DrenchParamState& s)
          { s.comp.enabled = true; s.comp.thresholdDb = -30.0f; s.comp.ratio = 10.0f; s.comp.attackMs = 1.0f;
            s.comp.releaseMs = 20.0f; s.comp.kneeDb = 0.0f; s.comp.mixPct = 100.0f; s.comp.makeupDb = 6.0f; } },
        { "gate", [] (drench::DrenchParamState& s)
          { s.gate.enabled = true; s.gate.thresholdDb = -10.0f; s.gate.rangeDb = -60.0f; s.gate.attackMs = 0.5f;
            s.gate.holdMs = 50.0f; s.gate.releaseMs = 150.0f; } },
        { "transient", [] (drench::DrenchParamState& s)
          { s.transient.enabled = true; s.transient.attack = 50.0f; s.transient.sustain = -30.0f; } },
        { "deEsser", [] (drench::DrenchParamState& s)
          { s.deEsser.enabled = true; s.deEsser.thresholdDb = -30.0f; s.deEsser.freqHz = 6000.0f;
            s.deEsser.ratio = 8.0f; s.deEsser.attackMs = 1.0f; s.deEsser.releaseMs = 20.0f; s.deEsser.mixPct = 100.0f; } },
        { "rider", [] (drench::DrenchParamState& s)
          { s.rider.enabled = true; s.rider.targetDb = -18.0f; s.rider.rangeDb = 12.0f; s.rider.speedMs = 10.0f; } }
    };

    const auto setNeutral = [] (drench::DrenchParamState& s)
    {
        s.tone.tilt = 0.0f;
        s.movement.mix = 0.0f;
        s.space.mix = 0.0f;
        s.width.width = 100.0f;
        s.underwater.depth = 0.0f;
        s.tapeDrive.drive = 0.0f;
        s.glueComp.threshold = 0.0f;
        s.glueComp.makeup = 0.0f;
        s.pump.depth = 0.0f;
        s.lofiDrift.wobble = 0.0f;
        s.lofiDrift.noise = 0.0f;
        s.lofiDrift.bitCrush = 16.0f;
        s.autoPan.depth = 0.0f;
        s.input.gainDb = 0.0f;
        s.eq.outGainDb = 0.0f;
        s.eq.lowShelf.gainDb = 0.0f;
        s.eq.bell1.gainDb = 0.0f;
        s.eq.bell2.gainDb = 0.0f;
        s.eq.highShelf.gainDb = 0.0f;
        s.comp.thresholdDb = 0.0f;
        s.comp.ratio = 1.0f;
        s.comp.makeupDb = 0.0f;
        s.comp.mixPct = 0.0f;
        s.gate.thresholdDb = 0.0f;
        s.gate.rangeDb = 0.0f;
        s.transient.attack = 0.0f;
        s.transient.sustain = 0.0f;
        s.deEsser.thresholdDb = 0.0f;
        s.deEsser.ratio = 1.0f;
        s.deEsser.mixPct = 0.0f;
        s.rider.targetDb = -18.0f;
        s.rider.rangeDb = 0.0f;
        s.rider.speedMs = 300.0f;
        s.rider.floorDb = -50.0f;
    };

    constexpr int noiseSamples = 30000;
    constexpr int chunkSize = 1024;

    for (int channels : { 1, 2 })
    {
        for (const auto& item : cases)
        {
            drench::DrenchEngine engine;
            engine.prepare (sr, chunkSize);
            engine.setOrder ({ item.id });

            drench::DrenchParamState state;
            disableAll (state);
            state.magnitude = 0.0f;
            item.setup (state);
            engine.setParameters (state);

            auto input = makePinkNoise (channels, noiseSamples, 0.18f, 0x51a7);
            auto output = input;
            engine.process (output, makeTransport());
            check (isFinite (output), juce::String (item.id) + " magnitude 0 output is finite");

            drench::DrenchEngine referenceEngine;
            referenceEngine.prepare (sr, chunkSize);
            referenceEngine.setOrder ({ item.id });
            drench::DrenchParamState neutralState;
            disableAll (neutralState);
            neutralState.magnitude = 100.0f;
            item.setup (neutralState);
            setNeutral (neutralState);
            referenceEngine.setParameters (neutralState);

            auto reference = input;
            referenceEngine.process (reference, makeTransport());

            bool identicalToNeutral = true;
            for (int ch = 0; ch < channels; ++ch)
                for (int i = 0; i < noiseSamples; ++i)
                    if (output.getSample (ch, i) != reference.getSample (ch, i))
                        identicalToNeutral = false;

            check (identicalToNeutral,
                   juce::String (item.id) + " magnitude 0 matches neutral settings ("
                       + (channels == 1 ? "mono" : "stereo") + ")");
        }
    }

    // Magnitude 50 lands halfway between neutral and the full pump depth.
    for (int channels : { 1, 2 })
    {
        const auto runPump = [&] (float magnitude)
        {
            drench::DrenchEngine engine;
            engine.prepare (sr, 4096);
            engine.setOrder ({ "pump" });
            drench::DrenchParamState state;
            disableAll (state);
            state.pump.enabled = true;
            state.pump.depth = 80.0f;
            state.pump.rateBeats = 1.0f;
            state.pump.shape = 50.0f;
            state.pump.mix = 100.0f;
            state.magnitude = magnitude;
            engine.setParameters (state);

            auto output = makeConstant (channels, 4096, 0.5f, 0.5f);
            engine.process (output, makeTransport (0.5));
            return output.getSample (0, 2000);
        };

        const auto whole = runPump (100.0f);
        const auto half = runPump (50.0f);
        const auto none = runPump (0.0f);
        // Account for the sample-accurate beat phase and the pump gain smoothing.
        const auto coefficient = (float) std::exp (-1.0 / (0.003 * sr));
        float gain = 1.0f;
        for (int i = 0; i <= 2000 - (int) (sr * 0.0015); ++i)
        {
            const auto phase = 0.5f + (float) i * 120.0f / (60.0f * (float) sr);
            const auto duck = std::pow (phase, 0.4f + 0.5f * 2.6f);
            const auto target = 1.0f - 0.8f * (1.0f - duck);
            gain = target + coefficient * (gain - target);
        }
        const auto expectedWhole = 0.5f * gain;
        checkClose ((double) none, 0.5, 1.0e-5, "magnitude 0 pump is neutral");
        checkClose ((double) whole, expectedWhole, 1.0e-4, "magnitude 100 pump uses full depth");
        checkClose ((double) half, ((double) whole + (double) none) * 0.5, 1.0e-4,
                    "magnitude 50 lands halfway (mono/stereo)");
    }

    // Magnitude 100 + target 0 must be bit-identical to the legacy module path.
    for (int channels : { 1, 2 })
    {
        constexpr int block = 4096;
        drench::DrenchParamState state;
        disableAll (state);
        state.tapeDrive.enabled = true;
        state.tapeDrive.drive = 70.0f;
        state.tapeDrive.tone = 60.0f;
        state.tapeDrive.speed = 0;
        state.tapeDrive.trim = 0.0f;
        state.tapeDrive.target = 0.0f;
        state.magnitude = 100.0f;

        drench::DrenchEngine engine;
        engine.prepare (sr, block);
        engine.setOrder ({ "tapeDrive" });
        engine.setParameters (state);

        auto input = makePinkNoise (channels, block, 0.2f, 0x29a1);
        auto engineOutput = input;
        engine.process (engineOutput, makeTransport());

        drench::TapeDriveModule reference;
        reference.prepare (sr, block);
        auto referenceOutput = input;
        reference.process (referenceOutput, state.tapeDrive);

        bool identical = true;
        for (int ch = 0; ch < channels; ++ch)
            for (int i = latencySamples; i < block; ++i)
                if (engineOutput.getSample (ch, i) != referenceOutput.getSample (ch, i - latencySamples))
                    identical = false;

        check (identical, "magnitude 100 and target 0 are bit-identical to the old path");
    }

    // Positive target processes the transient region; negative target processes the tail.
    for (int channels : { 1, 2 })
    {
        constexpr int block = 8192;
        const auto runGlue = [&] (float target)
        {
            drench::DrenchParamState state;
            disableAll (state);
            state.glueComp.enabled = true;
        state.glueComp.voxMode = false;
            state.glueComp.threshold = -30.0f;
            state.glueComp.ratio = 10.0f;
            state.glueComp.attack = 1.0f;
            state.glueComp.release = 120.0f;
            state.glueComp.makeup = 0.0f;
            state.glueComp.target = target;
            state.magnitude = 100.0f;

            drench::DrenchEngine engine;
            engine.prepare (sr, block);
            engine.setOrder ({ "glueComp" });
            engine.setParameters (state);

            juce::AudioBuffer<float> input (channels, block);
            for (int i = 0; i < block; ++i)
            {
                const auto value = i < 2048 ? 1.0f : 0.3f;
                for (int ch = 0; ch < channels; ++ch)
                    input.setSample (ch, i, value);
            }

            engine.process (input, makeTransport());
            check (isFinite (input), "target glue output is finite");
            return input;
        };

        const auto transients = runGlue (100.0f);
        const auto sustain = runGlue (-100.0f);
        const auto neutral = runGlue (0.0f);

        const auto earlyTransients = rms (transients, 0, 400, 1200);
        const auto earlySustain = rms (sustain, 0, 400, 1200);
        const auto tailTransients = rms (transients, 0, 5000, 7000);
        const auto tailSustain = rms (sustain, 0, 5000, 7000);

        check (earlyTransients < earlySustain * 0.75f,
               "target +100 processes the transient region more than target -100");
        check (tailTransients > tailSustain * 2.0f,
               "target -100 processes the sustain region more than target +100");
        check (rms (neutral, 0, 5000, 7000) < 0.1f,
               "target 0 still compresses the full signal");
    }

    // Suite COMP uses the same target split: +100 transient, -100 sustain, 0 full signal.
    for (int channels : { 1, 2 })
    {
        constexpr int block = 8192;
        const auto runSuiteComp = [&] (float target)
        {
            drench::DrenchParamState state;
            disableAll (state);
            state.comp.enabled = true;
            state.comp.thresholdDb = -30.0f;
            state.comp.ratio = 10.0f;
            state.comp.attackMs = 1.0f;
            state.comp.releaseMs = 120.0f;
            state.comp.kneeDb = 0.0f;
            state.comp.scHpfHz = 20.0f;
            state.comp.mixPct = 100.0f;
            state.comp.rmsDetect = false;
            state.comp.makeupDb = 0.0f;
            state.comp.target = target;
            state.magnitude = 100.0f;

            drench::DrenchEngine engine;
            engine.prepare (sr, block);
            engine.setOrder ({ "comp" });
            engine.setParameters (state);

            juce::AudioBuffer<float> input (channels, block);
            for (int i = 0; i < block; ++i)
            {
                const auto value = i < 2048 ? 1.0f : 0.3f;
                for (int ch = 0; ch < channels; ++ch)
                    input.setSample (ch, i, value);
            }

            engine.process (input, makeTransport());
            check (isFinite (input), "target suite comp output is finite");
            return input;
        };

        const auto transients = runSuiteComp (100.0f);
        const auto sustain = runSuiteComp (-100.0f);
        const auto neutral = runSuiteComp (0.0f);

        check (rms (transients, 0, 400, 1200) < rms (sustain, 0, 400, 1200) * 0.75f,
               "comp target +100 processes the transient region more than target -100");
        check (rms (sustain, 0, 5000, 7000) < rms (transients, 0, 5000, 7000) * 0.75f,
               "comp target -100 processes the sustain region more than target +100");
        check (rms (neutral, 0, 5000, 7000) < 0.1f,
               "comp target 0 still compresses the full signal");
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
    first.setParameterFromUI ("input.polarity", juce::var (true));
    first.setParameterFromUI ("eq.lsGain", juce::var (3.5));
    first.setParameterFromUI ("comp.ratio", juce::var (8.0));
    first.setParameterFromUI ("comp.detect", juce::var ("RMS"));
    first.setParameterFromUI ("gate.hold", juce::var (80.0));
    first.setParameterFromUI ("transient.attack", juce::var (40.0));
    first.setParameterFromUI ("deEsser.freq", juce::var (5000.0));
    first.setParameterFromUI ("master.magnitude", juce::var (60.0));
    first.setParameterFromUI ("tapeDrive.target", juce::var (-40.0));
    first.setParameterFromUI ("glueComp.target", juce::var (75.0));
    first.setParameterFromUI ("space.target", juce::var (-100.0));
    first.setParameterFromUI ("tone.target", juce::var (35.0));
    first.setParameterFromUI ("eq.target", juce::var (-25.0));
    first.setParameterFromUI ("comp.target", juce::var (45.0));
    first.setParameterFromUI ("gate.target", juce::var (-55.0));
    first.setParameterFromUI ("transient.target", juce::var (65.0));
    first.setParameterFromUI ("deEsser.target", juce::var (-75.0));
    first.setUiStateJSON ("{\"order\":[\"input\",\"gate\",\"tone\",\"eq\",\"comp\",\"deEsser\",\"transient\",\"output\",\"space\"],"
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
    check ((bool) second.getParameterValueForUI ("input.polarity"), "state restores input.polarity");
    checkClose ((double) second.getParameterValueForUI ("eq.lsGain"), 3.5, 0.01, "state restores eq.lsGain");
    checkClose ((double) second.getParameterValueForUI ("comp.ratio"), 8.0, 0.01, "state restores comp.ratio");
    check (second.getParameterValueForUI ("comp.detect").toString() == "RMS", "state restores comp.detect");
    checkClose ((double) second.getParameterValueForUI ("gate.hold"), 80.0, 0.01, "state restores gate.hold");
    checkClose ((double) second.getParameterValueForUI ("transient.attack"), 40.0, 0.01, "state restores transient.attack");
    checkClose ((double) second.getParameterValueForUI ("deEsser.freq"), 5000.0, 0.01, "state restores deEsser.freq");
    checkClose ((double) second.getParameterValueForUI ("master.magnitude"), 60.0, 0.01, "state restores master.magnitude");
    checkClose ((double) second.getParameterValueForUI ("tapeDrive.target"), -40.0, 0.01, "state restores tapeDrive.target");
    checkClose ((double) second.getParameterValueForUI ("glueComp.target"), 75.0, 0.01, "state restores glueComp.target");
    checkClose ((double) second.getParameterValueForUI ("space.target"), -100.0, 0.01, "state restores space.target");
    checkClose ((double) second.getParameterValueForUI ("tone.target"), 35.0, 0.01, "state restores tone.target");
    checkClose ((double) second.getParameterValueForUI ("eq.target"), -25.0, 0.01, "state restores eq.target");
    checkClose ((double) second.getParameterValueForUI ("comp.target"), 45.0, 0.01, "state restores comp.target");
    checkClose ((double) second.getParameterValueForUI ("gate.target"), -55.0, 0.01, "state restores gate.target");
    checkClose ((double) second.getParameterValueForUI ("transient.target"), 65.0, 0.01, "state restores transient.target");
    checkClose ((double) second.getParameterValueForUI ("deEsser.target"), -75.0, 0.01, "state restores deEsser.target");

    const auto order = second.getEngine().getOrder();
    check (order.size() == 10 && order[0] == "input" && order[1] == "gate" && order[2] == "tone"
           && order[3] == "eq" && order[4] == "comp" && order[5] == "deEsser"
           && order[6] == "transient" && order[7] == "output" && order[8] == "delay" && order[9] == "reverb",
           "state restores suite chain order and migrates space");

    const auto ui = second.getUiStateVar();
    auto* object = ui.getDynamicObject();
    check (object != nullptr && (int) object->getProperty ("presetIndex") == 2, "state restores UI preset index");
    check (object != nullptr && object->getProperty ("activeSlot").toString() == "B", "state restores active snapshot slot");
    check (object != nullptr && object->getProperty ("userPresets").size() == 1, "state restores user presets");

    AudyoRackAudioProcessor presetLoad;
    const auto initialOrder = presetLoad.getEngine().getOrder();
    check (initialOrder.size() == 1 && initialOrder[0] == "tone", "fresh rack contains only the filter");
    presetLoad.setUiStateJSON ("{\"order\":[\"tone\",\"delay\",\"reverb\"],\"solo\":\"delay\"}");
    const auto soloOrder = presetLoad.getEngine().getOrder();
    check (soloOrder.size() == 1 && soloOrder[0] == "delay", "solo changes the audio chain");
    presetLoad.setUiStateJSON ("{\"order\":[\"tone\",\"delay\",\"reverb\"],\"solo\":null}");
    check (presetLoad.getEngine().getOrder().size() == 3, "clearing solo restores the chain");
    presetLoad.setUiStateJSON ("{\"order\":[]}");
    check (presetLoad.getEngine().getOrder().isEmpty(), "an empty rack bypasses all modules");
    presetLoad.setParameterFromUI ("master.magnitude", juce::var (40.0));
    checkClose ((double) presetLoad.getParameterValueForUI ("master.magnitude"), 40.0, 0.01, "magnitude can be dialed down");
    presetLoad.setUiStateJSON ("{\"reason\":\"presetApply\",\"order\":[\"tone\"],"
                               "\"bpm\":120,\"presetIndex\":1,\"activeSlot\":\"A\","
                               "\"snapshots\":{\"A\":null,\"B\":null},\"userPresets\":[]}");
    checkClose ((double) presetLoad.getParameterValueForUI ("master.magnitude"), 100.0, 0.01,
                "loading a preset resets magnitude to 100");
}

} // namespace



void testLoudness()
{
    const double sr = 48000.0;
    {
        drench::dsp::LoudnessMeter m; m.prepare (sr, 512);
        auto tone = makeSine (2, (int) sr * 10, 1000.0, sr, (float) std::pow (10.0, -23.0 / 20.0));
        m.process (tone);
        checkClose (m.integratedLufs.load(), -23.0, 0.4, "integrated LUFS of -23 dBFS stereo 1 kHz");
        check (m.loudnessRange.load() < 0.5f, "steady tone has ~0 LU range");
    }
    {
        drench::dsp::LoudnessMeter m; m.prepare (sr, 512);
        auto quiet = makeSine (2, (int) sr * 10, 1000.0, sr, (float) std::pow (10.0, -30.0 / 20.0));
        auto loud = makeSine (2, (int) sr * 10, 1000.0, sr, (float) std::pow (10.0, -20.0 / 20.0));
        m.process (quiet); m.process (loud);
        checkClose (m.loudnessRange.load(), 10.0, 1.5, "LRA of -30/-20 alternation is ~10 LU");
    }
    {
        drench::dsp::LoudnessMeter m; m.prepare (sr, 512);
        juce::AudioBuffer<float> b (2, (int) sr);
        for (int i = 0; i < b.getNumSamples(); ++i)
            for (int ch = 0; ch < 2; ++ch)
                b.setSample (ch, i, (float) std::sin (juce::MathConstants<double>::halfPi * i + juce::MathConstants<double>::pi / 4.0));
        m.process (b);
        // samples are +/-0.707 (-3 dBFS), but the true peak is 0 dBTP
        checkClose (m.truePeakDb.load(), 0.0, 0.5, "true peak catches intersample peak");
    }
}

void testFilterAndLimiterEnvelopes()
{
    constexpr double sampleRate = 48000.0;
    for (const int slope : { 12, 24, 36 })
    {
        drench::ToneModule tone;
        tone.prepare (sampleRate, 4096);
        drench::ToneParams params;
        params.lowCut = 20.0f;
        params.highCut = 1000.0f;
        params.tilt = 0.0f;
        params.slope = slope;
        auto signal = makeSine (2, 48000, 1000.0, sampleRate, 0.5f);
        const auto inputRms = rms (signal, 0, 24000, 48000);
        tone.process (signal, params);
        const auto gainDb = 20.0 * std::log10 (rms (signal, 0, 24000, 48000) / inputRms);
        checkClose (gainDb, -3.0103, 0.05, "Butterworth cutoff at " + juce::String (slope) + " dB/oct");
    }

    auto renderLimiter = [] (float releaseMs)
    {
        drench::dsp::Limiter limiter;
        limiter.prepare (sampleRate, 4096);
        auto signal = makeConstant (2, 4096, 0.1f, 0.1f);
        signal.setSample (0, 1000, 2.0f);
        signal.setSample (1, 1000, 2.0f);
        limiter.process (signal, -1.0f, releaseMs);
        return signal;
    };
    {
        drench::OutputModule output;
        output.prepare (sampleRate, 4096);
        drench::OutputParams params;
        params.threshold = -12.0f;
        params.ceiling = -3.0f;
        params.softClip = false;
        auto signal = makeSine (2, 48000, 1000.0, sampleRate, std::pow (10.0f, -30.0f / 20.0f));
        auto dry = signal;
        output.process (signal, dry, params);
        const auto outputPeakDb = 20.0 * std::log10 (rms (signal, 0, 24000, 48000) * std::sqrt (2.0));
        checkClose (outputPeakDb, -21.0, 0.05, "limiter threshold adds ceiling minus threshold gain");
    }

    auto fast = renderLimiter (10.0f);
    auto slow = renderLimiter (500.0f);
    const auto ceiling = std::pow (10.0f, -1.0f / 20.0f);
    checkClose (fast.getSample (0, 1072), ceiling, 0.0001, "lookahead limits isolated peak");
    check (fast.getSample (0, 1036) < fast.getSample (0, 1000)
           && fast.getSample (0, 1036) > fast.getSample (0, 1071), "limiter ramps before the peak");
    check (fast.getSample (0, 2000) > slow.getSample (0, 2000), "release controls recovery speed");
}

void testPumpFilterAndExternalDetection()
{
    constexpr double sr = 48000.0;
    auto dry = makeSine (2, 4800, 8000.0, sr, 0.5f);
    auto filtered = dry;
    drench::PumpParams pump;
    pump.depth = 0.0f;
    pump.filterEnabled = true;
    pump.cutoffLow = pump.cutoffHigh = 500.0f;
    pump.filterAmount = 100.0f;
    drench::PumpModule filter;
    filter.prepare (sr, 512);
    filter.process (filtered, pump, makeTransport());
    check (rms (filtered, 0, 2400, 4800) < rms (dry, 0, 2400, 4800) * 0.1,
           "pump filter attenuates high frequencies");

    auto signal = makeSine (2, 4800, 6500.0, sr, 0.5f);
    juce::AudioBuffer<float> silence (2, 4800);
    silence.clear();
    auto gateClosed = signal, gateOpen = signal;
    drench::GateParams gateParams;
    gateParams.useSidechain = true;
    gateParams.thresholdDb = -25;
    gateParams.attackMs = 0.1f;
    gateParams.releaseMs = 1;
    gateParams.holdMs = 0;
    gateParams.scHpfHz = 20;
    drench::GateModule gate;
    gate.prepare (sr, 512);
    gate.process (gateClosed, gateParams, &silence);
    gate.reset();
    gate.process (gateOpen, gateParams, &signal);
    check (rms (gateClosed, 0, 2400, 4800) < rms (gateOpen, 0, 2400, 4800) * 0.02,
           "gate follows external sidechain");

    auto deDry = signal, deWet = signal;
    drench::DeEsserParams deParams;
    deParams.useSidechain = true;
    deParams.thresholdDb = -40;
    drench::DeEsserModule deEsser;
    deEsser.prepare (sr, 512);
    deEsser.process (deDry, deParams, &silence);
    deEsser.reset();
    deEsser.process (deWet, deParams, &signal);
    check (rms (deWet, 0, 2400, 4800) < rms (deDry, 0, 2400, 4800) * 0.7,
           "de-esser follows external sidechain");
}

void testVintageReverb()
{
    constexpr int n = 8192;
    constexpr double sr = 48000.0;
    drench::ReverbParams p;
    p.mix = 100; p.preDelay = 0; p.modDepth = 0;
    auto render = [&] (const drench::ReverbParams& settings)
    {
        drench::ReverbModule reverb;
        reverb.prepare (sr, n);
        juce::AudioBuffer<float> impulse (2, n);
        impulse.clear();
        impulse.setSample (0, 0, 1); impulse.setSample (1, 0, 1);
        // Warm the wet mix smoother without feeding the tank.
        juce::AudioBuffer<float> silence (2, n);
        silence.clear(); reverb.process (silence, settings);
        reverb.process (impulse, settings);
        return impulse;
    };
    const auto hall = render (p);
    check (isFinite (hall), "vintage hall impulse is finite");
    check (rms (hall, 0, 3000, n) > 1e-5, "vintage hall produces a tail");
    p.vMode = 2;
    const auto plate = render (p);
    double difference = 0;
    for (int i = 0; i < n; ++i)
        difference += std::abs (hall.getSample (0, i) - plate.getSample (0, i));
    check (difference > 0.1, "vintage modes have distinct responses");
    p.vMode = 21; p.vDecay = 70; p.size = 200; p.bassMult = 4; p.highMult = 1.5f;
    const auto longTail = render (p);
    check (isFinite (longTail), "maximum vintage decay and size are finite");
    p.highCut = 1000; p.lowCut = 1000;
    const auto filtered = render (p);
    check (isFinite (filtered), "vintage output filters are finite");
}

void testVocalDynamics()
{
    constexpr double sr = 48000.0;
    drench::GlueCompParams p;
    p.threshold = 0;
    p.gateDb = -80;
    p.outputDb = 0;
    drench::GlueCompModule module;
    module.prepare (sr, 512);
    auto dry = makeSine (2, 48000, 440, sr, 0.3f);
    auto unity = dry;
    module.process (unity, p);
    checkClose (rms (unity, 0, 24000, 48000), rms (dry, 0, 24000, 48000), 0.0001,
                "vocal dynamics at unity");
    module.reset();
    auto compressed = dry;
    p.threshold = -30;
    module.process (compressed, p);
    check (isFinite (compressed), "vocal compression stays finite");
    module.reset();
    auto gated = makeSine (2, 48000, 440, sr, 0.001f);
    auto ungated = gated;
    p.threshold = 0;
    p.gateDb = -30;
    module.process (gated, p);
    check (rms (gated, 0, 24000, 48000) < rms (ungated, 0, 24000, 48000) * 0.15f,
           "vocal gate reduces low-level audio");
    module.reset();
    auto limited = makeSine (2, 48000, 440, sr, 0.9f);
    p.gateDb = -80;
    p.outputDb = 12;
    module.process (limited, p);
    check (limited.getMagnitude (0, 0, limited.getNumSamples()) <= 1.0001f,
           "vocal output limiter bounds peaks");
}

void testBonusProcessors()
{
    constexpr double sr = 48000;
    constexpr int n = 8192;
    const auto dry = makeSine (2, n, 1000, sr, 0.25f);
    {
        drench::Meq5Module m; m.prepare (sr, n);
        drench::Meq5Params p; p.highBoost = 8; p.highFreq = 0;
        auto x = dry; m.process (x, p);
        check (isFinite (x) && rms (x, 0, n/2, n) > rms (dry, 0, n/2, n) * 1.2f, "MEQ mid boost changes signal");
    }
    {
        drench::Rs56Module m; m.prepare (sr, n);
        drench::Rs56Params p; p.ATrebleGain = p.BTrebleGain = 10;
        auto x = dry; m.process (x, p);
        check (isFinite (x) && rms (x, 0, n/2, n) > rms (dry, 0, n/2, n) * 1.5f, "RS56 treble changes signal");
    }
    {
        drench::ClaMixModule m; m.prepare (sr, n);
        drench::ClaMixParams p; p.input = 6; p.link = true;
        auto x = dry; m.process (x, p);
        check (isFinite (x) && m.meter (0) > -90, "mix bus outputs audio and meter data");
    }
    {
        drench::GodParticleModule m; m.prepare (sr, n);
        drench::GodParticleParams p; p.limitGain = 12;
        auto x = dry; m.process (x, p);
        check (isFinite (x) && x.getMagnitude (0, 0, n) <= 1.01f, "master limiter bounds output");
    }
    {
        drench::DrumButterModule m; m.prepare (sr, n);
        drench::DrumButterParams p;
        auto x = dry; m.process (x, p);
        check (isFinite (x), "drum processing remains finite");
        p.magnitude = 0; m.reset(); x = dry; m.process (x, p);
        checkClose (rms (x, 0, 0, n), rms (dry, 0, 0, n), 0.00001, "drum dry blend at zero");
    }
    {
        drench::WlmModule m; m.prepare (sr, n);
        drench::WlmParams p; auto x = dry;
        drench::TransportState t; m.process (x, p, t);
        check (m.momentary() > -80, "loudness meter receives audio");
        checkClose (rms (x, 0, 0, n), rms (dry, 0, 0, n), 0.00001, "loudness meter passes audio");
    }
    {
        drench::WavesTuneModule m; m.prepare (sr, n);
        drench::WavesTuneParams p; auto x = dry; m.process (x, p);
        check (isFinite (x) && rms (x, 0, n/2, n) > 0.01f, "pitch correction produces finite audio");
    }
}

void testRepeatedModules()
{
    AudyoRackAudioProcessor first;
    first.setUiStateJSON ("{\"order\":[\"input\",\"input~1\",\"comp\",\"comp~2\"]}");
    first.setParameterFromUI ("input.enabled", juce::var (true));
    first.setParameterFromUI ("input.gain", juce::var (6.0));
    first.setParameterFromUI ("input~1.enabled", juce::var (true));
    first.setParameterFromUI ("input~1.gain", juce::var (-3.0));
    first.setParameterFromUI ("comp~2.detect", juce::var ("RMS"));
    checkClose ((double) first.getParameterValueForUI ("input.gain"), 6.0, 0.01, "original instance unchanged");
    checkClose ((double) first.getParameterValueForUI ("input~1.gain"), -3.0, 0.01, "copy has independent gain");
    juce::MemoryBlock saved;
    first.getStateInformation (saved);
    AudyoRackAudioProcessor second;
    second.setStateInformation (saved.getData(), (int) saved.getSize());
    checkClose ((double) second.getParameterValueForUI ("input~1.gain"), -3.0, 0.01, "copy restored");
    check (second.getParameterValueForUI ("comp~2.detect").toString() == "RMS", "copy choice restored");
    check (second.getEngine().getOrder().contains ("input~1"), "copy order restored");
    second.prepareToPlay (48000.0, 512);
    juce::MidiBuffer midi;
    for (int i = 0; i < 12; ++i)
    {
        auto signal = makeSine (2, 512, 1000.0, 48000.0, 0.05f);
        second.processBlock (signal, midi);
        check (isFinite (signal), "repeated modules produce finite output");
    }
    second.releaseResources();

    AudyoRackAudioProcessor repeatedEq;
    repeatedEq.setUiStateJSON ("{\"order\":[\"eq~1\",\"eq~2\"]}");
    repeatedEq.setParameterFromUI ("eq~1.outGain", juce::var (3.0));
    repeatedEq.setParameterFromUI ("eq~2.outGain", juce::var (6.0));
    checkClose ((double) repeatedEq.getParameterValueForUI ("eq~1.outGain"), 3.0, 0.01,
                "first repeated EQ keeps its own setting");
    checkClose ((double) repeatedEq.getParameterValueForUI ("eq~2.outGain"), 6.0, 0.01,
                "second repeated EQ keeps its own setting");
    repeatedEq.prepareToPlay (48000.0, 512);
    auto tone = makeSine (2, 48000, 1000.0, 48000.0, 0.05f);
    const float dryRms = rms (tone, 0, 24000, 48000);
    juce::MidiBuffer repeatedMidi;
    repeatedEq.processBlock (tone, repeatedMidi);
    check (rms (tone, 0, 24000, 48000) / dryRms > 2.7f,
           "two repeated EQs both process the signal");
    repeatedEq.releaseResources();
}

void testNoiseReductionAndFocus()
{
    constexpr double sr = 48000.0;
    constexpr int block = 512;
    drench::GateModule gate;
    gate.prepare (sr, block);
    drench::GateParams p;
    p.noiseReduction = true;
    p.reduction = 0;
    auto dry = makeSine (2, block, 1000, sr, 0.3f);
    auto bypass = dry;
    gate.process (bypass, p);
    checkClose (rms (bypass, 0, 0, block), rms (dry, 0, 0, block), 0.000001,
                "zero noise reduction is transparent");

    gate.reset();
    p.reduction = 100;
    juce::Random random (12345);
    double inputPower = 0, outputPower = 0;
    for (int b = 0; b < 400; ++b)
    {
        juce::AudioBuffer<float> noise (2, block);
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < block; ++i)
            {
                float x = (random.nextFloat() * 2 - 1) * 0.02f;
                noise.setSample (ch, i, x);
                if (b >= 390) inputPower += x * x;
            }
        gate.process (noise, p);
        check (isFinite (noise), "noise reduction stays finite");
        if (b >= 390)
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < block; ++i)
                    outputPower += (double) noise.getSample (ch, i) * noise.getSample (ch, i);
    }
    check (outputPower < inputPower * 0.16, "stationary noise is attenuated");
    auto onset = makeSine (2, block, 1000, sr, 0.5f);
    gate.process (onset, p);
    check (rms (onset, 0, 128, block) > 0.15f, "new tonal signal passes noise reduction");

    auto focusedGain = [sr] (double frequency)
    {
        drench::DrenchEngine engine;
        engine.prepare (sr, block);
        engine.setOrder ({ "eq" });
        drench::DrenchParamState state;
        disableAll (state);
        state.eq.enabled = true;
        state.eq.outGainDb = 12;
        state.eq.focusEnabled = true;
        state.eq.focusLow = 600;
        state.eq.focusHigh = 2000;
        engine.setParameters (state);
        auto signal = makeSine (2, 48000, frequency, sr, 0.05f);
        const float before = rms (signal, 0, 24000, 48000);
        engine.process (signal, makeTransport());
        check (isFinite (signal), "focused EQ handles variable blocks");
        return rms (signal, 0, 24000, 48000) / before;
    };
    const auto low = focusedGain (40), mid = focusedGain (1100), high = focusedGain (16000);
    check (mid > low * 1.8f && mid > high * 1.8f, "focus limits EQ gain to selected band");
}

int main()
{
    testParameterManifest();
    testEngineBasics();
    testSuiteModules();
    testMagnitudeAndTarget();
    testStateRoundTrip();
    testBonusProcessors();
    testRepeatedModules();
    testVocalDynamics();
    testVintageReverb();
    testLoudness();
    testFilterAndLimiterEnvelopes();
    testPumpFilterAndExternalDetection();
    testNoiseReductionAndFocus();

    std::cout << (failures == 0 ? "ALL TESTS PASSED" : "SOME TESTS FAILED")
              << " (" << (checks - failures) << "/" << checks << " checks)" << std::endl;

    return failures == 0 ? 0 : 1;
}
