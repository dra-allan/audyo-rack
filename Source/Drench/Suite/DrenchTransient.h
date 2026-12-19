#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include "../DrenchDsp.h"
#include "SuiteParams.h"

namespace drench
{

/** Level-independent transient shaper (differential envelope).

    A fast and a slow envelope follower track the linked input level. While the
    fast envelope is above the slow one (onset) the ATTACK control applies; while
    it is below (decay tail) the SUSTAIN control applies. Both work on the dB
    difference between the followers, so the effect does not depend on how loud
    the source is. No lookahead, so no latency. Mono-safe.

    Not compiled yet: include from DrenchModules.h, add a TransientModule member
    to DrenchEngine, and add a case to Engine::processModule. */
class TransientModule
{
public:
    void prepare (double sampleRate, int maximumBlockSize)
    {
        juce::ignoreUnused (maximumBlockSize);
        currentSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
        fastAttack = coefficient (0.001);
        fastRelease = coefficient (0.030);
        slowAttack = coefficient (0.025);
        slowRelease = coefficient (0.120);
        gainSmooth = coefficient (0.0005);
        reset();
    }

    void reset()
    {
        fastEnv = 0.0f;
        slowEnv = 0.0f;
        smoothedGainDb = 0.0f;
    }

    void process (juce::AudioBuffer<float>& buffer, const TransientParams& params)
    {
        const int numChannels = juce::jmin (2, buffer.getNumChannels());
        const int numSamples = buffer.getNumSamples();

        if (numChannels == 0 || numSamples == 0)
            return;

        const auto attackAmount = juce::jlimit (-1.0f, 1.0f, params.attack * 0.01f);
        const auto sustainAmount = juce::jlimit (-1.0f, 1.0f, params.sustain * 0.01f);

        if (attackAmount == 0.0f && sustainAmount == 0.0f && std::abs (smoothedGainDb) < 1.0e-4f)
        {
            smoothedGainDb = 0.0f;
            return;
        }

        float* data[2] { buffer.getWritePointer (0),
                         numChannels > 1 ? buffer.getWritePointer (1) : nullptr };

        constexpr float strength = 0.6f;     // fraction of the dB difference applied at 100 %
        constexpr float maxBoostDb = 18.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            float level = std::abs (data[0][i]);

            if (data[1] != nullptr)
                level = juce::jmax (level, std::abs (data[1][i]));

            fastEnv = level + (level > fastEnv ? fastAttack : fastRelease) * (fastEnv - level);
            slowEnv = level + (level > slowEnv ? slowAttack : slowRelease) * (slowEnv - level);

            float targetDb = 0.0f;

            if (slowEnv > 1.0e-4f)
            {
                const auto diffDb = 20.0f * std::log10 (juce::jmax (fastEnv, 1.0e-5f) / slowEnv);

                targetDb = diffDb > 0.0f ? diffDb * attackAmount * strength
                                         : -diffDb * sustainAmount * strength;
                targetDb = juce::jlimit (-maxBoostDb, maxBoostDb, targetDb);
            }

            smoothedGainDb = targetDb + gainSmooth * (smoothedGainDb - targetDb);

            const auto gain = std::abs (smoothedGainDb) > 1.0e-4f ? dsp::dbToGain (smoothedGainDb) : 1.0f;

            data[0][i] *= gain;

            if (data[1] != nullptr)
                data[1][i] *= gain;
        }
    }

private:
    float coefficient (double seconds) const noexcept
    {
        return (float) std::exp (-1.0 / (seconds * currentSampleRate));
    }

    double currentSampleRate = 48000.0;
    float fastAttack = 0.9f, fastRelease = 0.99f, slowAttack = 0.99f, slowRelease = 0.999f;
    float gainSmooth = 0.9f;
    float fastEnv = 0.0f;
    float slowEnv = 0.0f;
    float smoothedGainDb = 0.0f;
};

} // namespace drench
