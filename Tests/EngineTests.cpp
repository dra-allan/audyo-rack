#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <iostream>
#include "../Source/PluginProcessor.h"
#include "../Source/Rack/ModuleRegistry.h"
#include "../Source/Rack/RackEngine.h"
#include "../Source/Rack/RackPresetManager.h"
#include "../Source/Modules/CutModule.h"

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

void checkClose (float actual, float expected, float tolerance, const juce::String& message)
{
    check (std::abs (actual - expected) <= tolerance,
           message + " (expected " + juce::String (expected, 4) + ", got " + juce::String (actual, 4) + ")");
}

juce::AudioBuffer<float> makeTestBuffer (int channels, int samples, float value)
{
    juce::AudioBuffer<float> buffer (channels, samples);
    for (int ch = 0; ch < channels; ++ch)
        for (int i = 0; i < samples; ++i)
            buffer.setSample (ch, i, value + 0.01f * (float) ch);
    return buffer;
}

juce::AudioBuffer<float> makeNoiseBuffer (int channels, int samples)
{
    juce::AudioBuffer<float> buffer (channels, samples);
    juce::Random random (0x5eed);
    for (int ch = 0; ch < channels; ++ch)
        for (int i = 0; i < samples; ++i)
            buffer.setSample (ch, i, random.nextFloat() * 2.0f - 1.0f);
    return buffer;
}

