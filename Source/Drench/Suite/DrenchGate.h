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
        for (size_t i = 0; i < audioSplit.size(); ++i)
        {
            const double hz = juce::jmin (currentSampleRate * 0.45, crossoverHz[i]);
            audioSplit[i].setLowPass (currentSampleRate, hz);
            detectorSplit[i].setLowPass (currentSampleRate, hz);
        }
        powerCoef = (float) std::exp (-1.0 / (currentSampleRate * 0.015));
        noiseDown = (float) std::exp (-1.0 / (currentSampleRate * 0.15));
        noiseUp = (float) std::exp (-1.0 / (currentSampleRate * 1.5));
        openCoef = (float) std::exp (-1.0 / (currentSampleRate * 0.005));
        closeCoef = (float) std::exp (-1.0 / (currentSampleRate * 0.09));
        reset();
    }

    void reset()
    {
        scHpf.reset();
        for (auto& f : audioSplit) f.reset();
        for (auto& f : detectorSplit) f.reset();
        bandPower.fill (0); noisePower.fill (0); bandGain.fill (1);
        learned.fill (false); noiseModeActive = false;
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

        if (params.noiseReduction)
        {
            if (! noiseModeActive) { reset(); noiseModeActive = true; }
            processNoise (buffer, params, sidechain);
            return;
        }
        if (noiseModeActive) reset();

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
    // Complementary low-pass differences sum back to the original signal.
    // A slowly rising noise estimate follows stationary material in each band.
    void processNoise (juce::AudioBuffer<float>& buffer, const GateParams& p,
                       const juce::AudioBuffer<float>* sidechain)
    {
        const int channels = juce::jmin (2, buffer.getNumChannels());
        const bool external = p.useSidechain && sidechain != nullptr
            && sidechain->getNumChannels() > 0 && sidechain->getNumSamples() >= buffer.getNumSamples();
        const float amount = juce::jlimit (0.0f, 1.0f, p.reduction * 0.01f);
        float inputEnergy = 0, outputEnergy = 0;
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            float audio[2][bandCount] {}, detect[2][bandCount] {};
            for (int ch = 0; ch < channels; ++ch)
            {
                const float x = buffer.getSample (ch, i);
                const float d = external ? sidechain->getSample (juce::jmin (ch, sidechain->getNumChannels() - 1), i) : x;
                float prev = 0, prevD = 0;
                for (size_t k = 0; k < audioSplit.size(); ++k)
                {
                    const float lo = audioSplit[k].process (ch, x);
                    const float ld = detectorSplit[k].process (ch, d);
                    audio[ch][k] = lo - prev; detect[ch][k] = ld - prevD;
                    prev = lo; prevD = ld;
                }
                audio[ch][bandCount - 1] = x - prev;
                detect[ch][bandCount - 1] = d - prevD;
            }
            for (size_t k = 0; k < bandCount; ++k)
            {
                float power = 0;
                for (int ch = 0; ch < channels; ++ch) power += detect[ch][k] * detect[ch][k];
                power /= (float) channels;
                bandPower[k] = power + powerCoef * (bandPower[k] - power);
                if (! learned[k] && bandPower[k] > 1.0e-12f)
                {
                    noisePower[k] = bandPower[k]; learned[k] = true;
                }
                const float c = bandPower[k] < noisePower[k] ? noiseDown : noiseUp;
                noisePower[k] = bandPower[k] + c * (noisePower[k] - bandPower[k]);
                const float snr = noisePower[k] / juce::jmax (1.0e-12f, bandPower[k]);
                const float wiener = std::sqrt (juce::jmax (0.01f, 1.0f - 2.0f * snr));
                const float target = 1.0f - amount * (1.0f - wiener);
                const float g = target > bandGain[k] ? openCoef : closeCoef;
                bandGain[k] = target + g * (bandGain[k] - target);
            }
            for (int ch = 0; ch < channels; ++ch)
            {
                float y = 0;
                for (size_t k = 0; k < bandCount; ++k) y += audio[ch][k] * bandGain[k];
                const float x = buffer.getSample (ch, i);
                inputEnergy += x * x;
                if (amount == 0) y = x;
                outputEnergy += y * y;
                buffer.setSample (ch, i, y);
            }
        }
        gainReductionDb.store (juce::jmax (0.0f, 10.0f * std::log10 (
            (inputEnergy + 1.0e-12f) / (outputEnergy + 1.0e-12f))));
    }

    static constexpr size_t bandCount = 12;
    inline static constexpr std::array<double, bandCount - 1> crossoverHz
        { 70, 120, 200, 330, 550, 900, 1500, 2500, 4200, 7000, 11500 };
    std::array<dsp::Biquad, bandCount - 1> audioSplit, detectorSplit;
    std::array<float, bandCount> bandPower {}, noisePower {}, bandGain {};
    std::array<bool, bandCount> learned {};
    float powerCoef = 0, noiseDown = 0, noiseUp = 0, openCoef = 0, closeCoef = 0;
    bool noiseModeActive = false;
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
