#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>
#include <vector>

namespace drench::dsp
{

constexpr float pi = juce::MathConstants<float>::pi;

inline float dbToGain (float db)
{
    return std::pow (10.0f, db / 20.0f);
}

inline float gainToDb (float gain)
{
    return 20.0f * std::log10 (juce::jmax (1.0e-9f, gain));
}

/** A small RBJ biquad with independent state for two channels. */
struct Biquad
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
    double z1[2] { 0.0, 0.0 };
    double z2[2] { 0.0, 0.0 };

    void reset() noexcept
    {
        z1[0] = z1[1] = z2[0] = z2[1] = 0.0;
    }

    float process (int channel, float input) noexcept
    {
        const auto x = (double) input;
        const auto y = b0 * x + z1[channel];
        z1[channel] = b1 * x - a1 * y + z2[channel];
        z2[channel] = b2 * x - a2 * y;
        return (float) y;
    }

    void setLowPass (double sampleRate, double frequency, double q = 0.70710678) noexcept
    {
        const auto w0 = 2.0 * juce::MathConstants<double>::pi * juce::jlimit (10.0, sampleRate * 0.49, frequency) / sampleRate;
        const auto cosW = std::cos (w0);
        const auto alpha = std::sin (w0) / (2.0 * juce::jmax (0.05, q));
        const auto a0 = 1.0 + alpha;
        b0 = ((1.0 - cosW) * 0.5) / a0;
        b1 = (1.0 - cosW) / a0;
        b2 = b0;
        a1 = (-2.0 * cosW) / a0;
        a2 = (1.0 - alpha) / a0;
    }

    void setHighPass (double sampleRate, double frequency, double q = 0.70710678) noexcept
    {
        const auto w0 = 2.0 * juce::MathConstants<double>::pi * juce::jlimit (10.0, sampleRate * 0.49, frequency) / sampleRate;
        const auto cosW = std::cos (w0);
        const auto alpha = std::sin (w0) / (2.0 * juce::jmax (0.05, q));
        const auto a0 = 1.0 + alpha;
        b0 = ((1.0 + cosW) * 0.5) / a0;
        b1 = -(1.0 + cosW) / a0;
        b2 = b0;
        a1 = (-2.0 * cosW) / a0;
        a2 = (1.0 - alpha) / a0;
    }

    void setHighShelf (double sampleRate, double frequency, double gainDb, double slope = 1.0) noexcept
    {
        const auto A = std::pow (10.0, gainDb / 40.0);
        const auto w0 = 2.0 * juce::MathConstants<double>::pi * juce::jlimit (10.0, sampleRate * 0.49, frequency) / sampleRate;
        const auto cosW = std::cos (w0);
        const auto alpha = std::sin (w0) * 0.5 * std::sqrt (juce::jmax (0.0001, (A + 1.0 / A) * (1.0 / slope - 1.0) + 2.0));
        const auto twoSqrtAAlpha = 2.0 * std::sqrt (A) * alpha;
        const auto a0 = (A + 1.0) - (A - 1.0) * cosW + twoSqrtAAlpha;
        b0 = A * ((A + 1.0) + (A - 1.0) * cosW + twoSqrtAAlpha) / a0;
        b1 = -2.0 * A * ((A - 1.0) + (A + 1.0) * cosW) / a0;
        b2 = A * ((A + 1.0) + (A - 1.0) * cosW - twoSqrtAAlpha) / a0;
        a1 = 2.0 * ((A - 1.0) - (A + 1.0) * cosW) / a0;
        a2 = ((A + 1.0) - (A - 1.0) * cosW - twoSqrtAAlpha) / a0;
    }

    void setLowShelf (double sampleRate, double frequency, double gainDb, double slope = 1.0) noexcept
    {
        const auto A = std::pow (10.0, gainDb / 40.0);
        const auto w0 = 2.0 * juce::MathConstants<double>::pi * juce::jlimit (10.0, sampleRate * 0.49, frequency) / sampleRate;
        const auto cosW = std::cos (w0);
        const auto alpha = std::sin (w0) * 0.5 * std::sqrt (juce::jmax (0.0001, (A + 1.0 / A) * (1.0 / slope - 1.0) + 2.0));
        const auto twoSqrtAAlpha = 2.0 * std::sqrt (A) * alpha;
        const auto a0 = (A + 1.0) + (A - 1.0) * cosW + twoSqrtAAlpha;
        b0 = A * ((A + 1.0) - (A - 1.0) * cosW + twoSqrtAAlpha) / a0;
        b1 = 2.0 * A * ((A - 1.0) - (A + 1.0) * cosW) / a0;
        b2 = A * ((A + 1.0) - (A - 1.0) * cosW - twoSqrtAAlpha) / a0;
        a1 = -2.0 * ((A - 1.0) + (A + 1.0) * cosW) / a0;
        a2 = ((A + 1.0) + (A - 1.0) * cosW - twoSqrtAAlpha) / a0;
    }

