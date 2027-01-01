#include "DrenchEngine.h"
#include "DrenchParameters.h"

namespace drench
{

namespace
{
float toward (float value, float neutral, float amount) noexcept
{
    return neutral + (value - neutral) * amount;
}
} // namespace

void DrenchEngine::TargetDetector::prepare (double sampleRate)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
    const auto coefficient = [this] (double seconds)
    {
        return (float) std::exp (-1.0 / (seconds * currentSampleRate));
    };

    fastAttack = coefficient (0.001);
    fastRelease = coefficient (0.030);
    slowAttack = coefficient (0.025);
    slowRelease = coefficient (0.120);
    reset();
}

void DrenchEngine::TargetDetector::reset()
{
    fastEnv = 0.0f;
    slowEnv = 0.0f;
}

float DrenchEngine::TargetDetector::nextWeight (float left, float right) noexcept
{
    const auto level = juce::jmax (std::abs (left), std::abs (right));
    fastEnv = level + (level > fastEnv ? fastAttack : fastRelease) * (fastEnv - level);
    slowEnv = level + (level > slowEnv ? slowAttack : slowRelease) * (slowEnv - level);

    if (slowEnv <= 1.0e-5f)
        return 0.0f;

    return juce::jlimit (0.0f, 1.0f, (fastEnv - slowEnv) / slowEnv);
}

DrenchEngine::DrenchEngine()
{
    dryBuffer.setSize (2, 512, false, true, true);
    const int count = drench::moduleIds().size();
    for (auto& type : copyTypes) type.store (-1);
    chainOrder.assign (25, -1);
    processOrder.assign (25, -1);
    chainLength = juce::jmin (6, count);
    for (int i = 0; i < chainLength; ++i)
        chainOrder[(size_t) i] = i;
}

void DrenchEngine::prepare (double sampleRate, int maximumBlockSize)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
    maximumBlock = juce::jmax (1, maximumBlockSize);
    dryBuffer.setSize (2, maximumBlock, false, true, true);
    targetWeight.setSize (1, maximumBlock, false, true, true);
    targetRemainder.setSize (2, maximumBlock, false, true, true);
    latencySamples = juce::jmax (1, (int) (currentSampleRate * 0.0015));
    for (auto& line : dryLatency)
        line.prepare (latencySamples + 8);
    for (auto& line : endpointLatency)
        line.prepare (latencySamples + 8);
    processOrder.assign (chainOrder.size(), -1);

    claMixModule.prepare (currentSampleRate, maximumBlock);
    godParticleModule.prepare (currentSampleRate, maximumBlock);
    drumButterModule.prepare (currentSampleRate, maximumBlock);
    wlmModule.prepare (currentSampleRate, maximumBlock);
    wavesTuneModule.prepare (currentSampleRate, maximumBlock);
    rs56Module.prepare (currentSampleRate, maximumBlock);
    meq5Module.prepare (currentSampleRate, maximumBlock);
    toneModule.prepare (currentSampleRate, maximumBlock);
    movementModule.prepare (currentSampleRate, maximumBlock);
    spaceModule.prepare (currentSampleRate, maximumBlock);
    delayModule.prepare (currentSampleRate, maximumBlock);
    reverbModule.prepare (currentSampleRate, maximumBlock);
    widthModule.prepare (currentSampleRate, maximumBlock);
    underwaterModule.prepare (currentSampleRate, maximumBlock);
    outputModule.prepare (currentSampleRate, maximumBlock);
    tapeDriveModule.prepare (currentSampleRate, maximumBlock);
    glueCompModule.prepare (currentSampleRate, maximumBlock);
    pumpModule.prepare (currentSampleRate, maximumBlock);
    lofiDriftModule.prepare (currentSampleRate, maximumBlock);
    autoPanModule.prepare (currentSampleRate, maximumBlock);
    inputModule.prepare (currentSampleRate, maximumBlock);
    eqModule.prepare (currentSampleRate, maximumBlock);
    compModule.prepare (currentSampleRate, maximumBlock);
    gateModule.prepare (currentSampleRate, maximumBlock);
    transientModule.prepare (currentSampleRate, maximumBlock);
    deEsserModule.prepare (currentSampleRate, maximumBlock);
    riderModule.prepare (currentSampleRate, maximumBlock);
    spacerModule.prepare (currentSampleRate, maximumBlock);
    multibandModule.prepare (currentSampleRate, maximumBlock);
    resonanceModule.prepare (currentSampleRate, maximumBlock);
    voiceModule.prepare (currentSampleRate, maximumBlock);

    bypassMix.reset (currentSampleRate, 0.01);
    bypassMix.setCurrentAndTargetValue (0.0f);
    magnitude.reset (currentSampleRate, 0.02);
    magnitude.setCurrentAndTargetValue (1.0f);
    magnitudePrimed = false;
    spaceTargetDetector.prepare (currentSampleRate);
    tapeDriveTargetDetector.prepare (currentSampleRate);
    glueCompTargetDetector.prepare (currentSampleRate);
    toneTargetDetector.prepare (currentSampleRate);
    eqTargetDetector.prepare (currentSampleRate);
    compTargetDetector.prepare (currentSampleRate);
    gateTargetDetector.prepare (currentSampleRate);
    transientTargetDetector.prepare (currentSampleRate);
    deEsserTargetDetector.prepare (currentSampleRate);

    for (auto& splitter : focusSplitters) splitter.prepare (currentSampleRate, maximumBlock);
    focusLow.setSize (2, maximumBlock, false, true, true);
    focusMid.setSize (2, maximumBlock, false, true, true);
    focusHigh.setSize (2, maximumBlock, false, true, true);
    focusTemp.setSize (2, maximumBlock, false, true, true);

    loudness.prepare (currentSampleRate, maximumBlock);
    for (auto& child : copyEngines)
        if (child != nullptr) child->prepare (currentSampleRate, maximumBlock);
    isPrepared = true;
}

