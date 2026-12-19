#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <cmath>
#include "../DrenchDsp.h"
#include "SuiteParams.h"

namespace drench
{

/** Split-band de-esser.

    A band-pass filter isolates the sibilance region around the chosen frequency.
    Only that band is compressed (threshold, ratio, attack, release); everything
    outside it is untouched, so the rest of the voice keeps its level. Detection
    is linked across channels. Output = input + mix * band * (gain - 1), which is
    exactly "compress the band and add it back" because input - band is the
    complement. No lookahead, so no latency. Mono-safe.

    DrenchEngine, and add a case to Engine::processModule. */
class DeEsserModule
{
public:
    void prepare (double sampleRate, int maximumBlockSize)
    {
        juce::ignoreUnused (maximumBlockSize);
        currentSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
        detectorDecay = (float) std::exp (-1.0 / (0.0005 * currentSampleRate));
        lastFreq = -1.0f;
        reset();
    }

    void reset()
    {
        bandPass.reset();
        detectorBandPass.reset();
        detector = 0.0f;
        reductionEnvDb = 0.0f;
        gainReductionDb.store (0.0f);
    }

    float getGainReductionDb() const noexcept { return gainReductionDb.load(); }

    void process (juce::AudioBuffer<float>& buffer, const DeEsserParams& params, const juce::AudioBuffer<float>* sidechain = nullptr)
    {
        const int numChannels = juce::jmin (2, buffer.getNumChannels());
        const int numSamples = buffer.getNumSamples();

        if (numChannels == 0 || numSamples == 0)
            return;

        float* data[2] { buffer.getWritePointer (0),
                         numChannels > 1 ? buffer.getWritePointer (1) : nullptr };

        if (params.freqHz != lastFreq)
        {
            designBandPass (params.freqHz);
            lastFreq = params.freqHz;
        }

        const auto attackSeconds = juce::jmax (0.00005f, params.attackMs * 0.001f);
        const auto releaseSeconds = juce::jmax (0.001f, params.releaseMs * 0.001f);
        const auto attackCoef = std::exp (-1.0f / (attackSeconds * (float) currentSampleRate));
        const auto releaseCoef = std::exp (-1.0f / (releaseSeconds * (float) currentSampleRate));
        const auto slope = 1.0f - 1.0f / juce::jmax (1.0f, params.ratio);
        const auto mix = juce::jlimit (0.0f, 1.0f, params.mixPct * 0.01f);

        float maxReduction = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            float band[2] { 0.0f, 0.0f };
            float level = 0.0f;

            for (int ch = 0; ch < numChannels; ++ch)
            {
                band[ch] = bandPass.process (ch, data[ch][i]);
                auto detection = band[ch];
                if (params.useSidechain)
                {
                    const auto scChannels = sidechain != nullptr ? sidechain->getNumChannels() : 0;
                    const auto input = scChannels > 0 && i < sidechain->getNumSamples()
                        ? sidechain->getSample (juce::jmin (ch, scChannels - 1), i) : 0.0f;
                    detection = detectorBandPass.process (ch, input);
                }
                level = juce::jmax (level, std::abs (detection));
            }

            detector = juce::jmax (level, detector * detectorDecay);

            const auto levelDb = detector > 1.0e-6f ? 20.0f * std::log10 (detector) : -120.0f;
            const auto over = levelDb - params.thresholdDb;
            const auto target = over > 0.0f ? over * slope : 0.0f;

            if (target > reductionEnvDb)
                reductionEnvDb = attackCoef * reductionEnvDb + (1.0f - attackCoef) * target;
            else
                reductionEnvDb = releaseCoef * reductionEnvDb + (1.0f - releaseCoef) * target;

            if (reductionEnvDb < 1.0e-5f && target <= 0.0f)
                reductionEnvDb = 0.0f;

            maxReduction = juce::jmax (maxReduction, reductionEnvDb);

            const auto gain = reductionEnvDb > 1.0e-4f ? dsp::dbToGain (-reductionEnvDb) : 1.0f;
            const auto delta = mix * (gain - 1.0f);

            for (int ch = 0; ch < numChannels; ++ch)
                data[ch][i] += band[ch] * delta;
        }

        gainReductionDb.store (maxReduction);
    }

private:
    /** RBJ band-pass, constant 0 dB peak gain. */
    void designBandPass (float freq)
    {
        constexpr double q = 1.2;
        const auto w0 = 2.0 * juce::MathConstants<double>::pi
                      * juce::jlimit (200.0, currentSampleRate * 0.45, (double) freq) / currentSampleRate;
        const auto cosW = std::cos (w0);
        const auto alpha = std::sin (w0) / (2.0 * q);
        const auto a0 = 1.0 + alpha;

        bandPass.b0 = alpha / a0;
        bandPass.b1 = 0.0;
        bandPass.b2 = -alpha / a0;
        bandPass.a1 = (-2.0 * cosW) / a0;
        bandPass.a2 = (1.0 - alpha) / a0;
        detectorBandPass.b0 = bandPass.b0;
        detectorBandPass.b1 = bandPass.b1;
        detectorBandPass.b2 = bandPass.b2;
        detectorBandPass.a1 = bandPass.a1;
        detectorBandPass.a2 = bandPass.a2;
    }

    dsp::Biquad bandPass, detectorBandPass;
    std::atomic<float> gainReductionDb { 0.0f };
    double currentSampleRate = 48000.0;
    float detectorDecay = 0.99f;
    float detector = 0.0f;
    float reductionEnvDb = 0.0f;
    float lastFreq = -1.0f;
};

} // namespace drench