    void setBandPass (double sampleRate, double frequency, double q) noexcept
    {
        const auto w0 = 2.0 * juce::MathConstants<double>::pi * juce::jlimit (10.0, sampleRate * 0.49, frequency) / sampleRate;
        const auto alpha = std::sin (w0) / (2.0 * juce::jmax (0.05, q));
        const auto a0 = 1.0 + alpha;
        b0 = alpha / a0; b1 = 0.0; b2 = -alpha / a0;
        a1 = (-2.0 * std::cos (w0)) / a0; a2 = (1.0 - alpha) / a0;
    }
};

/** Power-of-two delay line with linear interpolated reads. */
struct DelayLine
{
    std::vector<float> data;
    int writeIndex = 0;
    int mask = 0;

    void prepare (int maximumDelaySamples)
    {
        int size = 4;
        while (size < maximumDelaySamples + 4)
            size <<= 1;

        data.assign ((size_t) size, 0.0f);
        mask = size - 1;
        writeIndex = 0;
    }

    void reset()
    {
        std::fill (data.begin(), data.end(), 0.0f);
        writeIndex = 0;
    }

    void push (float sample) noexcept
    {
        if (data.empty())
            return;

        data[(size_t) writeIndex] = sample;
        writeIndex = (writeIndex + 1) & mask;
    }

    float read (float delaySamples) const noexcept
    {
        if (data.empty())
            return 0.0f;

        const auto maxDelay = (float) (mask - 2);
        const auto delay = juce::jlimit (0.0f, maxDelay, delaySamples);
        const auto readPosition = (float) writeIndex - 1.0f - delay;
        auto i0 = (int) std::floor (readPosition);
        const auto frac = readPosition - (float) i0;
        i0 &= mask;
        const auto i1 = (i0 + 1) & mask;
        return data[(size_t) i0] * (1.0f - frac) + data[(size_t) i1] * frac;
    }
};

struct OnePole
{
    float z = 0.0f;
    float coefficient = 0.01f;

    void setTime (double sampleRate, double milliseconds)
    {
        const auto seconds = juce::jmax (0.00001, milliseconds * 0.001);
        coefficient = 1.0f - std::exp (-1.0f / (float) (seconds * sampleRate));
    }

    void reset() noexcept { z = 0.0f; }

    float lowPass (float x) noexcept
    {
        z += coefficient * (x - z);
        return z;
    }
};

/** Stereo pre-delay with fractional reads. */
struct StereoDelay
{
    std::array<DelayLine, 2> lines;

    void prepare (int maximumDelaySamples)
    {
        for (auto& line : lines)
            line.prepare (maximumDelaySamples);
    }

    void reset()
    {
        for (auto& line : lines)
            line.reset();
    }
};

/** A compact 8-line FDN reverb with damping, pre-delay and four variants. */
class ReverbTank
{
public:
    void prepare (double newSampleRate, int maximumBlockSize)
    {
        sampleRate = newSampleRate;
        const auto maxDelay = (int) (newSampleRate * 0.28);
        for (auto& line : lines)
            line.prepare (maxDelay);

        preDelay.prepare ((int) (newSampleRate * 0.15));

        for (int i = 0; i < 4; ++i)
            diffusion[i].prepare ((int) (newSampleRate * 0.03));

        setVariant (0);
        reset();
    }

    void reset()
    {
        for (auto& line : lines)
            line.reset();

        preDelay.reset();

        for (auto& line : diffusion)
            line.reset();

        for (auto& d : damping)
            d.reset();

        for (auto& d : bassState) d.reset();
        for (auto& d : highState) d.reset();
        for (auto& d : vLowCut) d.reset();
        for (auto& d : vHighCut) d.reset();
        vDelay.fill (0);
        phase = 0.0f;
    }

    void setVariant (int newVariant)
    {
        variant = juce::jlimit (0, 4, newVariant);

        static constexpr double baseLengths[8] {
            0.0297, 0.0371, 0.0411, 0.0437, 0.0533, 0.0599, 0.0671, 0.0719
        };

        double scale = 1.0;
        float newDamping = 0.25f;

        switch (variant)
        {
            case 0: scale = 1.45; newDamping = 0.22f; break; // HALL
            case 1: scale = 0.95; newDamping = 0.14f; break; // PLATE
            case 2: scale = 0.62; newDamping = 0.38f; break; // ROOM
            case 3: scale = 1.65; newDamping = 0.18f; break; // SHIMMER
            case 4: scale = 0.48; newDamping = 0.55f; break; // SPRING
        }

        for (int i = 0; i < 8; ++i)
            delaySamples[(size_t) i] = baseLengths[i] * scale * sampleRate;

        dampingCoefficient = newDamping;
    }

