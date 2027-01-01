#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <atomic>
#include <vector>
#include "Drench/DrenchEngine.h"
#include "Drench/DrenchParameters.h"

namespace audyo
{

class AudyoRackAudioProcessor : public juce::AudioProcessor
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

    const juce::String getName() const override { return "DRENCH Audyo Rack"; }

    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // DRENCH
    juce::AudioProcessorValueTreeState& getValueTreeState() noexcept { return apvts; }
    const juce::AudioProcessorValueTreeState& getValueTreeState() const noexcept { return apvts; }

    drench::DrenchEngine& getEngine() noexcept { return engine; }
    const drench::DrenchEngine& getEngine() const noexcept { return engine; }

    juce::String getUiStateJSON() const;
    void setUiStateJSON (const juce::String& json);
    juce::var getUiStateVar() const;

    /** Returns the UI-facing raw value (number, string or bool) for a parameter. */
    juce::var getParameterValueForUI (juce::StringRef id) const;

    /** Sets a parameter from a UI-facing raw value. */
    void setParameterFromUI (juce::StringRef id, const juce::var& value);
    void resetCopyBank (int bank);

    void enableVisuals (bool enabled) noexcept { visualsEnabled.store (enabled); engine.enableVisuals (enabled); }
    int readVisualSamples (float* destination, float* right, int capacity) noexcept
    {
        const auto r = visualRead.load (std::memory_order_relaxed);
        const auto w = visualWrite.load (std::memory_order_acquire);
        const int count = (int) juce::jmin ((uint32_t) capacity, w - r);
        for (int i = 0; i < count; ++i)
        {
            destination[i] = visualRing[(r + (uint32_t) i) & 8191u];
            right[i] = visualRingRight[(r + (uint32_t) i) & 8191u];
        }
        visualRead.store (r + (uint32_t) count, std::memory_order_release);
        return count;
    }

    double getHostBpm() const noexcept { return hostBpm.load(); }
    double getHostPpq() const noexcept { return hostPpq.load(); }
    bool isHostPlaying() const noexcept { return hostPlaying.load(); }

    static juce::String makeDefaultUiStateJSON();

private:
    drench::DrenchParamState buildParameterState (int bank = -1, int type = -1) const;
    std::array<std::unique_ptr<std::atomic<float>[]>, 24> copyValues;
    void resetCopyValues();
    void refreshParameterPointers();
    void migrateV1State (const juce::ValueTree& state);
    void applyOrderFromJSON (const juce::String& json);

    juce::AudioProcessorValueTreeState apvts;
    drench::DrenchEngine engine;
    std::vector<std::atomic<float>*> parameterPointers;
    mutable juce::CriticalSection uiStateLock;
    juce::String uiStateJSON;

    std::array<float, 8192> visualRing {}, visualRingRight {};
    std::atomic<uint32_t> visualRead { 0 }, visualWrite { 0 };
    std::atomic<bool> visualsEnabled { false };

    std::atomic<double> hostBpm { 120.0 };
    std::atomic<double> hostPpq { 0.0 };
    std::atomic<bool> hostPlaying { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudyoRackAudioProcessor)
};

} // namespace audyo