void DrenchEngine::reset()
{
    claMixModule.reset();
    godParticleModule.reset();
    drumButterModule.reset();
    wlmModule.reset();
    wavesTuneModule.reset();
    rs56Module.reset();
    meq5Module.reset();
    toneModule.reset();
    movementModule.reset();
    spaceModule.reset();
    delayModule.reset();
    reverbModule.reset();
    widthModule.reset();
    underwaterModule.reset();
    outputModule.reset();
    tapeDriveModule.reset();
    glueCompModule.reset();
    pumpModule.reset();
    lofiDriftModule.reset();
    autoPanModule.reset();
    inputModule.reset();
    eqModule.reset();
    compModule.reset();
    gateModule.reset();
    transientModule.reset();
    deEsserModule.reset();
    riderModule.reset();
    spacerModule.reset();
    multibandModule.reset();
    resonanceModule.reset();
    voiceModule.reset();
    for (auto& line : dryLatency)
        line.reset();
    for (auto& line : endpointLatency)
        line.reset();
    loudness.reset();
    bypassMix.setCurrentAndTargetValue (0.0f);
    magnitude.setCurrentAndTargetValue (1.0f);
    magnitudePrimed = false;
    spaceTargetDetector.reset();
    tapeDriveTargetDetector.reset();
    glueCompTargetDetector.reset();
    toneTargetDetector.reset();
    eqTargetDetector.reset();
    compTargetDetector.reset();
    gateTargetDetector.reset();
    transientTargetDetector.reset();
    deEsserTargetDetector.reset();

    for (auto& splitter : focusSplitters) splitter.reset();
    focusLow.clear();
    focusMid.clear();
    focusHigh.clear();
    peakDbL.store (-60.0f);
    peakDbR.store (-60.0f);
    gainReductionDb.store (0.0f);
}

void DrenchEngine::releaseResources()
{
    reset();
    for (auto& child : copyEngines) if (child != nullptr) child->releaseResources();
    isPrepared = false;
}

void DrenchEngine::setParameters (const DrenchParamState& newParameters)
{
    const juce::SpinLock::ScopedLockType lock (parameterLock);
    currentParameters = newParameters;
}

DrenchParamState DrenchEngine::getParameters() const
{
    const juce::SpinLock::ScopedLockType lock (parameterLock);
    return currentParameters;
}

void DrenchEngine::setOrder (const juce::StringArray& moduleIds)
{
    const auto& known = drench::moduleIds();
    std::vector<int> next (25, -1);
    std::array<int, copyCount> types; types.fill (-1);
    int count = 0;
    for (const auto& id : moduleIds)
    {
        const auto base = id.upToFirstOccurrenceOf ("~", false, false);
        const int type = known.indexOf (base);
        if (type < 0 || count >= 25) continue;
        int encoded = type;
        if (id.containsChar ('~'))
        {
            const int bank = id.fromFirstOccurrenceOf ("~", false, false).getIntValue() - 1;
            if (! juce::isPositiveAndBelow (bank, copyCount) || types[(size_t) bank] >= 0) continue;
            // Engines are constructed on the control thread and retained for reuse.
            if (copyEngines[(size_t) bank] == nullptr)
            {
                auto child = std::make_unique<DrenchEngine>();
                child->enableVisuals (visualEnabled.load());
                if (isPrepared) child->prepare (currentSampleRate, maximumBlock);
                copyEngines[(size_t) bank] = std::move (child);
            }
            types[(size_t) bank] = type;
            encoded = type + visualModuleCount * (bank + 1);
        }
        if (std::find (next.begin(), next.begin() + count, encoded) == next.begin() + count)
            next[(size_t) count++] = encoded;
    }
    const juce::SpinLock::ScopedLockType lock (orderLock);
    chainOrder = next;
    chainLength = count;
    for (int i = 0; i < copyCount; ++i) copyTypes[(size_t) i].store (types[(size_t) i], std::memory_order_release);
}