    void process (juce::AudioBuffer<float>& buffer, float decaySeconds, float preDelayMs, bool shimmer, float dampingAmount)
    {
        const auto numChannels = juce::jmin (2, buffer.getNumChannels());
        const auto numSamples = buffer.getNumSamples();

        if (numChannels == 0 || numSamples == 0)
            return;

        const auto averageDelay = [this]
        {
            double sum = 0.0;
            for (auto d : delaySamples)
                sum += d;
            return juce::jmax (1.0, sum / 8.0);
        }();

        const auto loopSeconds = averageDelay / juce::jmax (1.0, (double) sampleRate);
        const auto feedback = juce::jlimit (0.15f, 0.995f,
                                            (float) std::pow (10.0, -3.0 * loopSeconds / juce::jmax (0.05, (double) decaySeconds)));

        const auto preDelaySamples = juce::jlimit (0.0f, (float) (sampleRate * 0.12), preDelayMs * 0.001f * (float) sampleRate);
        const auto damp = juce::jlimit (0.0f, 0.95f, dampingCoefficient + dampingAmount * 0.4f);
        const auto shimmerMix = shimmer ? 0.25f : 0.0f;

        float* left = buffer.getWritePointer (0);
        float* right = numChannels > 1 ? buffer.getWritePointer (1) : left;

        for (int i = 0; i < numSamples; ++i)
        {
            const auto inL = left[i];
            const auto inR = right[i];
            const auto mono = (inL + inR) * 0.5f;

            preDelay.lines[0].push (mono);
            preDelay.lines[1].push (mono);

            const auto pre = preDelay.lines[0].read (preDelaySamples);

            // Four diffusers.
            float diffused = pre;
            for (int d = 0; d < 4; ++d)
            {
                const auto delayed = diffusion[(size_t) d].read ((float) (sampleRate * (0.006 + 0.003 * d)));
                const auto allpass = delayed - 0.55f * diffused;
                diffusion[(size_t) d].push (diffused + 0.55f * allpass);
                diffused = allpass;
            }

            std::array<float, 8> taps {};

            for (int lineIndex = 0; lineIndex < 8; ++lineIndex)
            {
                auto delay = delaySamples[(size_t) lineIndex];

                if (shimmer && lineIndex == 0)
                    delay *= 1.0f + 0.015f * std::sin (phase * juce::MathConstants<float>::twoPi);

                taps[(size_t) lineIndex] = lines[(size_t) lineIndex].read ((float) delay);
            }

            const auto outL = (taps[0] + taps[2] + taps[4] + taps[6]) * 0.25f;
            const auto outR = (taps[1] + taps[3] + taps[5] + taps[7]) * 0.25f;

            for (int lineIndex = 0; lineIndex < 8; ++lineIndex)
            {
                auto& dampState = damping[(size_t) lineIndex];
                const auto damped = dampState.lowPass (taps[(size_t) lineIndex]);
                dampState.coefficient = 1.0f - damp;

                float sum = 0.0f;
                for (int j = 0; j < 8; ++j)
                    sum += hadamard[(size_t) lineIndex][(size_t) j] * taps[(size_t) j];

                sum *= 0.35355339f;
                lines[(size_t) lineIndex].push (diffused + feedback * sum);
            }

            if (shimmerMix > 0.0f)
            {
                // A gentle modulated feedback tap gives the shimmer variant its
                // moving upper octave character without a separate pitch shifter.
                left[i] = inL * (1.0f - shimmerMix) + (outL + taps[0] * 0.5f) * shimmerMix;
                right[i] = inR * (1.0f - shimmerMix) + (outR + taps[1] * 0.5f) * shimmerMix;
            }
            else
            {
                left[i] = inL * 0.45f + outL;
                right[i] = inR * 0.45f + outR;
            }

            phase += 1.0f / (float) sampleRate;
            if (phase >= 1.0f)
                phase -= 1.0f;
        }
    }

    struct VintageSettings
    {
        int mode = 0, color = 1;
        float size = 100, attack = 50, early = 70, late = 75;
        float modRate = 0.7f, modDepth = 30, bassMult = 1.2f, bassFreq = 350;
        float highMult = 0.7f, highFreq = 5000, lowCut = 20, highCut = 20000;
    };

