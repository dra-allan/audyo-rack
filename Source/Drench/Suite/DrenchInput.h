#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include "../DrenchDsp.h"
#include "SuiteParams.h"

namespace drench
{

/** Channel strip front end: optional mono sum, polarity, gain and pan.

    Pan uses an equal-power law scaled so the centre position is unity gain.
    All gains are smoothed over 20 ms (a polarity flip sweeps through zero over
    the same time, so it does not click). On a mono buffer pan and mono are
    skipped. Place it first in the chain.

    Not compiled yet: include from DrenchModules.h, add an InputModule member to
    DrenchEngine, and add a case to Engine::processModule. */
class InputModule
{
public:
    void prepare (double sampleRate, int maximumBlockSize)
    {
        juce::ignoreUnused (maximumBlockSize);
        const auto sr = sampleRate > 0.0 ? sampleRate : 48000.0;

        for (auto* s : { &gain, &panL, &panR })
        {
            s->reset (sr, 0.02);
            s->setCurrentAndTargetValue (1.0f);
        }
    }

    void reset() {}

    void process (juce::AudioBuffer<float>& buffer, const InputParams& params)
    {
        const int numChannels = juce::jmin (2, buffer.getNumChannels());
        const int numSamples = buffer.getNumSamples();

        if (numChannels == 0 || numSamples == 0)
            return;

        const auto pan = juce::jlimit (-1.0f, 1.0f, params.pan * 0.01f);
        const auto angle = (pan + 1.0f) * 0.25f * juce::MathConstants<float>::pi;

        gain.setTargetValue (dsp::dbToGain (params.gainDb) * (params.invert ? -1.0f : 1.0f));
        panL.setTargetValue (std::cos (angle) * juce::MathConstants<float>::sqrt2);
        panR.setTargetValue (std::sin (angle) * juce::MathConstants<float>::sqrt2);

        auto* left = buffer.getWritePointer (0);

        if (numChannels == 1)
        {
            for (int i = 0; i < numSamples; ++i)
            {
                const auto g = gain.getNextValue();
                panL.skip (1);
                panR.skip (1);
                left[i] *= g;
            }

            return;
        }

        auto* right = buffer.getWritePointer (1);

        for (int i = 0; i < numSamples; ++i)
        {
            const auto g = gain.getNextValue();
            const auto pl = panL.getNextValue();
            const auto pr = panR.getNextValue();

            auto l = left[i];
            auto r = right[i];

            if (params.mono)
            {
                l = r = 0.5f * (l + r);
            }

            left[i] = l * g * pl;
            right[i] = r * g * pr;
        }
    }

private:
    juce::SmoothedValue<float> gain, panL, panR;
};

} // namespace drench
