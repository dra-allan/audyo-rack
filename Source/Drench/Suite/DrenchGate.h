#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <cmath>
#include "../DrenchDsp.h"
#include "SuiteParams.h"

namespace drench
{

/** Gate / expander with sidechain high-pass, hysteresis, hold and range.

    Detection is linked across channels. The gate opens above the threshold,
    stays open for the hold time after the level drops 3 dB below it, then
    closes to the range gain. Gain moves with separate attack (opening) and
    release (closing) time constants. No lookahead, so no latency. Mono-safe.

    DrenchEngine, and add a case to Engine::processModule. */
class GateModule
{
public:
    void prepare (double sampleRate, int maximumBlockSize)
    {
        juce::ignoreUnused (maximumBlockSize);
        currentSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
        detectorDecay = (float) std::exp (-1.0 / (0.005 * currentSampleRate));
        lastHpf = -1.0f;
        reset();
    }

    void reset()
    {
        scHpf.reset();
        detector = 0.0f;
        gain = 1.0f;
        holdCounter = 0;
        isOpen = true;
        gainReductionDb.store (0.0f);
    }

    float getGainReductionDb() const noexcept { return gainReductionDb.load(); }

    void process (juce::AudioBuffer<float>& buffer, const GateParams& params, const juce::AudioBuffer<float>* sidechain = nullptr)
    {
        const int numChannels = juce::jmin (2, buffer.getNumChannels());
        const int numSamples = buffer.getNumSamples();

        if (numChannels == 0 || numSamples == 0)
            return;

        float* data[2] { buffer.getWritePointer (0),
                         numChannels > 1 ? buffer.getWritePointer (1) : nullptr };

        const bool useHpf = params.scHpfHz > 20.5f;

        if (useHpf && params.scHpfHz != lastHpf)
        {
            scHpf.setHighPass (currentSampleRate, (double) params.scHpfHz, 0.70710678);
            lastHpf = params.scHpfHz;
        }

        const auto openThreshold = dsp::dbToGain (params.thresholdDb);
        const auto closeThreshold = dsp::dbToGain (params.thresholdDb - 3.0f);
        const auto rangeGain = dsp::dbToGain (juce::jmin (0.0f, params.rangeDb));

        const auto attackSeconds = juce::jmax (0.00005f, params.attackMs * 0.001f);
        const auto releaseSeconds = juce::jmax (0.001f, params.releaseMs * 0.001f);
        const auto attackCoef = std::exp (-1.0f / (attackSeconds * (float) currentSampleRate));
        const auto releaseCoef = std::exp (-1.0f / (releaseSeconds * (float) currentSampleRate));
        const int holdSamples = juce::jmax (0, (int) (params.holdMs * 0.001f * (float) currentSampleRate));

        for (int i = 0; i < numSamples; ++i)
        {
            float level = 0.0f;

            for (int ch = 0; ch < numChannels; ++ch)
            {
                const auto scChannels = sidechain != nullptr ? sidechain->getNumChannels() : 0;
                auto s = ! params.useSidechain ? data[ch][i]
                    : (scChannels > 0 && i < sidechain->getNumSamples()
                        ? sidechain->getSample (juce::jmin (ch, scChannels - 1), i) : 0.0f);

                if (useHpf)
                    s = scHpf.process (ch, s);

                level = juce::jmax (level, std::abs (s));
            }

            detector = juce::jmax (level, detector * detectorDecay);

            if (detector >= openThreshold)
            {
                isOpen = true;
                holdCounter = holdSamples;
            }
            else if (detector < closeThreshold)
            {
                if (holdCounter > 0)
                    --holdCounter;
                else
                    isOpen = false;
            }
            else if (isOpen)
            {
                holdCounter = holdSamples;   // inside the hysteresis band: stay open
            }

            const auto target = isOpen ? 1.0f : rangeGain;
            const auto coef = target > gain ? attackCoef : releaseCoef;
            gain = target + coef * (gain - target);

            data[0][i] *= gain;

            if (data[1] != nullptr)
                data[1][i] *= gain;
        }

        gainReductionDb.store (gain > 1.0e-6f ? -dsp::gainToDb (gain) : 120.0f);
    }

private:
    dsp::Biquad scHpf;
    std::atomic<float> gainReductionDb { 0.0f };
    double currentSampleRate = 48000.0;
    float detectorDecay = 0.99f;
    float detector = 0.0f;
    float gain = 1.0f;
    float lastHpf = -1.0f;
    int holdCounter = 0;
    bool isOpen = true;
};

} // namespace drench