    // Independent, continuously modulated feedback network for the vintage-style modes.
    // The profiles describe our own algorithms and share a common stable FDN topology.
    void processVintage (juce::AudioBuffer<float>& buffer, float decay, float preMs, const VintageSettings& v)
    {
        const int channels = juce::jmin (2, buffer.getNumChannels()), count = buffer.getNumSamples();
        if (channels == 0 || count == 0) return;
        struct Profile { float scale, diffusion, spread, modulation; };
        static constexpr Profile profiles[22] {
            {1.40f,.78f,.85f,.8f},{1.32f,.70f,.90f,.7f},{.86f,.88f,.90f,.45f},
            {.59f,.63f,.70f,.35f},{.77f,.82f,.65f,.5f},{1.18f,.47f,1,.9f},
            {1.15f,.68f,1,1.8f},{.40f,.52f,.85f,.3f},{1.75f,.90f,.95f,.65f},
            {1.50f,.66f,.75f,.7f},{.97f,.72f,.82f,.5f},{.88f,.95f,.95f,.4f},
            {.64f,.94f,.85f,.35f},{1.24f,.92f,1,.9f},{.78f,.38f,.85f,.2f},
            {1.55f,.56f,1,.8f},{.86f,.56f,.95f,.65f},{1.06f,.62f,.90f,.7f},
            {1.80f,.88f,1,.65f},{1.68f,.44f,.88f,.55f},{.92f,.74f,.8f,.55f},
            {1.46f,.80f,.95f,.55f}
        };
        static constexpr float lengths[8] { .0297f,.0371f,.0411f,.0437f,.0533f,.0599f,.0671f,.0719f };
        static constexpr float sinOffset[8] { 0,.7071f,1,.7071f,0,-.7071f,-1,-.7071f };
        static constexpr float cosOffset[8] { 1,.7071f,0,-.7071f,-1,-.7071f,0,.7071f };
        const auto profile = profiles[juce::jlimit (0, 21, v.mode)];
        const float sr = (float) sampleRate;
        const float size = juce::jlimit (.1f, 2.f, v.size * .01f);
        const float diffusionGain = juce::jlimit (0.f, .82f, v.early * .0082f * profile.diffusion / .78f);
        const float late = juce::jlimit (0.f, 1.f, v.late * .01f);
        const float earlyLevel = 1.f - juce::jlimit (0.f, 1.f, v.attack * .01f);
        const float modSamples = sr * .0015f * v.modDepth * .01f * profile.modulation;
        const float step = juce::jlimit (.05f, 10.f, v.modRate) / sr;
        const float pre = juce::jlimit (0.f, sr * .12f, preMs * .001f * sr);
        const auto pole = [sr] (float hz) { return 1.f - std::exp (-2.f * pi * juce::jlimit (10.f, sr * .45f, hz) / sr); };
        const float bassPole = pole (v.bassFreq), highPole = pole (v.highFreq);
        const float lowCutPole = pole (v.lowCut);
        const float highCutPole = pole (juce::jmin (v.highCut, v.color == 0 ? 8000.f : v.color == 1 ? 15000.f : 22000.f));
        std::array<float, 8> lowFb {}, midFb {}, highFb {}, target {};
        for (int j = 0; j < 8; ++j)
        {
            const float seconds = lengths[j] * profile.scale * size;
            target[j] = seconds * sr;
            const auto fb = [seconds, decay] (float mult)
            { return juce::jlimit (0.f, .9995f, std::pow (10.f, -3.f * seconds / juce::jmax (.05f, decay * mult))); };
            lowFb[j] = fb (v.bassMult); midFb[j] = fb (1); highFb[j] = fb (v.highMult);
            if (vDelay[j] <= 0) vDelay[j] = target[j];
            bassState[j].coefficient = bassPole;
            highState[j].coefficient = highPole;
        }
        for (int ch = 0; ch < 2; ++ch)
        {
            vLowCut[ch].coefficient = lowCutPole;
            vHighCut[ch].coefficient = highCutPole;
        }
        auto* l = buffer.getWritePointer (0);
        auto* r = channels > 1 ? buffer.getWritePointer (1) : l;
        for (int i = 0; i < count; ++i)
        {
            const float inL = l[i], inR = r[i];
            preDelay.lines[0].push (inL); preDelay.lines[1].push (inR);
            const float pL = preDelay.lines[0].read (pre), pR = preDelay.lines[1].read (pre);
            const float earlyL = .55f * pL + .25f * preDelay.lines[1].read (pre + sr * .012f * size)
                               + .20f * preDelay.lines[0].read (pre + sr * .023f * size);
            const float earlyR = .55f * pR + .25f * preDelay.lines[0].read (pre + sr * .015f * size)
                               + .20f * preDelay.lines[1].read (pre + sr * .027f * size);
            float input = (pL + pR) * .5f;
            for (int d = 0; d < 4; ++d)
            {
                const float tap = diffusion[d].read (sr * (.004f + .002f * d) * juce::jmin (size, 1.8f));
                const float y = tap - diffusionGain * input;
                diffusion[d].push (input + diffusionGain * y);
                input = y;
            }
            const float sn = std::sin (phase * 2.f * pi), cs = std::cos (phase * 2.f * pi);
            std::array<float, 8> taps {}, filtered {};
            float outL = 0, outR = 0;
            for (int j = 0; j < 8; ++j)
            {
                vDelay[j] += .0015f * (target[j] - vDelay[j]);
                const float delay = vDelay[j] + modSamples * (sn * cosOffset[j] + cs * sinOffset[j]);
                taps[j] = lines[j].read (juce::jmax (1.f, delay));
                const float lo = bassState[j].lowPass (taps[j]);
                const float belowHi = highState[j].lowPass (taps[j]);
                filtered[j] = lo * lowFb[j] + (belowHi - lo) * midFb[j] + (taps[j] - belowHi) * highFb[j];
                if ((j & 1) == 0) outL += taps[j] * .5f; else outR += taps[j] * .5f;
            }
            for (int j = 0; j < 8; ++j)
            {
                float mixed = 0;
                for (int k = 0; k < 8; ++k) mixed += hadamard[j][k] * filtered[k];
                mixed = (1.f - late) * filtered[j] + late * mixed * .35355339f;
                lines[j].push (input + mixed);
            }
            const float wetL = earlyLevel * earlyL + (1.f - .5f * earlyLevel) * outL;
            const float wetR = earlyLevel * earlyR + (1.f - .5f * earlyLevel) * outR;
            const float filteredL = vHighCut[0].lowPass (wetL - vLowCut[0].lowPass (wetL));
            const float filteredR = vHighCut[1].lowPass (wetR - vLowCut[1].lowPass (wetR));
            const float spread = profile.spread;
            l[i] = .5f * ((1.f + spread) * filteredL + (1.f - spread) * filteredR);
            if (channels > 1) r[i] = .5f * ((1.f + spread) * filteredR + (1.f - spread) * filteredL);
            phase += step; if (phase >= 1.f) phase -= 1.f;
        }
    }

private:
    std::array<float, 8> vDelay {};
    std::array<OnePole, 8> bassState, highState;
    std::array<OnePole, 2> vLowCut, vHighCut;
    static constexpr float hadamard[8][8] {
        {  1,  1,  1,  1,  1,  1,  1,  1 },
        {  1, -1,  1, -1,  1, -1,  1, -1 },
        {  1,  1, -1, -1,  1,  1, -1, -1 },
        {  1, -1, -1,  1,  1, -1, -1,  1 },
        {  1,  1,  1,  1, -1, -1, -1, -1 },
        {  1, -1,  1, -1, -1,  1, -1,  1 },
        {  1,  1, -1, -1, -1, -1,  1,  1 },
        {  1, -1, -1,  1, -1,  1,  1, -1 }
    };

