#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>
#include "../DrenchDsp.h"
#include "SuiteParams.h"

namespace drench
{
/** Soothe/Silk-style resonance suppressor: 24 narrow bands; any band that
sticks out above its neighbours' average is compressed by the excess.
Approximation (bands overlap). */
class ResonanceModule
{
public:
    static constexpr int bands = 24;
    void prepare (double sampleRate, int) { fs = sampleRate > 0.0 ? sampleRate : 48000.0; lastLo = lastHi = -1.0f; reset(); }
    void reset() { for (auto& f : bp) f.reset(); env.fill (0.0f); gains.fill (1.0f); target.fill (1.0f); counter = 0; }

    void process (juce::AudioBuffer<float>& b, const ResonanceParams& p)
    {
        const int nch = juce::jmin (2, b.getNumChannels()), n = b.getNumSamples();
        if (nch == 0 || n == 0) return;
        if (p.focusLow != lastLo || p.focusHigh != lastHi)
        {
            lastLo = p.focusLow; lastHi = p.focusHigh;
            const double hi = juce::jmax ((double) p.focusHigh, (double) p.focusLow * 2.0), lo = p.focusLow;
            for (int k = 0; k < bands; ++k)
                bp[(size_t) k].setBandPass (fs, lo * std::pow (hi / lo, (double) k / (bands - 1)), 4.0);
        }
        const float att = std::exp (-1.0f / (0.002f * (float) fs));
        const float rel = std::exp (-1.0f / (juce::jmax (5.0f, p.speedMs) * 0.001f * (float) fs));
        const float gs = std::exp (-1.0f / (0.005f * (float) fs));
        const float depth = p.depth * 0.01f, mix = juce::jlimit (0.0f, 1.0f, p.mixPct * 0.01f);

        for (int i = 0; i < n; ++i)
        {
            float bv[2][bands];
            for (int k = 0; k < bands; ++k)
            {
                float lvl = 0.0f;
                for (int ch = 0; ch < nch; ++ch)
                {
                    bv[ch][k] = bp[(size_t) k].process (ch, b.getSample (ch, i));
                    lvl = juce::jmax (lvl, std::abs (bv[ch][k]));
                }
                auto& e = env[(size_t) k];
                e = lvl > e ? att * e + (1.0f - att) * lvl : rel * e + (1.0f - rel) * lvl;
            }
            if (++counter >= 32)
            {
                counter = 0;
                float L[bands];
                for (int k = 0; k < bands; ++k) L[k] = dsp::gainToDb (env[(size_t) k]);
                for (int k = 0; k < bands; ++k)
                {
                    float sum = 0.0f; int cnt = 0;
                    for (int j = k - 3; j <= k + 3; ++j)
                        if (j != k && j >= 0 && j < bands) { sum += L[j]; ++cnt; }
                    const auto excess = L[k] - sum / (float) cnt - 3.0f;
                    const auto red = L[k] > -60.0f ? juce::jlimit (0.0f, 12.0f, excess * depth * 0.8f) : 0.0f;
                    target[(size_t) k] = dsp::dbToGain (-red);
                }
            }
            for (int k = 0; k < bands; ++k)
                gains[(size_t) k] = target[(size_t) k] + (gains[(size_t) k] - target[(size_t) k]) * gs;
            for (int ch = 0; ch < nch; ++ch)
            {
                float acc = 0.0f;
                for (int k = 0; k < bands; ++k) acc += bv[ch][k] * (gains[(size_t) k] - 1.0f);
                b.getWritePointer (ch)[i] += mix * acc;
            }
        }
    }
private:
    double fs = 48000.0;
    std::array<dsp::Biquad, bands> bp;
    std::array<float, bands> env {}, gains {}, target {};
    float lastLo = -1.0f, lastHi = -1.0f;
    int counter = 0;
};
} // namespace drench