bool buffersEqual (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
{
    if (a.getNumChannels() != b.getNumChannels() || a.getNumSamples() != b.getNumSamples())
        return false;
    for (int ch = 0; ch < a.getNumChannels(); ++ch)
        for (int i = 0; i < a.getNumSamples(); ++i)
            if (a.getSample (ch, i) != b.getSample (ch, i))
                return false;
    return true;
}

juce::AudioBuffer<float> makeSineBuffer (int channels, int samples, double frequency, double sampleRate, float amplitude)
{
    juce::AudioBuffer<float> buffer (channels, samples);
    for (int ch = 0; ch < channels; ++ch)
        for (int i = 0; i < samples; ++i)
            buffer.setSample (ch, i,
                              amplitude * (float) std::sin (juce::MathConstants<double>::twoPi * frequency
                                                            * (double) i / sampleRate));
    return buffer;
}

float rmsOf (const juce::AudioBuffer<float>& buffer, int channel, int startSample, int endSample)
{
    const int start = juce::jmax (0, startSample);
    const int end = juce::jmin (buffer.getNumSamples(), endSample);
    if (end <= start)
        return 0.0f;

    double sum = 0.0;
    for (int i = start; i < end; ++i)
    {
        const double v = buffer.getSample (channel, i);
        sum += v * v;
    }
    return (float) std::sqrt (sum / (double) (end - start));
}

bool bufferIsFinite (const juce::AudioBuffer<float>& buffer)
{
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        for (int i = 0; i < buffer.getNumSamples(); ++i)
            if (! std::isfinite (buffer.getSample (ch, i)))
                return false;
    return true;
}

ProcessContext makeContext (double sampleRate = 48000.0)
{
    ProcessContext context;
    context.sampleRate = sampleRate;
    context.bpm = 120.0;
    return context;
}

//==============================================================================
/** A minimal test module: multiplies the buffer by its gain parameter. */
class TestGainModule : public Module
{
public:
    explicit TestGainModule (float gain = 2.0f, juce::String typeIdToUse = "test-gain")
        : typeId (std::move (typeIdToUse))
    {
        addParam ({ "gain", "Gain", 0.0f, 4.0f, gain, 0.0f, 0.0f, "x", {} });
    }

    juce::String getTypeId() const override { return typeId; }
    juce::String getDisplayName() const override { return "Test Gain"; }
    juce::String getDescription() const override { return "Test module"; }

    void prepare (double, int) override {}
    void reset() override {}

    void process (juce::AudioBuffer<float>& buffer, const ProcessContext&) override
    {
        buffer.applyGain (getParam (0).get());
    }

private:
    juce::String typeId;
};

std::shared_ptr<Module> makeTestGain (const juce::String& typeId)
{
    if (typeId == "test-gain")
        return std::make_shared<TestGainModule>();
    return nullptr;
}

//==============================================================================
void testEmptyRackPassesAudioThroughUntouched()
{
    RackEngine engine;
    engine.prepare (48000.0, 512);

    auto buffer = makeNoiseBuffer (2, 512);
    const auto original = buffer;

    engine.process (buffer, makeContext());

    check (buffersEqual (buffer, original), "empty rack must be bit-exact pass-through");
    check (engine.getNumSlots() == 0, "new engine has no slots");
}

void testAddRemoveReorderBypassAndMix()
{
    RackEngine engine;
    engine.prepare (48000.0, 512);

    auto gain2 = std::make_shared<TestGainModule> (2.0f);
    auto gain3 = std::make_shared<TestGainModule> (3.0f);

    check (engine.addModule (gain2) == 0, "first add goes to slot 0");
    check (engine.addModule (gain3) == 1, "second add goes to slot 1");
    check (engine.getNumSlots() == 2, "two slots after two adds");
    check (engine.getSlot (0).has_value() && engine.getSlot (0)->module == gain2, "slot 0 holds module 1");
    check (engine.getSlot (1).has_value() && engine.getSlot (1)->module == gain3, "slot 1 holds module 2");

    {
        auto buffer = makeTestBuffer (2, 512, 1.0f);
        engine.process (buffer, makeContext());
        checkClose (buffer.getSample (0, 0), 6.0f, 1.0e-4f, "chain 2x then 3x gives 6x");
        checkClose (buffer.getSample (1, 0), 6.06f, 1.0e-4f, "chain applies to both channels");
    }

    // Reorder: move slot 0 to slot 1.
    check (engine.moveModule (0, 1), "move module 0 -> 1 succeeds");
    check (engine.getSlot (0)->module == gain3, "after move slot 0 holds module 2");
    check (engine.getSlot (1)->module == gain2, "after move slot 1 holds module 1");
    check (! engine.moveModule (0, 5), "out of range move is rejected");
    check (! engine.moveModule (-1, 0), "negative move is rejected");

    // Leave a single 3x module (slot 0) to test dry/wet and bypass in isolation.
    check (engine.removeModule (1), "remove slot 1");
    check (engine.getNumSlots() == 1 && engine.getSlot (0)->module == gain3, "remaining slot holds the 3x module");

    // Dry/wet blend: wet = 3x, dry = 1x, mix 0.5 => 2x once the smoother settles.
    check (engine.setDryWet (0, 0.5f), "setDryWet succeeds");
    float last = 0.0f;
    for (int block = 0; block < 4; ++block)
    {
        auto buffer = makeTestBuffer (2, 512, 1.0f);
        engine.process (buffer, makeContext());
        last = buffer.getSample (0, 0);
    }
    checkClose (last, 2.0f, 0.02f, "50% dry/wet blends dry and wet");

    check (engine.setDryWet (0, 1.0f), "reset dry/wet to fully wet");
    check (engine.setBypassed (0, true), "bypass slot");
    float lastBypassed = 0.0f;
    for (int block = 0; block < 4; ++block)
    {
        auto buffer = makeTestBuffer (2, 512, 1.0f);
        engine.process (buffer, makeContext());
        lastBypassed = buffer.getSample (0, 0);
    }
    checkClose (lastBypassed, 1.0f, 0.02f, "bypassed module passes dry signal");

    check (engine.setBypassed (0, false), "unbypass slot");
    float lastUnbypassed = 0.0f;
    for (int block = 0; block < 4; ++block)
    {
        auto buffer = makeTestBuffer (2, 512, 1.0f);
        engine.process (buffer, makeContext());
        lastUnbypassed = buffer.getSample (0, 0);
    }
    checkClose (lastUnbypassed, 3.0f, 0.05f, "unbypassed module processes again");

    // Remove the last module.
    check (engine.removeModule (0), "remove slot 0");
    check (engine.getNumSlots() == 0, "rack is empty after removing the last module");
    check (! engine.removeModule (9), "removing missing slot fails");

    // Fill to capacity.
    for (int i = 0; i < RackEngine::kMaxSlots; ++i)
        check (engine.addModule (std::make_shared<TestGainModule> (1.0f)) == i, "fill slot " + juce::String (i));
    check (engine.getNumSlots() == RackEngine::kMaxSlots, "rack holds kMaxSlots modules");
    check (engine.addModule (std::make_shared<TestGainModule> (1.0f)) == -1, "adding beyond capacity is rejected");
    check (engine.getNumSlots() == RackEngine::kMaxSlots, "capacity rejection leaves rack unchanged");

    // Insert at index.
    engine.clear();
    check (engine.getNumSlots() == 0, "clear empties the rack");
    check (engine.addModule (gain2) == 0, "re-add module 1");
    check (engine.addModule (gain3, 0) == 0, "insert at index 0 shifts existing module");
    check (engine.getSlot (0)->module == gain3 && engine.getSlot (1)->module == gain2, "insert order is correct");
}

void testStateRoundTrip()
{
    RackEngine engine;
    engine.prepare (48000.0, 256);

    auto module = std::make_shared<TestGainModule> (1.5f);
    module->getParam (0).set (2.25f);
    engine.addModule (module, -1, 0.6f);
    engine.setBypassed (0, true);

    const auto state = engine.createState();
    check (state.hasType ("AUDYORACK"), "state root is AUDYORACK");
    check (state.getNumChildren() == 1, "state holds one slot");

    RackEngine restored;
    restored.prepare (44100.0, 128);
    check (restored.restoreState (state, makeTestGain), "restoreState succeeds");

    const auto slot = restored.getSlot (0);
    check (slot.has_value(), "restored slot exists");
    if (slot.has_value())
    {
        check (slot->module != nullptr && slot->module->getTypeId() == "test-gain", "restored module type");
        check (slot->bypassed, "restored bypass flag");
        checkClose (slot->dryWet, 0.6f, 1.0e-4f, "restored dry/wet");
        check (slot->module != nullptr && std::abs (slot->module->getParam (0).get() - 2.25f) < 1.0e-4f,
               "restored parameter value");
    }

    auto xml = state.createXml();
    check (xml != nullptr, "state serialises to XML");
    if (xml != nullptr)
    {
        RackEngine fromXml;
        fromXml.prepare (48000.0, 256);
        const auto parsed = juce::ValueTree::fromXml (*xml);
        check (fromXml.restoreState (parsed, makeTestGain), "restore from XML succeeds");
        check (fromXml.getNumSlots() == 1, "XML restore gives one slot");
    }

    // Unknown modules are skipped, bad roots are rejected.
    RackEngine unknown;
    unknown.prepare (48000.0, 256);
    check (! unknown.restoreState (juce::ValueTree ("NOT_A_RACK"), makeTestGain), "invalid root rejected");
    check (unknown.restoreState (state, [] (const juce::String&) { return std::shared_ptr<Module>(); }),
           "state with unknown module type restores as empty rack");
    check (unknown.getNumSlots() == 0, "unknown module type skipped");
}

void testPresetFiles()
{
    const auto tempDir = juce::File::getSpecialLocation (juce::File::tempDirectory)
                             .getChildFile ("audyo-rack-tests-" + juce::Uuid().toString());
    tempDir.createDirectory();

    RackPresetManager presets (tempDir);

    RackEngine engine;
    engine.prepare (48000.0, 256);
    auto module = std::make_shared<TestGainModule> (1.75f);
    engine.addModule (module, -1, 0.45f);
    const auto state = engine.createState();

    const auto emptyResult = presets.save ("   ", state);
    check (emptyResult.failed(), "empty preset name is rejected");

    const auto saveResult = presets.save ("Deep Sink", state);
    check (saveResult.wasOk(), "preset save succeeds: " + saveResult.getErrorMessage());

    const auto expectedFile = tempDir.getChildFile ("Deep Sink" + RackPresetManager::getFileExtension());
    check (expectedFile.existsAsFile(), "preset file exists with .audyorack extension");

    const auto files = presets.listPresets();
    check (files.size() == 1, "listPresets finds the saved preset");
    if (files.size() == 1)
        check (files[0] == expectedFile, "listed preset matches file");

    check (presets.save ("Alpha Rack", state).wasOk(), "second preset saves");
    const auto sorted = presets.listPresets();
    check (sorted.size() == 2, "two presets listed");
    if (sorted.size() == 2)
        check (sorted[0].getFileNameWithoutExtension() == "Alpha Rack", "presets sorted by name");

    juce::ValueTree loaded;
    const auto loadResult = presets.load (expectedFile, loaded);
    check (loadResult.wasOk(), "preset load succeeds: " + loadResult.getErrorMessage());
    check (loaded.hasType ("AUDYORACK"), "loaded tree is a rack");
    check (loaded.getProperty ("name").toString() == "Deep Sink", "preset stores its name");

    RackEngine restored;
    restored.prepare (48000.0, 256);
    check (restored.restoreState (loaded, makeTestGain), "loaded preset restores into engine");
    check (restored.getNumSlots() == 1, "loaded preset has one slot");
    if (const auto slot = restored.getSlot (0))
    {
        checkClose (slot->dryWet, 0.45f, 1.0e-4f, "loaded preset dry/wet");
        check (slot->module != nullptr && std::abs (slot->module->getParam (0).get() - 1.75f) < 1.0e-4f,
               "loaded preset parameter");
    }

    const auto missing = presets.load (tempDir.getChildFile ("nope.audyorack"), loaded);
    check (missing.failed(), "loading a missing preset fails cleanly");

    tempDir.deleteRecursively();
}

void testBuiltInCatalog()
{
    registerBuiltInModules (ModuleRegistry::getInstance());
    check (ModuleRegistry::getInstance().contains ("cut"), "catalog registers cut");
    auto created = ModuleRegistry::getInstance().create ("cut");
    check (created != nullptr && created->getTypeId() == "cut", "catalog creates cut");
}

void testCutModule()
{
    auto cut = std::make_shared<CutModule>();
    check (cut->getTypeId() == "cut", "cut type id");
    check (cut->getDisplayName() == "CUT", "cut display name");
    check (cut->getNumParameters() == 4, "cut has four parameters");
    check (cut->getParam (0).getSpec().choices.size() == 6, "cut has six filter modes");
    check (cut->createEditor() != nullptr, "cut builds a panel");
    cut->prepare (48000.0, 512);

    auto press = [&cut] (int mode, float cutoffHz, float resonance, float driveDb)
    {
        cut->getParam (0).set ((float) mode);
        cut->getParam (1).set (cutoffHz);
        cut->getParam (2).set (resonance);
        cut->getParam (3).set (driveDb);
        cut->reset();
    };

    const double sampleRate = 48000.0;
    const auto context = makeContext (sampleRate);

    // LP 12 at 100 Hz strongly attenuates a 1 kHz sine.
    press (0, 100.0f, 0.0f, 0.0f);
    auto buffer = makeSineBuffer (2, 24000, 1000.0, sampleRate, 0.5f);
    const float inputRms = rmsOf (buffer, 0, 12000, 24000);
    cut->process (buffer, context);
    check (bufferIsFinite (buffer), "cut output finite");
    const float lp12Rms = rmsOf (buffer, 0, 18000, 24000);
    check (lp12Rms < inputRms * 0.08f, "LP 12 dB at 100 Hz cuts 1 kHz");
    checkClose (rmsOf (buffer, 1, 18000, 24000), lp12Rms, 1.0e-4f, "LP cuts both channels equally");

    // LP 24 is steeper than LP 12.
    press (1, 100.0f, 0.0f, 0.0f);
    buffer = makeSineBuffer (2, 24000, 1000.0, sampleRate, 0.5f);
    cut->process (buffer, context);
    const float lp24Rms = rmsOf (buffer, 0, 18000, 24000);
    check (lp24Rms < lp12Rms * 0.5f, "LP 24 dB attenuates more than LP 12");

    // HP 12 at 100 Hz passes a 1 kHz sine.
    press (2, 100.0f, 0.0f, 0.0f);
    buffer = makeSineBuffer (2, 24000, 1000.0, sampleRate, 0.5f);
    cut->process (buffer, context);
    const float hp12Rms = rmsOf (buffer, 0, 18000, 24000);
    check (hp12Rms > inputRms * 0.9f, "HP 12 dB at 100 Hz passes 1 kHz");

    // HP 24 at 4 kHz rejects a 1 kHz sine.
    press (3, 4000.0f, 0.0f, 0.0f);
    buffer = makeSineBuffer (2, 24000, 1000.0, sampleRate, 0.5f);
    cut->process (buffer, context);
    check (rmsOf (buffer, 0, 18000, 24000) < inputRms * 0.2f, "HP 24 dB at 4 kHz cuts 1 kHz");

    // Band-pass at 1 kHz passes; moving it to 100 Hz rejects.
    press (4, 1000.0f, 0.5f, 0.0f);
    buffer = makeSineBuffer (2, 24000, 1000.0, sampleRate, 0.5f);
    cut->process (buffer, context);
    const float bpPassRms = rmsOf (buffer, 0, 18000, 24000);
    check (bpPassRms > inputRms * 0.5f, "BP 12 dB at 1 kHz passes 1 kHz");

    press (4, 100.0f, 0.5f, 0.0f);
    buffer = makeSineBuffer (2, 24000, 1000.0, sampleRate, 0.5f);
    cut->process (buffer, context);
    const float bpStopRms = rmsOf (buffer, 0, 18000, 24000);
    check (bpStopRms < bpPassRms * 0.2f, "BP 12 dB away from 1 kHz rejects it");

    press (5, 1000.0f, 0.5f, 0.0f);
    buffer = makeSineBuffer (2, 24000, 1000.0, sampleRate, 0.5f);
    cut->process (buffer, context);
    check (bufferIsFinite (buffer) && rmsOf (buffer, 0, 18000, 24000) > 0.01f, "BP 24 dB is stable");

    // 18 dB drive pushes a 0.5 sine close to full scale without blowing up.
    press (1, 20000.0f, 0.0f, 18.0f);
    buffer = makeSineBuffer (2, 24000, 1000.0, sampleRate, 0.5f);
    cut->process (buffer, context);
    float peak = 0.0f;
    for (int i = 0; i < buffer.getNumSamples(); ++i)
        peak = juce::jmax (peak, std::abs (buffer.getSample (0, i)));
    check (bufferIsFinite (buffer), "driven cut output finite");
    check (peak > 0.8f && peak < 1.1f, "drive 18 dB saturates a 0.5 sine toward full scale");

    // Mono buffers work.
    press (0, 8000.0f, 0.2f, 0.0f);
    auto mono = makeSineBuffer (1, 4800, 440.0, sampleRate, 0.25f);
    cut->process (mono, context);
    check (bufferIsFinite (mono) && rmsOf (mono, 0, 2400, 4800) > 0.05f, "cut handles mono buffers");
}

void testProcessorStateAndAudioPath()
{
    ModuleRegistry::getInstance().registerType (
        { "test-gain", "Test Gain", "Test module", [] { return std::make_shared<TestGainModule>(); } });

    AudyoRackAudioProcessor processor;
    processor.prepareToPlay (48000.0, 256);
    processor.getEngine().addModule (std::make_shared<TestGainModule> (2.0f));

    juce::AudioBuffer<float> buffer = makeTestBuffer (2, 256, 1.0f);
    juce::MidiBuffer midi;
    processor.processBlock (buffer, midi);
    checkClose (buffer.getSample (0, 0), 2.0f, 1.0e-4f, "processor runs modules in processBlock");

    juce::MemoryBlock stateData;
    processor.getStateInformation (stateData);
    check (stateData.getSize() > 0, "processor state is not empty");

    AudyoRackAudioProcessor restored;
    restored.prepareToPlay (48000.0, 256);
    restored.setStateInformation (stateData.getData(), (int) stateData.getSize());
    check (restored.getEngine().getNumSlots() == 1, "processor state restores a slot");

    juce::AudioBuffer<float> buffer2 = makeTestBuffer (2, 256, 1.0f);
    restored.processBlock (buffer2, midi);
    checkClose (buffer2.getSample (0, 0), 2.0f, 1.0e-4f, "restored processor processes audio");

    // Tail / metadata sanity.
    check (processor.getName() == "Audyo Rack", "plugin name is Audyo Rack");
    check (processor.getTailLengthSeconds() >= 0.0, "tail length is valid");
    check (! processor.acceptsMidi() && ! processor.producesMidi(), "rack is an audio-only effect");
}

} // namespace

int main (int, char**)
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    juce::Logger::setCurrentLogger (nullptr);

    testEmptyRackPassesAudioThroughUntouched();
    testAddRemoveReorderBypassAndMix();
    testStateRoundTrip();
    testPresetFiles();
    testBuiltInCatalog();
    testCutModule();
    testProcessorStateAndAudioPath();

    std::cout << (failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED")
              << " (" << (checks - failures) << "/" << checks << " checks)" << std::endl;

    return failures == 0 ? 0 : 1;
}