    std::array<DelayLine, 8> lines;
    std::array<DelayLine, 4> diffusion;
    std::array<OnePole, 8> damping;
    StereoDelay preDelay;
    std::array<double, 8> delaySamples {};
    double sampleRate = 48000.0;
    float dampingCoefficient = 0.25f;
    float phase = 0.0f;
    int variant = 0;
};

/** Look-ahead peak limiter with release smoothing. */
class Limiter
{
public:
    void prepare (double newSampleRate, int maximumBlockSize)
    {
        sampleRate = newSampleRate;
        lookaheadSamples = juce::jmax (1, (int) (newSampleRate * 0.0015));
        for (auto& line : lookahead)
            line.prepare (lookaheadSamples + 8);

        releaseCoefficient = 1.0f - std::exp (-1.0f / (float) (0.060 * newSampleRate));
        requiredGains.assign ((size_t) (lookaheadSamples + 2), 1.0f);
        attackRamp.assign ((size_t) (lookaheadSamples + 1), 1.0f);
        minDequeGains.assign ((size_t) (lookaheadSamples + 2), 1.0f);
        minDequeIndices.assign ((size_t) (lookaheadSamples + 2), 0);
        juce::ignoreUnused (maximumBlockSize);
        reset();
    }

    void reset()
    {
        for (auto& line : lookahead)
            line.reset();

        envelope = 0.0f;
        gain = 1.0f;
        maxGainReductionDb = 0.0f;
        std::fill (requiredGains.begin(), requiredGains.end(), 1.0f);
        std::fill (attackRamp.begin(), attackRamp.end(), 1.0f);
        requiredPos = 0;
        rampPos = 0;
        rampSum = (double) attackRamp.size();
        dequeHead = dequeTail = dequeCount = 0;
        samplePosition = 0;
    }

