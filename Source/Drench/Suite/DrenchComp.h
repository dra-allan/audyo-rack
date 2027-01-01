#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <cmath>
#include "../DrenchDsp.h"
#include "SuiteParams.h"

namespace drench
{

/** Feed-forward compressor: peak or RMS detection, soft knee, stereo-linked
    detection, sidechain high-pass, parallel mix and makeup gain.

    Gain reduction is smoothed in the dB domain (attack when reduction is
    increasing, release when it is falling). No lookahead, so no latency.
    Mono-safe: loops over channels instead of aliasing right to left.

    DrenchEngine, and add a case to Engine::processModule. */
class CompModule
{
public:
    void prepare (double sampleRate, int maximumBlockSize)
    {
        juce::ignoreUnused (maximumBlockSize);
        currentSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
        rmsCoefficient = (float) std::exp (-1.0 / (0.010 * currentSampleRate));
        mix.reset (currentSampleRate, 0.02);
        mix.setCurrentAndTargetValue (1.0f);
        lastHpf = -1.0f;
        reset();
    }

    void reset()
    {
        scHpf.reset();
        reductionEnvDb = 0.0f;
        meanSquare = 0.0f;
        gainReductionDb.store (0.0f);
    }

    float getGainReductionDb() const noexcept { return gainReductionDb.load(); }

    void process (juce::AudioBuffer<float>& buffer, const CompParams& params, const juce::AudioBuffer<float>* sidechain = nullptr)
    {
        const int numChannels = juce::jmin (2, buffer.getNumChannels());
        const int numSamples = buffer.getNumSamples();

        if (numChannels == 0 || numSamples == 0)
            return;

        float* data[2] { buffer.getWritePointer (0),
                         numChannels > 1 ? buffer.getWritePointer (1) : nullptr };

        const bool external = params.useSidechain && sidechain != nullptr
            && sidechain->getNumChannels() > 0 && sidechain->getNumSamples() >= numSamples;
        const bool useHpf = params.scHpfHz > 20.5f;

        if (useHpf && params.scHpfHz != lastHpf)
        {
            scHpf.setHighPass (currentSampleRate, (double) params.scHpfHz, 0.70710678);
            lastHpf = params.scHpfHz;
        }

        const auto attackSeconds = juce::jmax (0.00005f, params.attackMs * 0.001f);
        const auto releaseSeconds = juce::jmax (0.001f, params.releaseMs * 0.001f);
        const auto attackCoef = std::exp (-1.0f / (attackSeconds * (float) currentSampleRate));
        const auto releaseCoef = std::exp (-1.0f / (releaseSeconds * (float) currentSampleRate));

        const bool fet = params.model != 0;
        constexpr float ratios[] { 4.0f, 8.0f, 12.0f, 20.0f, 12.0f };
        const int mode = juce::jlimit (0, 4, params.ratioMode);
        const float ratio = fet ? ratios[mode] : params.ratio;
        const auto slope = 1.0f - 1.0f / juce::jmax (1.0f, ratio);
        const auto knee = fet ? (mode == 4 ? 2.0f : 0.5f) : juce::jmax (0.0f, params.kneeDb);
        const auto threshold = fet ? -18.0f : params.thresholdDb;
        const float inputGain = fet ? dsp::dbToGain (params.inputDb) : 1.0f;
        const auto makeupGain = dsp::dbToGain (params.makeupDb + (params.autoMakeup ? -threshold * slope * 0.35f : 0.0f));
        const float color = params.model == 2 ? 1.8f : 1.1f;

        mix.setTargetValue (juce::jlimit (0.0f, 1.0f, params.mixPct * 0.01f));

        float maxReduction = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            // Linked detector: loudest channel after the sidechain filter.
            float level = 0.0f;

            for (int ch = 0; ch < numChannels; ++ch)
            {
                auto s = external ? sidechain->getSample (juce::jmin (ch, sidechain->getNumChannels() - 1), i) : data[ch][i];

                if (fet) s *= inputGain;
                if (useHpf)
                    s = scHpf.process (ch, s);

                level = juce::jmax (level, std::abs (s));
            }

            float detected = level;

            if (params.rmsDetect)
            {
                meanSquare = rmsCoefficient * meanSquare + (1.0f - rmsCoefficient) * level * level;
                detected = std::sqrt (meanSquare);
            }

            const auto levelDb = detected > 1.0e-6f ? 20.0f * std::log10 (detected) : -120.0f;
            const auto over = levelDb - threshold;

            float target = 0.0f;

            if (2.0f * over < -knee)
                target = 0.0f;
            else if (knee > 0.0f && 2.0f * std::abs (over) <= knee)
            {
                const auto x = over + knee * 0.5f;
                target = slope * x * x / (2.0f * knee);
            }
            else
                target = slope * over;

            if (target > reductionEnvDb)
                reductionEnvDb = attackCoef * reductionEnvDb + (1.0f - attackCoef) * target;
            else
                reductionEnvDb = releaseCoef * reductionEnvDb + (1.0f - releaseCoef) * target;

            if (reductionEnvDb < 1.0e-5f && target <= 0.0f)
                reductionEnvDb = 0.0f;

            maxReduction = juce::jmax (maxReduction, reductionEnvDb);

            const auto gain = (reductionEnvDb > 1.0e-4f ? dsp::dbToGain (-reductionEnvDb) : 1.0f) * makeupGain;
            const auto m = mix.getNextValue();
            const auto applied = 1.0f - m + m * gain;
            for (int ch = 0; ch < numChannels; ++ch)
            {
                const float dry = data[ch][i];
                if (fet)
                {
                    const float driven = dry * inputGain;
                    const float colored = std::tanh (color * driven) / color;
                    data[ch][i] = dry * (1.0f - m) + colored * m * gain;
                }
                else data[ch][i] *= applied;
            }
        }

        gainReductionDb.store (maxReduction);
    }

private:
    dsp::Biquad scHpf;
    juce::SmoothedValue<float> mix;
    std::atomic<float> gainReductionDb { 0.0f };
    double currentSampleRate = 48000.0;
    float rmsCoefficient = 0.998f;
    float reductionEnvDb = 0.0f;
    float meanSquare = 0.0f;
    float lastHpf = -1.0f;
};

} // namespace drench