juce::StringArray DrenchEngine::getOrder() const
{
    const auto& known = drench::moduleIds();
    juce::StringArray result;
    const juce::SpinLock::ScopedLockType lock (orderLock);
    for (int i = 0; i < chainLength; ++i)
    {
        const int code = chainOrder[(size_t) i];
        const int type = code % visualModuleCount, bank = code / visualModuleCount - 1;
        if (juce::isPositiveAndBelow (type, known.size()))
            result.add (known[type] + (bank >= 0 ? "~" + juce::String (bank + 1) : juce::String()));
    }
    return result;
}

int DrenchEngine::readModuleVisual (int index, float* left, float* right, int capacity) noexcept
{
    if (! juce::isPositiveAndBelow (index, visualModuleCount) || capacity <= 0) return 0;
    auto& tap = visualTaps[index];
    const auto r = tap.read.load (std::memory_order_relaxed);
    const auto w = tap.write.load (std::memory_order_acquire);
    const int count = (int) juce::jmin ((uint32_t) capacity, w - r);
    for (int i = 0; i < count; ++i)
    {
        left[i] = tap.left[(r + (uint32_t) i) & 8191u];
        right[i] = tap.right[(r + (uint32_t) i) & 8191u];
    }
    tap.read.store (r + (uint32_t) count, std::memory_order_release);
    return count;
}

int DrenchEngine::readGateVisual (GateVisualBlock* destination, int capacity) noexcept
{
    auto r = gateVisualRead.load (std::memory_order_relaxed);
    const auto w = gateVisualWrite.load (std::memory_order_acquire);
    const int count = (int) juce::jmin ((uint32_t) juce::jmax (0, capacity), w - r);
    for (int i = 0; i < count; ++i) destination[i] = gateVisualBlocks[(r + (uint32_t) i) & 8191u];
    gateVisualRead.store (r + (uint32_t) count, std::memory_order_release);
    return count;
}

void DrenchEngine::writeGateVisual (float input, float output, int samples) noexcept
{
    const auto w = gateVisualWrite.load (std::memory_order_relaxed);
    const auto r = gateVisualRead.load (std::memory_order_acquire);
    if (w - r >= 8192u) return;
    gateVisualBlocks[w & 8191u] = { input, output, samples };
    gateVisualWrite.store (w + 1, std::memory_order_release);
}

void DrenchEngine::writeModuleVisual (int index, const juce::AudioBuffer<float>& buffer) noexcept
{
    if (! visualEnabled.load (std::memory_order_relaxed) || ! hasVisualTap (index)
        || buffer.getNumChannels() == 0) return;
    auto& tap = visualTaps[index];
    const auto w = tap.write.load (std::memory_order_relaxed);
    const auto r = tap.read.load (std::memory_order_acquire);
    const int count = juce::jmin (buffer.getNumSamples(), (int) (8192u - (w - r)));
    const auto* left = buffer.getReadPointer (0);
    const auto* right = buffer.getReadPointer (buffer.getNumChannels() > 1 ? 1 : 0);
    for (int i = 0; i < count; ++i)
    {
        const auto pos = (w + (uint32_t) i) & 8191u;
        tap.left[pos] = left[i];
        tap.right[pos] = right[i];
    }
    tap.write.store (w + (uint32_t) count, std::memory_order_release);
}

