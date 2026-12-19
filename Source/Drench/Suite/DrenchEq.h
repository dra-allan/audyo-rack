#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>
#include "../DrenchDsp.h"
#include "SuiteParams.h"

namespace drench
{

/** 6-band channel EQ: HP / low shelf / bell 1 / bell 2 / high shelf / LP.

    HP and LP are Butterworth cascades of 2nd-order sections (12..48 dB/oct).
    Shelves and bells are RBJ cookbook biquads. Coefficients are recomputed
    only when a band changed. Uses the channel index of dsp::Biquad (0 and 1),
    and never aliases right to left, so mono buffers are safe.

    Not compiled yet: include from DrenchModules.h, add an EqModule member to
    DrenchEngine, and add a case to Engine::processModule. */
class EqModule
{
public:
    void prepare (double sampleRate, int maximumBlockSize)
    {
        juce::ignoreUnused (maximumBlockSize);
        currentSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
        outGain.reset (currentSampleRate, 0.02);
        outGain.setCurrentAndTargetValue (1.0f);
        coefficientsValid = false;
        reset();
    }

    void reset()
    {
        for (auto& f : highPass)
            f.reset();

        for (auto& f : lowPass)
            f.reset();

        lowShelf.reset();
        bell1.reset();
        bell2.reset();
        highShelf.reset();
    }

    void process (juce::AudioBuffer<float>& buffer, const EqParams& params)
    {
        const int numChannels = juce::jmin (2, buffer.getNumChannels());
        const int numSamples = buffer.getNumSamples();

        if (numChannels == 0 || numSamples == 0)
            return;

        updateCoefficients (params);

        const bool hpOn = params.hp.on;
        const bool lsOn = params.lowShelf.on;
        const bool b1On = params.bell1.on;
        const bool b2On = params.bell2.on;
        const bool hsOn = params.highShelf.on;
        const bool lpOn = params.lp.on;

        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto* x = buffer.getWritePointer (ch);

            for (int i = 0; i < numSamples; ++i)
            {
                auto s = x[i];

                if (hpOn)
                    for (int k = 0; k < hpStages; ++k)
                        s = highPass[(size_t) k].process (ch, s);

                if (lsOn) s = lowShelf.process (ch, s);
                if (b1On) s = bell1.process (ch, s);
                if (b2On) s = bell2.process (ch, s);
                if (hsOn) s = highShelf.process (ch, s);

                if (lpOn)
                    for (int k = 0; k < lpStages; ++k)
                        s = lowPass[(size_t) k].process (ch, s);

                x[i] = s;
            }
        }

        outGain.setTargetValue (dsp::dbToGain (params.outGainDb));

        if (outGain.isSmoothing())
        {
            float* d[2] { buffer.getWritePointer (0),
                          numChannels > 1 ? buffer.getWritePointer (1) : nullptr };

            for (int i = 0; i < numSamples; ++i)
            {
                const auto g = outGain.getNextValue();
                d[0][i] *= g;

                if (d[1] != nullptr)
                    d[1][i] *= g;
            }
        }
        else if (std::abs (outGain.getTargetValue() - 1.0f) > 1.0e-6f)
        {
            buffer.applyGain (outGain.getTargetValue());
        }
    }

private:
    static bool sameBand (const EqBandParams& a, const EqBandParams& b) noexcept
    {
        return a.freq == b.freq && a.gainDb == b.gainDb && a.q == b.q
            && a.slopeDbPerOct == b.slopeDbPerOct;
    }

    static void setCoeffs (dsp::Biquad& f, double b0, double b1, double b2,
                           double a0, double a1, double a2) noexcept
    {
        f.b0 = b0 / a0;
        f.b1 = b1 / a0;
        f.b2 = b2 / a0;
        f.a1 = a1 / a0;
        f.a2 = a2 / a0;
    }

