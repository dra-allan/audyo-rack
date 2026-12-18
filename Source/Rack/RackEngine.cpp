#include "RackEngine.h"

namespace audyo
{

RackEngine::RackEngine()
{
    slots.reserve ((size_t) kMaxSlots);
    dryBuffer.setSize (2, maxBlockSize);
}

RackEngine::~RackEngine()
{
    clear();
}

void RackEngine::prepare (double newSampleRate, int newMaxBlockSize)
{
    const juce::SpinLock::ScopedLockType sl (lock);

    sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;
    maxBlockSize = juce::jmax (1, newMaxBlockSize);
    dryBuffer.setSize (2, maxBlockSize);

    for (auto& slot : slots)
    {
        slot->module->prepare (sampleRate, maxBlockSize);

        slot->mixSmoother.reset (sampleRate, 0.02);
        const float target = slot->bypassed.load (std::memory_order_relaxed)
                                 ? 0.0f
                                 : juce::jlimit (0.0f, 1.0f, slot->dryWet.load (std::memory_order_relaxed));
        slot->mixSmoother.setCurrentAndTargetValue (target);
    }
}

void RackEngine::reset()
{
    const juce::SpinLock::ScopedLockType sl (lock);

    for (auto& slot : slots)
    {
        slot->module->reset();

        slot->mixSmoother.reset (sampleRate, 0.02);
        const float target = slot->bypassed.load (std::memory_order_relaxed)
                                 ? 0.0f
                                 : juce::jlimit (0.0f, 1.0f, slot->dryWet.load (std::memory_order_relaxed));
        slot->mixSmoother.setCurrentAndTargetValue (target);
    }
}

void RackEngine::releaseResources()
{
    reset();
}

int RackEngine::addModule (std::shared_ptr<Module> module, int insertIndex, float initialDryWet)
{
    if (module == nullptr)
        return -1;

    // Prepare outside the lock: prepare() may allocate.
    module->prepare (sampleRate, maxBlockSize);

    const float wet = initialDryWet < 0.0f
                          ? juce::jlimit (0.0f, 1.0f, module->getDefaultDryWet())
                          : juce::jlimit (0.0f, 1.0f, initialDryWet);

    auto newSlot = std::make_unique<Slot>();
    newSlot->module = std::move (module);
    newSlot->dryWet.store (wet, std::memory_order_relaxed);
    newSlot->mixSmoother.reset (sampleRate, 0.02);
    newSlot->mixSmoother.setCurrentAndTargetValue (wet);

    const juce::SpinLock::ScopedLockType sl (lock);

    if ((int) slots.size() >= kMaxSlots)
        return -1;

    const int index = insertIndex < 0 ? (int) slots.size()
                                      : juce::jlimit (0, (int) slots.size(), insertIndex);
    slots.insert (slots.begin() + index, std::move (newSlot));
    return index;
}

bool RackEngine::removeModule (int index)
{
    std::unique_ptr<Slot> removed;

    {
        const juce::SpinLock::ScopedLockType sl (lock);
        if (! juce::isPositiveAndBelow (index, (int) slots.size()))
            return false;

        removed = std::move (slots[(size_t) index]);
        slots.erase (slots.begin() + index);
    }

    // removed is destroyed here, outside the lock.
    return true;
}

bool RackEngine::moveModule (int fromIndex, int toIndex)
{
    const juce::SpinLock::ScopedLockType sl (lock);

    const int count = (int) slots.size();
    if (! juce::isPositiveAndBelow (fromIndex, count) || ! juce::isPositiveAndBelow (toIndex, count))
        return false;
    if (fromIndex == toIndex)
        return true;

    auto moved = std::move (slots[(size_t) fromIndex]);
    slots.erase (slots.begin() + fromIndex);
    slots.insert (slots.begin() + toIndex, std::move (moved));
    return true;
}

bool RackEngine::setBypassed (int index, bool shouldBeBypassed)
{
    const juce::SpinLock::ScopedLockType sl (lock);
    if (! juce::isPositiveAndBelow (index, (int) slots.size()))
        return false;
    slots[(size_t) index]->bypassed.store (shouldBeBypassed, std::memory_order_relaxed);
    return true;
}

bool RackEngine::setDryWet (int index, float newDryWet)
{
    const juce::SpinLock::ScopedLockType sl (lock);
    if (! juce::isPositiveAndBelow (index, (int) slots.size()))
        return false;
    slots[(size_t) index]->dryWet.store (juce::jlimit (0.0f, 1.0f, newDryWet), std::memory_order_relaxed);
    return true;
}

void RackEngine::clear()
{
    std::vector<std::unique_ptr<Slot>> old;

    {
        const juce::SpinLock::ScopedLockType sl (lock);
        old.swap (slots);
        slots.clear();
    }
}

int RackEngine::getNumSlots() const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    return (int) slots.size();
}