void DrenchEngine::processModule (int moduleIndex, juce::AudioBuffer<float>& buffer,
                                  const DrenchParamState& params, const TransportState& transport)
{
    switch (moduleIndex)
    {
        case 0:
            if (params.tone.enabled)
            {
                const auto focused = params.tone.focusEnabled;
                const auto targeted = params.tone.target != 0.0f;

                if (focused)
                {
                    focusSplitters[(size_t) moduleIndex].setFrequencies (params.tone.focusLow, params.tone.focusHigh);
                    focusSplitters[(size_t) moduleIndex].split (buffer, focusLow, focusMid, focusHigh, focusTemp);
                    if (targeted)
                        beginTarget (focusMid, params.tone.target, toneTargetDetector);
                    toneModule.process (focusMid, params.tone);
                    if (targeted)
                        finishTarget (focusMid);
                    focusSplitters[(size_t) moduleIndex].merge (buffer, focusLow, focusMid, focusHigh);
                }
                else
                {
                    if (targeted)
                        beginTarget (buffer, params.tone.target, toneTargetDetector);
                    toneModule.process (buffer, params.tone);
                    if (targeted)
                        finishTarget (buffer);
                }
            }
            break;
        case 1: if (params.movement.enabled) movementModule.process (buffer, params.movement); break;
        case 2:
            if (params.space.enabled)
            {
                const auto focused = params.space.focusEnabled;
                const auto targeted = params.space.target != 0.0f;

                if (focused)
                {
                    focusSplitters[(size_t) moduleIndex].setFrequencies (params.space.focusLow, params.space.focusHigh);
                    focusSplitters[(size_t) moduleIndex].split (buffer, focusLow, focusMid, focusHigh, focusTemp);
                    if (targeted)
                        beginTarget (focusMid, params.space.target, spaceTargetDetector);
                    spaceModule.process (focusMid, params.space, transport);
                    if (targeted)
                        finishTarget (focusMid);
                    focusSplitters[(size_t) moduleIndex].merge (buffer, focusLow, focusMid, focusHigh);
                }
                else
                {
                    if (targeted)
                        beginTarget (buffer, params.space.target, spaceTargetDetector);
                    spaceModule.process (buffer, params.space, transport);
                    if (targeted)
                        finishTarget (buffer);
                }
            }
            break;
        case 3: if (params.width.enabled) widthModule.process (buffer, params.width); break;
        case 4: if (params.underwater.enabled) underwaterModule.process (buffer, params.underwater, transport); break;
        case 5: if (params.output.enabled) outputModule.process (buffer, dryBuffer, params.output); break;
        case 6:
            if (params.tapeDrive.enabled)
            {
                const auto focused = params.tapeDrive.focusEnabled;
                const auto targeted = params.tapeDrive.target != 0.0f;

                if (focused)
                {
                    focusSplitters[(size_t) moduleIndex].setFrequencies (params.tapeDrive.focusLow, params.tapeDrive.focusHigh);
                    focusSplitters[(size_t) moduleIndex].split (buffer, focusLow, focusMid, focusHigh, focusTemp);
                    if (targeted)
                        beginTarget (focusMid, params.tapeDrive.target, tapeDriveTargetDetector);
                    tapeDriveModule.process (focusMid, params.tapeDrive);
                    if (targeted)
                        finishTarget (focusMid);
                    focusSplitters[(size_t) moduleIndex].merge (buffer, focusLow, focusMid, focusHigh);
                }
                else
                {
                    if (targeted)
                        beginTarget (buffer, params.tapeDrive.target, tapeDriveTargetDetector);
                    tapeDriveModule.process (buffer, params.tapeDrive);
                    if (targeted)
                        finishTarget (buffer);
                }
            }
            break;
        case 7:
            if (params.glueComp.enabled)
            {
                const auto focused = params.glueComp.focusEnabled;
                const auto targeted = params.glueComp.target != 0.0f;

                if (focused)
                {
                    focusSplitters[(size_t) moduleIndex].setFrequencies (params.glueComp.focusLow, params.glueComp.focusHigh);
                    focusSplitters[(size_t) moduleIndex].split (buffer, focusLow, focusMid, focusHigh, focusTemp);
                    if (targeted)
                        beginTarget (focusMid, params.glueComp.target, glueCompTargetDetector);
                    glueCompModule.process (focusMid, params.glueComp);
                    if (targeted)
                        finishTarget (focusMid);
                    focusSplitters[(size_t) moduleIndex].merge (buffer, focusLow, focusMid, focusHigh);
                }
                else
                {
                    if (targeted)
                        beginTarget (buffer, params.glueComp.target, glueCompTargetDetector);
                    glueCompModule.process (buffer, params.glueComp);
                    if (targeted)
                        finishTarget (buffer);
                }
            }
            break;
        case 8: if (params.pump.enabled) pumpModule.process (buffer, params.pump, transport); break;
        case 9: if (params.lofiDrift.enabled) lofiDriftModule.process (buffer, params.lofiDrift); break;
        case 10: if (params.autoPan.enabled) autoPanModule.process (buffer, params.autoPan, transport); break;
        case 11: if (params.input.enabled) inputModule.process (buffer, params.input); break;
        case 12:
            if (params.eq.enabled)
            {
                const auto focused = params.eq.focusEnabled;
                const auto targeted = params.eq.target != 0.0f;

                if (focused)
                {
                    focusSplitters[(size_t) moduleIndex].setFrequencies (params.eq.focusLow, params.eq.focusHigh);
                    focusSplitters[(size_t) moduleIndex].split (buffer, focusLow, focusMid, focusHigh, focusTemp);
                    if (targeted)
                        beginTarget (focusMid, params.eq.target, eqTargetDetector);
                    eqModule.process (focusMid, params.eq);
                    if (targeted)
                        finishTarget (focusMid);
                    focusSplitters[(size_t) moduleIndex].merge (buffer, focusLow, focusMid, focusHigh);
                }
                else
                {
                    if (targeted)
                        beginTarget (buffer, params.eq.target, eqTargetDetector);
                    eqModule.process (buffer, params.eq);
                    if (targeted)
                        finishTarget (buffer);
                }
            }
            break;
        case 13:
            if (params.comp.enabled)
            {
                const auto focused = params.comp.focusEnabled;
                const auto targeted = params.comp.target != 0.0f;

                if (focused)
                {
                    focusSplitters[(size_t) moduleIndex].setFrequencies (params.comp.focusLow, params.comp.focusHigh);
                    focusSplitters[(size_t) moduleIndex].split (buffer, focusLow, focusMid, focusHigh, focusTemp);
                    if (targeted)
                        beginTarget (focusMid, params.comp.target, compTargetDetector);
                    compModule.process (focusMid, params.comp, currentSidechain);
                    if (targeted)
                        finishTarget (focusMid);
                    focusSplitters[(size_t) moduleIndex].merge (buffer, focusLow, focusMid, focusHigh);
                }
                else
                {
                    if (targeted)
                        beginTarget (buffer, params.comp.target, compTargetDetector);
                    compModule.process (buffer, params.comp, currentSidechain);
                    if (targeted)
                        finishTarget (buffer);
                }
            }
            break;
        case 14:
            if (params.gate.enabled)
            {
                const auto focused = params.gate.focusEnabled;
                const auto targeted = params.gate.target != 0.0f;

                if (focused)
                {
                    focusSplitters[(size_t) moduleIndex].setFrequencies (params.gate.focusLow, params.gate.focusHigh);
                    focusSplitters[(size_t) moduleIndex].split (buffer, focusLow, focusMid, focusHigh, focusTemp);
                    if (targeted)
                        beginTarget (focusMid, params.gate.target, gateTargetDetector);
                    gateModule.process (focusMid, params.gate, currentSidechain);
                    if (targeted)
                        finishTarget (focusMid);
                    focusSplitters[(size_t) moduleIndex].merge (buffer, focusLow, focusMid, focusHigh);
                }
                else
                {
                    if (targeted)
                        beginTarget (buffer, params.gate.target, gateTargetDetector);
                    gateModule.process (buffer, params.gate, currentSidechain);
                    if (targeted)
                        finishTarget (buffer);
                }
            }
            break;
        case 15:
            if (params.transient.enabled)
            {
                const auto focused = params.transient.focusEnabled;
                const auto targeted = params.transient.target != 0.0f;

                if (focused)
                {
                    focusSplitters[(size_t) moduleIndex].setFrequencies (params.transient.focusLow, params.transient.focusHigh);
                    focusSplitters[(size_t) moduleIndex].split (buffer, focusLow, focusMid, focusHigh, focusTemp);
                    if (targeted)
                        beginTarget (focusMid, params.transient.target, transientTargetDetector);
                    transientModule.process (focusMid, params.transient);
                    if (targeted)
                        finishTarget (focusMid);
                    focusSplitters[(size_t) moduleIndex].merge (buffer, focusLow, focusMid, focusHigh);
                }
                else
                {
                    if (targeted)
                        beginTarget (buffer, params.transient.target, transientTargetDetector);
                    transientModule.process (buffer, params.transient);
                    if (targeted)
                        finishTarget (buffer);
                }
            }
            break;
        case 16:
            if (params.deEsser.enabled)
            {
                const auto focused = params.deEsser.focusEnabled;
                const auto targeted = params.deEsser.target != 0.0f;

                if (focused)
                {
                    focusSplitters[(size_t) moduleIndex].setFrequencies (params.deEsser.focusLow, params.deEsser.focusHigh);
                    focusSplitters[(size_t) moduleIndex].split (buffer, focusLow, focusMid, focusHigh, focusTemp);
                    if (targeted)
                        beginTarget (focusMid, params.deEsser.target, deEsserTargetDetector);
                    deEsserModule.process (focusMid, params.deEsser, currentSidechain);
                    if (targeted)
                        finishTarget (focusMid);
                    focusSplitters[(size_t) moduleIndex].merge (buffer, focusLow, focusMid, focusHigh);
                }
                else
                {
                    if (targeted)
                        beginTarget (buffer, params.deEsser.target, deEsserTargetDetector);
                    deEsserModule.process (buffer, params.deEsser, currentSidechain);
                    if (targeted)
                        finishTarget (buffer);
                }
            }
            break;
        case 17:
            if (params.rider.enabled)
                riderModule.process (buffer, params.rider, currentSidechain);
            break;
        case 18:
            if (params.spacer.enabled)
                spacerModule.process (buffer, params.spacer, currentSidechain);
            break;
        case 19:
            if (params.multiband.enabled)
                multibandModule.process (buffer, params.multiband);
            break;
        case 20:
            if (params.resonance.enabled)
                resonanceModule.process (buffer, params.resonance);
            break;
        case 21:
            if (params.voice.enabled)
                voiceModule.process (buffer, params.voice);
            break;
        case 26: if (params.claMix.enabled) claMixModule.process (buffer, params.claMix); break;
        case 27: if (params.godParticle.enabled) godParticleModule.process (buffer, params.godParticle); break;
        case 28: if (params.drumButter.enabled) drumButterModule.process (buffer, params.drumButter); break;
        case 29: if (params.wlm.enabled) wlmModule.process (buffer, params.wlm, transport); break;
        case 30: if (params.wavesTune.enabled) wavesTuneModule.process (buffer, params.wavesTune); break;
        case 24: if (params.rs56.enabled) rs56Module.process (buffer, params.rs56); break;
        case 25: if (params.meq5.enabled) meq5Module.process (buffer, params.meq5); break;
        case 22: if (params.delay.enabled) delayModule.process (buffer, params.delay, transport); break;
        case 23: if (params.reverb.enabled) reverbModule.process (buffer, params.reverb); break;
        default: break;
    }
}