    float process (juce::AudioBuffer<float>& buffer, float ceilingDb, float releaseMs = 60.0f)
    {
        maxGainReductionDb = 0.0f;

        if (ceilingDb >= 0.0f)
            return 0.0f;

        const auto boundedRelease = juce::jlimit (1.0f, 1000.0f, releaseMs);
        if (boundedRelease != lastReleaseMs)
        {
            releaseCoefficient = 1.0f - std::exp (-1.0f / (float) (boundedRelease * 0.001 * sampleRate));
            lastReleaseMs = boundedRelease;
        }
        const auto ceiling = dbToGain (ceilingDb);
        const auto numChannels = juce::jmin (2, buffer.getNumChannels());
        const auto numSamples = buffer.getNumSamples();

        if (numChannels == 0)
            return 0.0f;

        float* left = buffer.getWritePointer (0);
        float* right = numChannels > 1 ? buffer.getWritePointer (1) : left;

        for (int i = 0; i < numSamples; ++i)
        {
            const auto inL = left[i];
            const auto inR = right[i];

            lookahead[0].push (inL);
            lookahead[1].push (inR);

            const auto delayedL = lookahead[0].read ((float) lookaheadSamples);
            const auto delayedR = lookahead[1].read ((float) lookaheadSamples);

            const auto peak = juce::jmax (std::abs (inL), std::abs (inR));

            // Gain each input sample needs, then the minimum over the lookahead window,
            // then a boxcar average of those minima. The average of values that are all
            // <= the gain a sample needs is itself <= it, so the ceiling holds while the
            // gain eases in over the lookahead instead of stepping.
            const float required = peak > ceiling ? ceiling / peak : 1.0f;
            requiredGains[(size_t) requiredPos] = required;
            requiredPos = (requiredPos + 1) % (int) requiredGains.size();

            const int capacity = (int) minDequeGains.size();
            while (dequeCount > 0)
            {
                const int last = (dequeTail + capacity - 1) % capacity;
                if (minDequeGains[(size_t) last] < required) break;
                dequeTail = last;
                --dequeCount;
            }
            minDequeGains[(size_t) dequeTail] = required;
            minDequeIndices[(size_t) dequeTail] = samplePosition;
            dequeTail = (dequeTail + 1) % capacity;
            ++dequeCount;
            const auto oldest = samplePosition > (uint64_t) lookaheadSamples
                ? samplePosition - (uint64_t) lookaheadSamples : 0;
            while (dequeCount > 0 && minDequeIndices[(size_t) dequeHead] < oldest)
            {
                dequeHead = (dequeHead + 1) % capacity;
                --dequeCount;
            }
            ++samplePosition;
            const float windowMin = dequeCount > 0 ? minDequeGains[(size_t) dequeHead] : 1.0f;

            rampSum += (double) windowMin - (double) attackRamp[(size_t) rampPos];
            attackRamp[(size_t) rampPos] = windowMin;
            rampPos = (rampPos + 1) % (int) attackRamp.size();
            // Every minimum in this average includes the delayed sample.
            // Using the instantaneous minimum here would defeat the attack ramp.
            const auto targetGain = juce::jlimit (0.0f, 1.0f, (float) (rampSum / (double) attackRamp.size()));

            if (targetGain < gain)
                gain = targetGain;
            else
                gain += releaseCoefficient * (targetGain - gain);

            const auto reduction = -gainToDb (juce::jmax (0.00001f, gain));
            maxGainReductionDb = juce::jmax (maxGainReductionDb, reduction);

            left[i] = delayedL * gain;
            right[i] = delayedR * gain;
        }

        return maxGainReductionDb;
    }

private:
    std::array<DelayLine, 2> lookahead;
    double sampleRate = 48000.0;
    int lookaheadSamples = 72;
    float releaseCoefficient = 0.001f;
    float lastReleaseMs = -1.0f;
    float envelope = 0.0f;
    float gain = 1.0f;
    float maxGainReductionDb = 0.0f;
    std::vector<float> requiredGains;
    std::vector<float> attackRamp;
    std::vector<float> minDequeGains;
    std::vector<uint64_t> minDequeIndices;
    int dequeHead = 0, dequeTail = 0, dequeCount = 0;
    uint64_t samplePosition = 0;
    int requiredPos = 0;
    int rampPos = 0;
    double rampSum = 0.0;
};



/** BS.1770-4 / EBU R128 meter: momentary, short-term, integrated, LRA, true peak. */
class LoudnessMeter
{
public:
    void prepare (double newSampleRate, int maximumBlockSize)
    {
        juce::ignoreUnused (maximumBlockSize);
        sampleRate = newSampleRate > 0.0 ? newSampleRate : 48000.0;
        setKWeighting (sampleRate);
        momentarySamples = juce::jmax (1, (int) (sampleRate * 0.4));
        shortTermSamples = juce::jmax (momentarySamples, (int) (sampleRate * 3.0));
        hopSamples = juce::jmax (1, (int) std::round (sampleRate * 0.1));
        energies.assign ((size_t) shortTermSamples, 0.0f);
        truePeak.prepare();
        reset();
    }

    void reset()
    {
        highPass.reset();
        shelf.reset();
        std::fill (energies.begin(), energies.end(), 0.0f);
        writeIndex = 0;
        momentarySum = 0.0;
        shortSum = 0.0;
        momentaryLufs.store (-100.0f);
        shortTermLufs.store (-100.0f);
        resetHistory();
    }

    /** Safe from any thread. The audio thread clears the history on its next block. */
    void requestHistoryReset() noexcept { historyResetRequested.store (true); }