std::optional<RackEngine::SlotSnapshot> RackEngine::getSlot (int index) const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    if (! juce::isPositiveAndBelow (index, (int) slots.size()))
        return std::nullopt;

    const auto& slot = *slots[(size_t) index];
    SlotSnapshot snapshot;
    snapshot.module = slot.module;
    snapshot.bypassed = slot.bypassed.load (std::memory_order_relaxed);
    snapshot.dryWet = slot.dryWet.load (std::memory_order_relaxed);
    return snapshot;
}

std::shared_ptr<Module> RackEngine::getModule (int index) const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    if (! juce::isPositiveAndBelow (index, (int) slots.size()))
        return nullptr;
    return slots[(size_t) index]->module;
}

void RackEngine::process (juce::AudioBuffer<float>& buffer, const ProcessContext& context) noexcept
{
    const int totalSamples = buffer.getNumSamples();
    if (totalSamples <= 0 || buffer.getNumChannels() <= 0)
        return;

    const juce::SpinLock::ScopedLockType sl (lock);
    if (slots.empty())
        return;

    const int maxChunk = juce::jmax (1, dryBuffer.getNumSamples());

    if (totalSamples <= maxChunk)
    {
        processChunk (buffer, context);
        return;
    }

    for (int offset = 0; offset < totalSamples; offset += maxChunk)
    {
        const int numSamples = juce::jmin (maxChunk, totalSamples - offset);
        juce::AudioBuffer<float> subBuffer (buffer.getArrayOfWritePointers(),
                                            buffer.getNumChannels(), offset, numSamples);

        ProcessContext chunkContext = context;
        if (context.sampleRate > 0.0)
            chunkContext.ppqPosition = context.ppqPosition
                + (double) offset * (context.bpm / 60.0) / context.sampleRate;
        chunkContext.samplePosition = context.samplePosition + (double) offset;

        processChunk (subBuffer, chunkContext);
    }
}

void RackEngine::processChunk (juce::AudioBuffer<float>& buffer, const ProcessContext& context) noexcept
{
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    const int blendChannels = juce::jmin (numChannels, dryBuffer.getNumChannels());

    for (auto& slotPtr : slots)
    {
        Slot& slot = *slotPtr;
        Module* module = slot.module.get();
        if (module == nullptr)
            continue;

        const bool bypassed = slot.bypassed.load (std::memory_order_relaxed);
        const float wet = juce::jlimit (0.0f, 1.0f, slot.dryWet.load (std::memory_order_relaxed));
        const float targetMix = bypassed ? 0.0f : wet;

        slot.mixSmoother.setTargetValue (targetMix);

        const bool active = targetMix > 0.0f || slot.mixSmoother.isSmoothing();
        if (! active)
            continue;

        const bool needsBlend = targetMix < 1.0f
                                || slot.mixSmoother.isSmoothing()
                                || slot.mixSmoother.getCurrentValue() < 0.9999f;

        if (needsBlend && blendChannels > 0)
        {
            for (int ch = 0; ch < blendChannels; ++ch)
                dryBuffer.copyFrom (ch, 0, buffer, ch, 0, numSamples);
        }

        module->process (buffer, context);

        if (needsBlend)
        {
            for (int i = 0; i < numSamples; ++i)
            {
                const float gain = slot.mixSmoother.getNextValue();

                for (int ch = 0; ch < blendChannels; ++ch)
                {
                    const float dry = dryBuffer.getSample (ch, i);
                    const float wetSignal = buffer.getSample (ch, i);
                    buffer.setSample (ch, i, dry + (wetSignal - dry) * gain);
                }
            }
        }
    }
}

