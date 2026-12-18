#include "SpaceModule.h"
#include <cmath>

namespace audyo
{

namespace
{
constexpr float kSmoothingSeconds = 0.05f;
constexpr float kMaxPreDelaySeconds = 0.25f;
}

SpaceModule::SpaceModule()
{
    addParam ({ "size", "SIZE", 0.0f, 1.0f, 0.55f, 0.0f, 0.0f, "%", {} });
    addParam ({ "damp", "DAMP", 0.0f, 1.0f, 0.5f, 0.0f, 0.0f, "%", {} });
    addParam ({ "width", "WIDTH", 0.0f, 1.0f, 0.9f, 0.0f, 0.0f, "%", {} });
    addParam ({ "predelay", "PRE-DLY", 0.0f, 200.0f, 20.0f, 0.0f, 0.0f, "ms", {} });
    addParam ({ "tone", "TONE", 300.0f, 18000.0f, 7000.0f, 0.0f, 2500.0f, "Hz", {} });
}

void SpaceModule::prepare (double sampleRate, int maxBlockSize)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;

    reverb.setSampleRate (currentSampleRate);
    reverbParamsValid = false;

    const int ringSize = (int) std::ceil (kMaxPreDelaySeconds * currentSampleRate) + 2;
    preDelayLeft.assign ((size_t) ringSize, 0.0f);
    preDelayRight.assign ((size_t) ringSize, 0.0f);
    preDelayWritePos = 0;

    preDelaySmoothed.reset (currentSampleRate, kSmoothingSeconds);
    toneSmoothed.reset (currentSampleRate, kSmoothingSeconds);

    monoRightScratch.assign ((size_t) juce::jmax (1, maxBlockSize), 0.0f);

    reset();
}

void SpaceModule::reset()
{
    reverb.reset();
    reverbParamsValid = false;

    std::fill (preDelayLeft.begin(), preDelayLeft.end(), 0.0f);
    std::fill (preDelayRight.begin(), preDelayRight.end(), 0.0f);
    preDelayWritePos = 0;

    preDelaySmoothed.setCurrentAndTargetValue (juce::jlimit (0.0f, 200.0f, getParam (3).get()));
    toneSmoothed.setCurrentAndTargetValue (juce::jlimit (300.0f, 18000.0f, getParam (4).get()));
    toneStateL = 0.0f;
    toneStateR = 0.0f;
}

float SpaceModule::readPreDelay (const std::vector<float>& ring, float delaySamples) const noexcept
{
    const int ringSize = (int) ring.size();
    if (ringSize <= 1)
        return 0.0f;

    float readPosition = (float) preDelayWritePos - delaySamples;
    while (readPosition < 0.0f)
        readPosition += (float) ringSize;
    while (readPosition >= (float) ringSize)
        readPosition -= (float) ringSize;

    const int index0 = (int) std::floor (readPosition) % ringSize;
    const int index1 = (index0 + 1) % ringSize;
    const float fraction = readPosition - std::floor (readPosition);

    return ring[(size_t) index0] * (1.0f - fraction) + ring[(size_t) index1] * fraction;
}

void SpaceModule::process (juce::AudioBuffer<float>& buffer, const ProcessContext&)
{
    const int numChannels = juce::jmin (2, buffer.getNumChannels());
    const int numSamples = buffer.getNumSamples();
    if (numChannels <= 0 || numSamples <= 0)
        return;

    float* left = buffer.getWritePointer (0);
    float* right = numChannels > 1 ? buffer.getWritePointer (1) : monoRightScratch.data();

    if (numChannels == 1)
    {
        if ((int) monoRightScratch.size() < numSamples)
            monoRightScratch.assign ((size_t) numSamples, 0.0f);
        right = monoRightScratch.data();
        std::copy (left, left + numSamples, right);
    }

    juce::Reverb::Parameters params;
    params.roomSize = 0.2f + 0.78f * getParam (0).get();
    params.damping = 0.05f + 0.9f * getParam (1).get();
    params.width = getParam (2).get();
    params.wetLevel = 1.0f;
    params.dryLevel = 0.0f;
    params.freezeMode = 0.0f;

    if (! reverbParamsValid
        || params.roomSize != lastReverbParams.roomSize
        || params.damping != lastReverbParams.damping
        || params.width != lastReverbParams.width)
    {
        reverb.setParameters (params);
        lastReverbParams = params;
        reverbParamsValid = true;
    }

    const float targetPreDelayMs = juce::jlimit (0.0f, 200.0f, getParam (3).get());
    preDelaySmoothed.setTargetValue (targetPreDelayMs * 0.001f * (float) currentSampleRate);

    const int ringSize = (int) preDelayLeft.size();
    if (ringSize > 1)
    {
        for (int i = 0; i < numSamples; ++i)
        {
            const float delaySamples = preDelaySmoothed.getNextValue();
            preDelayLeft[(size_t) preDelayWritePos] = left[i];
            preDelayRight[(size_t) preDelayWritePos] = right[i];

            left[i] = readPreDelay (preDelayLeft, delaySamples);
            right[i] = readPreDelay (preDelayRight, delaySamples);

            preDelayWritePos = (preDelayWritePos + 1) % ringSize;
        }
    }

    reverb.processStereo (left, right, numSamples);

    toneSmoothed.setTargetValue (juce::jlimit (300.0f, 18000.0f, getParam (4).get()));
    const float toneHz = toneSmoothed.skip (numSamples);
    toneCoeff = 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi * toneHz / (float) currentSampleRate);
    toneCoeff = juce::jlimit (0.0001f, 1.0f, toneCoeff);

    for (int i = 0; i < numSamples; ++i)
    {
        toneStateL += toneCoeff * (left[i] - toneStateL);
        toneStateR += toneCoeff * (right[i] - toneStateR);
        left[i] = toneStateL;
        right[i] = toneStateR;
    }

    if (numChannels == 1)
        for (int i = 0; i < numSamples; ++i)
            left[i] = 0.5f * (left[i] + right[i]);
}

} // namespace audyo