    void process (const juce::AudioBuffer<float>& buffer)
    {
        if (historyResetRequested.exchange (false))
            resetHistory();

        if (energies.empty())
            return;
        const auto numChannels = juce::jmin (2, buffer.getNumChannels());
        const auto numSamples = buffer.getNumSamples();
        if (numChannels == 0)
            return;
        const auto* left = buffer.getReadPointer (0);
        const auto* right = numChannels > 1 ? buffer.getReadPointer (1) : left;
        const auto windowSize = (int) energies.size();
        for (int i = 0; i < numSamples; ++i)
        {
            const auto weightedL = (float) shelf.process (0, highPass.process (0, left[i]));
            auto energy = weightedL * weightedL;
            if (numChannels > 1)
            {
                const auto weightedR = (float) shelf.process (1, highPass.process (1, right[i]));
                energy += weightedR * weightedR;
            }
            const auto write = writeIndex;
            const auto momentaryOld = (write + windowSize - momentarySamples) % windowSize;
            momentarySum += (double) energy - (double) energies[(size_t) momentaryOld];
            shortSum += (double) energy - (double) energies[(size_t) write];
            energies[(size_t) write] = energy;
            writeIndex = (write + 1) % windowSize;
            const auto momentaryMean = juce::jmax (0.0, momentarySum / (double) momentarySamples);
            const auto shortMean = juce::jmax (0.0, shortSum / (double) shortTermSamples);
            if ((i & 63) == 0)
            {
                momentaryLufs.store (energyToLufs (momentaryMean));
                shortTermLufs.store (energyToLufs (shortMean));
            }
            const auto tpL = truePeak.process (0, left[i]);
            const auto tpR = numChannels > 1 ? truePeak.process (1, right[i]) : tpL;
            truePeakMax = juce::jmax (truePeakMax, juce::jmax (tpL, tpR));
            ++samplesSeen;
            if (++hopCounter >= hopSamples)
            {
                hopCounter = 0;
                if (samplesSeen >= momentarySamples) addBlock (momentaryMean, momCount, momEnergy);
                if (samplesSeen >= shortTermSamples) addBlock (shortMean, stCount, stEnergy);
                updateIntegratedAndRange();
                truePeakDb.store (gainToDb (truePeakMax));
            }
        }
    }

    std::atomic<float> momentaryLufs { -100.0f };
    std::atomic<float> shortTermLufs { -100.0f };
    std::atomic<float> integratedLufs { -100.0f };
    std::atomic<float> loudnessRange { 0.0f };
    std::atomic<float> truePeakDb { -100.0f };

private:
    static constexpr float histMinLufs = -70.0f;
    static constexpr float histStep = 0.1f;
    static constexpr int histBins = 800;

