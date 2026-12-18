#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>
#include <functional>
#include <memory>
#include <optional>
#include <vector>
#include "Module.h"

namespace audyo
{

/**
 * The rack: an ordered chain of module slots.
 *
 * Structural edits (add / remove / move) happen on the message thread under a
 * short spin lock; the audio thread holds the same lock while running the chain.
 * Module instances are shared_ptr so a UI panel can keep referencing a module
 * while the engine is being restructured.
 */
class RackEngine
{
public:
    static constexpr int kMaxSlots = 8;

    using ModuleFactory = std::function<std::shared_ptr<Module> (const juce::String& typeId)>;

    struct SlotSnapshot
    {
        std::shared_ptr<Module> module;
        bool bypassed = false;
        float dryWet = 1.0f;
    };

    RackEngine();
    ~RackEngine();

    void prepare (double newSampleRate, int newMaxBlockSize);
    void reset();
    void releaseResources();

    /** Adds a module at insertIndex (-1 = end). Returns the slot index, or -1 if the rack is full. */
    int addModule (std::shared_ptr<Module> module, int insertIndex = -1, float initialDryWet = -1.0f);
    bool removeModule (int index);
    bool moveModule (int fromIndex, int toIndex);
    bool setBypassed (int index, bool shouldBeBypassed);
    bool setDryWet (int index, float newDryWet);
    void clear();

    int getNumSlots() const;
    std::optional<SlotSnapshot> getSlot (int index) const;
    std::shared_ptr<Module> getModule (int index) const;

    double getSampleRate() const noexcept { return sampleRate; }
    int getMaxBlockSize() const noexcept { return maxBlockSize; }

    void process (juce::AudioBuffer<float>& buffer, const ProcessContext& context) noexcept;

    juce::ValueTree createState() const;
    bool restoreState (const juce::ValueTree& state, const ModuleFactory& factory);

private:
    struct Slot
    {
        std::shared_ptr<Module> module;
        std::atomic<bool> bypassed { false };
        std::atomic<float> dryWet { 1.0f };
        juce::SmoothedValue<float> mixSmoother;
    };

    void processChunk (juce::AudioBuffer<float>& buffer, const ProcessContext& context) noexcept;

    mutable juce::SpinLock lock;
    std::vector<std::unique_ptr<Slot>> slots;
    double sampleRate = 44100.0;
    int maxBlockSize = 512;
    juce::AudioBuffer<float> dryBuffer;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RackEngine)
};

} // namespace audyo