juce::ValueTree RackEngine::createState() const
{
    const juce::SpinLock::ScopedLockType sl (lock);

    juce::ValueTree root ("AUDYORACK");
    root.setProperty ("version", 1, nullptr);

    for (const auto& slot : slots)
    {
        juce::ValueTree slotTree ("SLOT");
        slotTree.setProperty ("type", slot->module->getTypeId(), nullptr);
        slotTree.setProperty ("bypassed", slot->bypassed.load (std::memory_order_relaxed), nullptr);
        slotTree.setProperty ("dryWet", (double) slot->dryWet.load (std::memory_order_relaxed), nullptr);

        for (const auto& param : slot->module->getParameters())
        {
            juce::ValueTree paramTree ("PARAM");
            paramTree.setProperty ("id", param->getId(), nullptr);
            paramTree.setProperty ("v", (double) param->get(), nullptr);
            paramTree.setProperty ("n", (double) param->getNormalised(), nullptr);
            slotTree.appendChild (paramTree, nullptr);
        }

        root.appendChild (slotTree, nullptr);
    }

    return root;
}

bool RackEngine::restoreState (const juce::ValueTree& state, const ModuleFactory& factory)
{
    if (! state.isValid() || ! state.hasType ("AUDYORACK") || ! factory)
        return false;

    double currentSampleRate = 44100.0;
    int currentMaxBlockSize = 512;
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        currentSampleRate = sampleRate;
        currentMaxBlockSize = maxBlockSize;
    }

    std::vector<std::unique_ptr<Slot>> rebuilt;
    rebuilt.reserve ((size_t) kMaxSlots);

    for (const auto& slotTree : state)
    {
        if (! slotTree.hasType ("SLOT"))
            continue;
        if ((int) rebuilt.size() >= kMaxSlots)
            break;

        const auto typeId = slotTree.getProperty ("type").toString();
        auto module = factory (typeId);
        if (module == nullptr)
            continue;

        module->prepare (currentSampleRate, currentMaxBlockSize);

        auto slot = std::make_unique<Slot>();
        slot->module = std::move (module);
        slot->bypassed.store ((bool) slotTree.getProperty ("bypassed", false), std::memory_order_relaxed);

        const float wet = slotTree.hasProperty ("dryWet")
                              ? (float) (double) slotTree.getProperty ("dryWet")
                              : slot->module->getDefaultDryWet();
        slot->dryWet.store (juce::jlimit (0.0f, 1.0f, wet), std::memory_order_relaxed);

        for (const auto& paramTree : slotTree)
        {
            if (! paramTree.hasType ("PARAM"))
                continue;

            const auto id = paramTree.getProperty ("id").toString();
            if (auto* param = slot->module->findParam (id))
            {
                if (paramTree.hasProperty ("n"))
                    param->setNormalised ((float) (double) paramTree.getProperty ("n"));
                else if (paramTree.hasProperty ("v"))
                    param->set ((float) (double) paramTree.getProperty ("v"));
            }
        }

        slot->mixSmoother.reset (currentSampleRate, 0.02);
        slot->mixSmoother.setCurrentAndTargetValue (slot->bypassed.load (std::memory_order_relaxed)
                                                        ? 0.0f
                                                        : slot->dryWet.load (std::memory_order_relaxed));
        rebuilt.push_back (std::move (slot));
    }

    std::vector<std::unique_ptr<Slot>> old;
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        old.swap (slots);
        slots = std::move (rebuilt);
    }

    return true;
}

} // namespace audyo
