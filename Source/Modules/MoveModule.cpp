#include "MoveModule.h"
#include <cmath>

namespace audyo
{

namespace
{
constexpr float kSmoothingSeconds = 0.02f;
constexpr float kGainSmoothingSeconds = 0.003f;
}

MoveModule::MoveModule()
{
    addParam ({ "rate", "RATE", 0.05f, 10.0f, 0.4f, 0.0f, 1.0f, "Hz", {} });
    addParam ({ "depth", "DEPTH", 0.0f, 1.0f, 0.5f, 0.0f, 0.0f, "%", {} });
    addParam ({ "shape", "SHAPE", 0.0f, 3.0f, 0.0f, 1.0f, 0.0f, {},
                juce::StringArray { "SINE", "TRI", "SQUARE", "SAW" } });
    addParam ({ "stereo", "STEREO", 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, "%", {} });
}

float MoveModule::wave (int shape, float p) noexcept
{
    p -= std::floor (p);

    switch (shape)
    {
        case 0: return std::sin (p * juce::MathConstants<float>::twoPi);
        case 1: return p < 0.5f ? (4.0f * p - 1.0f) : (3.0f - 4.0f * p);
        case 2: return p < 0.5f ? 1.0f : -1.0f;
        default: return 2.0f * p - 1.0f;
    }
}

void MoveModule::prepare (double sampleRate, int)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;

    rateSmoothed.reset (currentSampleRate, kSmoothingSeconds);
    depthSmoothed.reset (currentSampleRate, kSmoothingSeconds);
    stereoSmoothed.reset (currentSampleRate, kSmoothingSeconds);

    gainSmoothCoeff = 1.0f - std::exp (-1.0f / (kGainSmoothingSeconds * (float) currentSampleRate));

    reset();
}

void MoveModule::reset()
{
    rateSmoothed.setCurrentAndTargetValue (juce::jlimit (0.05f, 10.0f, getParam (0).get()));
    depthSmoothed.setCurrentAndTargetValue (juce::jlimit (0.0f, 1.0f, getParam (1).get()));
    stereoSmoothed.setCurrentAndTargetValue (juce::jlimit (0.0f, 1.0f, getParam (3).get()));
    phase = 0.0;
    gainSmoothL = 1.0f;
    gainSmoothR = 1.0f;
}

void MoveModule::process (juce::AudioBuffer<float>& buffer, const ProcessContext&)
{
    const int numChannels = juce::jmin (2, buffer.getNumChannels());
    const int numSamples = buffer.getNumSamples();
    if (numChannels <= 0 || numSamples <= 0)
        return;

    const int shape = getParam (2).getChoiceIndex();
    rateSmoothed.setTargetValue (juce::jlimit (0.05f, 10.0f, getParam (0).get()));
    depthSmoothed.setTargetValue (juce::jlimit (0.0f, 1.0f, getParam (1).get()));
    stereoSmoothed.setTargetValue (juce::jlimit (0.0f, 1.0f, getParam (3).get()));

    float* left = buffer.getWritePointer (0);
    float* right = numChannels > 1 ? buffer.getWritePointer (1) : nullptr;

    for (int i = 0; i < numSamples; ++i)
    {
        const float rate = rateSmoothed.getNextValue();
        const float depth = depthSmoothed.getNextValue();
        const float stereo = stereoSmoothed.getNextValue();

        const float lfoL = wave (shape, (float) phase);
        const float stereoOffset = 0.5f * stereo;
        const float lfoR = wave (shape, (float) (phase + stereoOffset));

        const float targetL = 1.0f - depth * (0.5f - 0.5f * lfoL);
        const float targetR = 1.0f - depth * (0.5f - 0.5f * lfoR);

        gainSmoothL += gainSmoothCoeff * (targetL - gainSmoothL);
        gainSmoothR += gainSmoothCoeff * (targetR - gainSmoothR);

        left[i] *= gainSmoothL;
        if (right != nullptr)
            right[i] *= gainSmoothR;

        phase += (double) rate / currentSampleRate;
        if (phase >= 1.0)
            phase -= std::floor (phase);
    }
}

} // namespace audyo
