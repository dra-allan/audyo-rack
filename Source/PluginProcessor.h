#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "Rack/RackEngine.h"
#include "Rack/RackPresetManager.h"

namespace audyo
{

class AudyoRackAudioProcessor : public juce::AudioProcessor,
                                public juce::ChangeBroadcaster
{
public:
    AudyoRackAudioProcessor();
    ~AudyoRackAudioProcessor() override;

    // AudioProcessor
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Audyo Rack"; }

    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Rack specific
    RackEngine& getEngine() noexcept { return engine; }
    const RackEngine& getEngine() const noexcept { return engine; }

    RackPresetManager getPresetManager() const { return RackPresetManager (getPresetDirectory()); }
    juce::File getPresetDirectory() const;

    /** Saves the current rack to the shared preset folder. Returns an error message, empty on success. */
    juce::String savePreset (const juce::String& presetName);
    /** Loads a preset file into the rack and notifies listeners. Returns an error message, empty on success. */
    juce::String loadPresetFile (const juce::File& presetFile);
    /** Applies a rack value tree and notifies listeners. */
    bool restoreRackState (const juce::ValueTree& state);

private:
    RackEngine engine;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudyoRackAudioProcessor)
};

} // namespace audyo