    struct TruePeakDetector
    {
        static constexpr int phases = 4, tapsPerPhase = 12, taps = phases * tapsPerPhase;
        std::array<float, taps> h {};
        std::array<std::array<float, tapsPerPhase>, 2> hist {};
        void prepare()
        {
            const double c = (taps - 1) * 0.5;
            const double piD = juce::MathConstants<double>::pi;
            for (int n = 0; n < taps; ++n)
            {
                const double t = ((double) n - c) / phases;
                const double sinc = std::abs (t) < 1.0e-9 ? 1.0 : std::sin (piD * t) / (piD * t);
                const double w = 0.42 - 0.5 * std::cos (2.0 * piD * (n + 0.5) / taps)
                               + 0.08 * std::cos (4.0 * piD * (n + 0.5) / taps);
                h[(size_t) n] = (float) (sinc * w);
            }
            for (int p = 0; p < phases; ++p)
            {
                double s = 0.0;
                for (int k = 0; k < tapsPerPhase; ++k) s += h[(size_t) (p + phases * k)];
                for (int k = 0; k < tapsPerPhase; ++k) h[(size_t) (p + phases * k)] /= (float) s;
            }
            reset();
        }
        void reset() { for (auto& z : hist) z.fill (0.0f); }
        float process (int ch, float x) noexcept
        {
            auto& z = hist[(size_t) ch];
            for (int k = tapsPerPhase - 1; k > 0; --k) z[(size_t) k] = z[(size_t) (k - 1)];
            z[0] = x;
            float peak = std::abs (x);
            for (int p = 0; p < phases; ++p)
            {
                float y = 0.0f;
                for (int k = 0; k < tapsPerPhase; ++k) y += h[(size_t) (p + phases * k)] * z[(size_t) k];
                peak = juce::jmax (peak, std::abs (y));
            }
            return peak;
        }
    };
    static float energyToLufs (double e) { return -0.691f + 10.0f * std::log10 ((float) juce::jmax (1.0e-12, e)); }
    static int binFor (float lufs) { return juce::jlimit (0, histBins - 1, (int) ((lufs - histMinLufs) / histStep)); }
    static float lufsForBin (int b) { return histMinLufs + ((float) b + 0.5f) * histStep; }
    // Exact BS.1770 K-weighting for any sample rate. At 48 kHz this gives
    // shelf b0=1.53512 b1=-2.69170 b2=1.19839 a1=-1.69066 a2=0.73248, HP
    // a1=-1.99005 a2=0.99007.
    void setKWeighting (double fs)
    {
        const double piD = juce::MathConstants<double>::pi;
        {
            const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
            const double K = std::tan (piD * f0 / fs);
            const double Vh = std::pow (10.0, G / 20.0);
            const double Vb = std::pow (Vh, 0.4996667741545416);
            const double a0 = 1.0 + K / Q + K * K;
            shelf.b0 = (Vh + Vb * K / Q + K * K) / a0;
            shelf.b1 = 2.0 * (K * K - Vh) / a0;
            shelf.b2 = (Vh - Vb * K / Q + K * K) / a0;
            shelf.a1 = 2.0 * (K * K - 1.0) / a0;
            shelf.a2 = (1.0 - K / Q + K * K) / a0;
        }
        {
            const double f0 = 38.13547087602444, Q = 0.5003270373238773;
            const double K = std::tan (piD * f0 / fs);
            const double a0 = 1.0 + K / Q + K * K;
            highPass.b0 = 1.0; highPass.b1 = -2.0; highPass.b2 = 1.0;
            highPass.a1 = 2.0 * (K * K - 1.0) / a0;
            highPass.a2 = (1.0 - K / Q + K * K) / a0;
        }
    }
    void resetHistory()
    {
        momCount.fill (0); momEnergy.fill (0.0);
        stCount.fill (0); stEnergy.fill (0.0);
        samplesSeen = 0;
        hopCounter = 0;
        truePeakMax = 0.0f;
        truePeak.reset();
        integratedLufs.store (-100.0f);
        loudnessRange.store (0.0f);
        truePeakDb.store (-100.0f);
    }
    static void addBlock (double meanEnergy, std::array<std::uint32_t, histBins>& count,
                          std::array<double, histBins>& energy)
    {
        const auto l = energyToLufs (meanEnergy);
        if (l <= histMinLufs)
            return;
        const auto b = (size_t) binFor (l);
        ++count[b];
        energy[b] += meanEnergy;
    }
    void updateIntegratedAndRange()
    {
        // Integrated: relative gate 10 LU below the mean of blocks above -70 LUFS.
        double sumE = 0.0; std::uint64_t n = 0;
        for (int b = 0; b < histBins; ++b) { sumE += momEnergy[(size_t) b]; n += momCount[(size_t) b]; }
        if (n > 0)
        {
            const int g0 = binFor (energyToLufs (sumE / (double) n) - 10.0f);
            double e = 0.0; std::uint64_t m = 0;
            for (int b = g0; b < histBins; ++b) { e += momEnergy[(size_t) b]; m += momCount[(size_t) b]; }
            integratedLufs.store (m > 0 ? energyToLufs (e / (double) m) : -100.0f);
        }
        // LRA (EBU Tech 3342): short-term values, relative gate -20 LU, 95th minus 10th percentile.
        sumE = 0.0; n = 0;
        for (int b = 0; b < histBins; ++b) { sumE += stEnergy[(size_t) b]; n += stCount[(size_t) b]; }
        if (n == 0)
            return;
        const int g0 = binFor (energyToLufs (sumE / (double) n) - 20.0f);
        std::uint64_t m = 0;
        for (int b = g0; b < histBins; ++b) m += stCount[(size_t) b];
        if (m == 0)
            return;
        const auto lowTarget = (std::uint64_t) std::ceil (0.10 * (double) m);
        const auto highTarget = (std::uint64_t) std::ceil (0.95 * (double) m);
        std::uint64_t cum = 0;
        float low = lufsForBin (g0), high = low;
        bool lowFound = false;
        for (int b = g0; b < histBins; ++b)
        {
            cum += stCount[(size_t) b];
            if (! lowFound && cum >= lowTarget) { low = lufsForBin (b); lowFound = true; }
            if (cum >= highTarget) { high = lufsForBin (b); break; }
        }
        loudnessRange.store (juce::jmax (0.0f, high - low));
    }
    Biquad highPass, shelf;
    TruePeakDetector truePeak;
    std::vector<float> energies;
    std::array<std::uint32_t, histBins> momCount {}, stCount {};
    std::array<double, histBins> momEnergy {}, stEnergy {};
    std::atomic<bool> historyResetRequested { false };
    double momentarySum = 0.0, shortSum = 0.0;
    std::int64_t samplesSeen = 0;
    float truePeakMax = 0.0f;
    int writeIndex = 0, momentarySamples = 1, shortTermSamples = 1, hopSamples = 4800, hopCounter = 0;
    double sampleRate = 48000.0;
};

} // namespace drench::dsp