void DrenchEngine::applyMagnitude (DrenchParamState& params, float amount) const
{
    amount = juce::jlimit (0.0f, 1.0f, amount);
    if (amount >= 1.0f)
        return;

    params.tone.tilt = toward (params.tone.tilt, 0.0f, amount);
    params.movement.mix = toward (params.movement.mix, 0.0f, amount);
    params.delay.mix = toward (params.delay.mix, 0.0f, amount);
    params.reverb.mix = toward (params.reverb.mix, 0.0f, amount);
    params.space.mix = toward (params.space.mix, 0.0f, amount);
    params.width.width = toward (params.width.width, 100.0f, amount);
    params.underwater.depth = toward (params.underwater.depth, 0.0f, amount);
    params.tapeDrive.drive = toward (params.tapeDrive.drive, 0.0f, amount);
    params.glueComp.threshold = toward (params.glueComp.threshold, 0.0f, amount);
    params.glueComp.makeup = toward (params.glueComp.makeup, 0.0f, amount);
    params.pump.depth = toward (params.pump.depth, 0.0f, amount);
    params.lofiDrift.wobble = toward (params.lofiDrift.wobble, 0.0f, amount);
    params.lofiDrift.noise = toward (params.lofiDrift.noise, 0.0f, amount);
    params.lofiDrift.bitCrush = toward (params.lofiDrift.bitCrush, 16.0f, amount);
    params.autoPan.depth = toward (params.autoPan.depth, 0.0f, amount);
    params.input.gainDb = toward (params.input.gainDb, 0.0f, amount);
    params.eq.outGainDb = toward (params.eq.outGainDb, 0.0f, amount);
    params.eq.lowShelf.gainDb = toward (params.eq.lowShelf.gainDb, 0.0f, amount);
    params.eq.bell1.gainDb = toward (params.eq.bell1.gainDb, 0.0f, amount);
    params.eq.bell2.gainDb = toward (params.eq.bell2.gainDb, 0.0f, amount);
    params.eq.highShelf.gainDb = toward (params.eq.highShelf.gainDb, 0.0f, amount);
    params.comp.thresholdDb = toward (params.comp.thresholdDb, 0.0f, amount);
    params.comp.ratio = toward (params.comp.ratio, 1.0f, amount);
    params.comp.makeupDb = toward (params.comp.makeupDb, 0.0f, amount);
    params.comp.mixPct = toward (params.comp.mixPct, 0.0f, amount);
    params.gate.thresholdDb = toward (params.gate.thresholdDb, 0.0f, amount);
    params.gate.rangeDb = toward (params.gate.rangeDb, 0.0f, amount);
    params.transient.attack = toward (params.transient.attack, 0.0f, amount);
    params.transient.sustain = toward (params.transient.sustain, 0.0f, amount);
    params.deEsser.thresholdDb = toward (params.deEsser.thresholdDb, 0.0f, amount);
    params.deEsser.ratio = toward (params.deEsser.ratio, 1.0f, amount);
    params.deEsser.mixPct = toward (params.deEsser.mixPct, 0.0f, amount);
    params.rider.rangeDb = toward (params.rider.rangeDb, 0.0f, amount);
}