    void updateCoefficients (const EqParams& p)
    {
        const bool force = ! coefficientsValid;

        if (force || ! sameBand (p.hp, cached.hp))
            hpStages = designCascade (highPass, p.hp, true);

        if (force || ! sameBand (p.lp, cached.lp))
            lpStages = designCascade (lowPass, p.lp, false);

        if (force || ! sameBand (p.lowShelf, cached.lowShelf))   designShelf (lowShelf, p.lowShelf, false);
        if (force || ! sameBand (p.highShelf, cached.highShelf)) designShelf (highShelf, p.highShelf, true);
        if (force || ! sameBand (p.bell1, cached.bell1))         designBell (bell1, p.bell1);
        if (force || ! sameBand (p.bell2, cached.bell2))         designBell (bell2, p.bell2);

        // Clear filter memory when a band is switched on so stale state cannot ring.
        if (p.hp.on && ! cached.hp.on)                 for (auto& f : highPass) f.reset();
        if (p.lp.on && ! cached.lp.on)                 for (auto& f : lowPass) f.reset();
        if (p.lowShelf.on && ! cached.lowShelf.on)     lowShelf.reset();
        if (p.bell1.on && ! cached.bell1.on)           bell1.reset();
        if (p.bell2.on && ! cached.bell2.on)           bell2.reset();
        if (p.highShelf.on && ! cached.highShelf.on)   highShelf.reset();

        cached = p;
        coefficientsValid = true;
    }

    int designCascade (std::array<dsp::Biquad, 4>& stages, const EqBandParams& band, bool isHighPass)
    {
        const int n = juce::jlimit (1, 4, band.slopeDbPerOct / 12);

        for (int k = 0; k < 4; ++k)
        {
            auto& stage = stages[(size_t) k];

            if (k >= n)
            {
                stage.reset();
                continue;
            }

            // Butterworth of order 2n: Q_k = 1 / (2 sin((2k+1) pi / (4n)))
            const auto q = 1.0 / (2.0 * std::sin (juce::MathConstants<double>::pi
                                                   * (double) (2 * k + 1) / (double) (4 * n)));

            if (isHighPass)
                stage.setHighPass (currentSampleRate, (double) band.freq, q);
            else
                stage.setLowPass (currentSampleRate, (double) band.freq, q);
        }

        return n;
    }

    double omega (float freq) const noexcept
    {
        return 2.0 * juce::MathConstants<double>::pi
             * juce::jlimit (10.0, currentSampleRate * 0.49, (double) freq) / currentSampleRate;
    }

    void designBell (dsp::Biquad& f, const EqBandParams& b) const noexcept
    {
        const auto A = std::pow (10.0, (double) b.gainDb / 40.0);
        const auto w0 = omega (b.freq);
        const auto cosW = std::cos (w0);
        const auto alpha = std::sin (w0) / (2.0 * juce::jmax (0.05, (double) b.q));

        setCoeffs (f, 1.0 + alpha * A, -2.0 * cosW, 1.0 - alpha * A,
                      1.0 + alpha / A, -2.0 * cosW, 1.0 - alpha / A);
    }

    void designShelf (dsp::Biquad& f, const EqBandParams& b, bool high) const noexcept
    {
        const auto A = std::pow (10.0, (double) b.gainDb / 40.0);
        const auto w0 = omega (b.freq);
        const auto cosW = std::cos (w0);
        const auto alpha = std::sin (w0) / (2.0 * juce::jmax (0.05, (double) b.q));
        const auto beta = 2.0 * std::sqrt (A) * alpha;

        if (! high)
            setCoeffs (f,
                       A * ((A + 1.0) - (A - 1.0) * cosW + beta),
                       2.0 * A * ((A - 1.0) - (A + 1.0) * cosW),
                       A * ((A + 1.0) - (A - 1.0) * cosW - beta),
                       (A + 1.0) + (A - 1.0) * cosW + beta,
                       -2.0 * ((A - 1.0) + (A + 1.0) * cosW),
                       (A + 1.0) + (A - 1.0) * cosW - beta);
        else
            setCoeffs (f,
                       A * ((A + 1.0) + (A - 1.0) * cosW + beta),
                       -2.0 * A * ((A - 1.0) + (A + 1.0) * cosW),
                       A * ((A + 1.0) + (A - 1.0) * cosW - beta),
                       (A + 1.0) - (A - 1.0) * cosW + beta,
                       2.0 * ((A - 1.0) - (A + 1.0) * cosW),
                       (A + 1.0) - (A - 1.0) * cosW - beta);
    }

    std::array<dsp::Biquad, 4> highPass, lowPass;
    dsp::Biquad lowShelf, bell1, bell2, highShelf;
    int hpStages = 1;
    int lpStages = 1;

    EqParams cached;
    bool coefficientsValid = false;
    juce::SmoothedValue<float> outGain;
    double currentSampleRate = 48000.0;
};

} // namespace drench