void DrenchEngine::beginTarget (juce::AudioBuffer<float>& buffer, float target, TargetDetector& detector)
{
    const int numChannels = juce::jmin (2, buffer.getNumChannels());
    const int numSamples = juce::jmin (buffer.getNumSamples(), targetWeight.getNumSamples());
    if (numChannels == 0 || numSamples <= 0)
        return;

    const auto bipolar = juce::jlimit (-1.0f, 1.0f, target * 0.01f);
    auto* weight = targetWeight.getWritePointer (0);
    float* left = buffer.getWritePointer (0);
    float* right = numChannels > 1 ? buffer.getWritePointer (1) : nullptr;
    auto* remL = targetRemainder.getWritePointer (0);
    auto* remR = targetRemainder.getWritePointer (1);

    for (int i = 0; i < numSamples; ++i)
    {
        const auto inL = left[i];
        const auto inR = right != nullptr ? right[i] : 0.0f;
        const auto tw = detector.nextWeight (inL, inR);
        const auto w = bipolar >= 0.0f ? 1.0f - bipolar * (1.0f - tw)
                                      : 1.0f - (-bipolar) * tw;
        weight[i] = juce::jlimit (0.0f, 1.0f, w);
        remL[i] = inL * (1.0f - weight[i]);
        left[i] = inL * weight[i];

        if (right != nullptr)
        {
            remR[i] = inR * (1.0f - weight[i]);
            right[i] = inR * weight[i];
        }
    }
}

void DrenchEngine::finishTarget (juce::AudioBuffer<float>& buffer)
{
    const int numChannels = juce::jmin (2, buffer.getNumChannels());
    const int numSamples = juce::jmin (buffer.getNumSamples(), targetRemainder.getNumSamples());
    if (numChannels == 0 || numSamples <= 0)
        return;

    auto* left = buffer.getWritePointer (0);
    const auto* remL = targetRemainder.getReadPointer (0);
    for (int i = 0; i < numSamples; ++i)
        left[i] += remL[i];

    if (numChannels > 1)
    {
        auto* right = buffer.getWritePointer (1);
        const auto* remR = targetRemainder.getReadPointer (1);
        for (int i = 0; i < numSamples; ++i)
            right[i] += remR[i];
    }
}

void DrenchEngine::process (juce::AudioBuffer<float>& buffer, const TransportState& transport,
                      const juce::AudioBuffer<float>* sidechain)
{
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    if (! isPrepared || numSamples <= 0 || numChannels <= 0)
        return;

    if (numSamples <= maximumBlock)
    {
        processChunk (buffer, transport, sidechain);
        return;
    }

    // Some hosts send blocks larger than the size announced in prepare().
    // Split them so dryBuffer and the module scratch buffers never overflow.
    for (int start = 0; start < numSamples; start += maximumBlock)
    {
        const int length = juce::jmin (maximumBlock, numSamples - start);
        juce::AudioBuffer<float> chunk (buffer.getArrayOfWritePointers(), numChannels, start, length);

        auto chunkTransport = transport;
        chunkTransport.ppqPosition += (double) start * (chunkTransport.bpm / 60.0) / currentSampleRate;

        juce::AudioBuffer<float> sidechainView;
        const juce::AudioBuffer<float>* scChunk = nullptr;
        if (sidechain != nullptr && sidechain->getNumSamples() >= start + length)
        {
            sidechainView.setDataToReferTo (const_cast<float* const*> (sidechain->getArrayOfReadPointers()),
                                           sidechain->getNumChannels(), start, length);
            scChunk = &sidechainView;
        }
        processChunk (chunk, chunkTransport, scChunk);
    }
}

void DrenchEngine::processChunk (juce::AudioBuffer<float>& buffer, const TransportState& transport,
                           const juce::AudioBuffer<float>* sidechain)
{
    currentSidechain = sidechain;
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    DrenchParamState params;
    {
        const juce::SpinLock::ScopedLockType lock (parameterLock);
        params = currentParameters;
    }

    const auto targetMagnitude = juce::jlimit (0.0f, 1.0f, params.magnitude * 0.01f);
    float magnitudeValue = targetMagnitude;

    if (! magnitudePrimed)
    {
        magnitude.setCurrentAndTargetValue (targetMagnitude);
        magnitudePrimed = true;
    }
    else
    {
        magnitude.setTargetValue (targetMagnitude);
        magnitudeValue = magnitude.getNextValue();
        if (numSamples > 1)
            magnitude.skip (numSamples - 1);
    }

    applyMagnitude (params, magnitudeValue);

    int orderLength = 0;
    {
        const juce::SpinLock::ScopedLockType lock (orderLock);
        std::copy (chainOrder.begin(), chainOrder.end(), processOrder.begin());
        orderLength = chainLength;
    }

    const int dryChannels = juce::jmin (2, numChannels);
    for (int ch = 0; ch < dryChannels; ++ch)
        dryBuffer.copyFrom (ch, 0, buffer, ch, 0, numSamples);
    if (dryChannels == 1 && dryBuffer.getNumChannels() > 1)
        dryBuffer.copyFrom (1, 0, buffer, 0, 0, numSamples);

    bool outputProcessed = false;
    for (int i = 0; i < orderLength; ++i)
    {
        const auto encoded = processOrder[(size_t) i];
        if (encoded >= visualModuleCount)
        {
            const int bank = encoded / visualModuleCount - 1;
            const int type = encoded % visualModuleCount;
            auto& child = *copyEngines[(size_t) bank];
            auto copyParams = child.getParameters();
            child.currentSidechain = sidechain;
            child.applyMagnitude (copyParams, magnitudeValue);
            if (type == 13) child.writeModuleVisual (type, buffer);
            child.processModule (type, buffer, copyParams, transport);
            if (type != 13) child.writeModuleVisual (type, buffer);
            continue;
        }
        const auto moduleIndex = encoded;
        if (moduleIndex >= 0)
        {
            if (moduleIndex == 5 && params.output.enabled)
                outputProcessed = true;

            const bool gateView = moduleIndex == 14 && visualEnabled.load (std::memory_order_relaxed);
            auto blockPeak = [&buffer]()
            {
                float peak = 0.0f;
                for (int ch = 0; ch < juce::jmin (2, buffer.getNumChannels()); ++ch)
                    peak = juce::jmax (peak, buffer.getMagnitude (ch, 0, buffer.getNumSamples()));
                return peak;
            };
            const float gateInput = gateView ? blockPeak() : 0.0f;
            if (moduleIndex == 13) writeModuleVisual (moduleIndex, buffer);
            processModule (moduleIndex, buffer, params, transport);
            if (gateView) writeGateVisual (gateInput, blockPeak(), buffer.getNumSamples());
            if (moduleIndex != 13) writeModuleVisual (moduleIndex, buffer);
        }
    }

    const bool limiterActive = outputProcessed && params.output.ceiling < 0.0f;
    if (! limiterActive)
        applyDelay (endpointLatency, buffer, juce::jmin (2, numChannels), numSamples);

    applyDelay (dryLatency, dryBuffer, dryChannels, numSamples);

    bypassMix.setTargetValue (params.masterBypass ? 1.0f : 0.0f);

    if (bypassMix.isSmoothing() || params.masterBypass)
    {
        const int channels = juce::jmin (2, numChannels);
        for (int i = 0; i < numSamples; ++i)
        {
            const auto b = bypassMix.getNextValue();
            for (int ch = 0; ch < channels; ++ch)
            {
                auto* samples = buffer.getWritePointer (ch);
                samples[i] = samples[i] * (1.0f - b) + dryBuffer.getSample (ch, i) * b;
            }
        }
    }
    else
    {
        bypassMix.setCurrentAndTargetValue (0.0f);
    }

    float maxL = 0.0f;
    float maxR = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        maxL = juce::jmax (maxL, std::abs (buffer.getSample (0, i)));
        if (numChannels > 1)
            maxR = juce::jmax (maxR, std::abs (buffer.getSample (1, i)));
        else
            maxR = maxL;
    }

    peakDbL.store (juce::jlimit (-60.0f, 6.0f, dsp::gainToDb (maxL)));
    peakDbR.store (juce::jlimit (-60.0f, 6.0f, dsp::gainToDb (maxR)));
    gainReductionDb.store (params.output.enabled ? outputModule.getGainReductionDb() : 0.0f);
    loudness.process (buffer);
}

void DrenchEngine::applyDelay (std::array<dsp::DelayLine, 2>& lines, juce::AudioBuffer<float>& buffer,
                               int channels, int samples)
{
    const int activeChannels = juce::jmin (channels, juce::jmin (2, buffer.getNumChannels()));
    const int activeSamples = juce::jmin (samples, buffer.getNumSamples());

    for (int ch = 0; ch < activeChannels; ++ch)
    {
        auto* data = buffer.getWritePointer (ch);
        auto& line = lines[(size_t) ch];

        for (int i = 0; i < activeSamples; ++i)
        {
            const auto input = data[i];
            line.push (input);
            data[i] = line.read ((float) latencySamples);
        }
    }
}

} // namespace drench
