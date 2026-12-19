#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>
#include "../DrenchDsp.h"
#include "SuiteParams.h"

namespace drench
{
/** 4-band compressor with Linkwitz-Riley 24 dB/oct crossovers and allpass
phase compensation, so all-neutral settings sum back to a flat magnitude response.
Linked stereo detection. */
class MultibandModule
{
public:
    void prepare (double sampleRate, int) { fs = sampleRate > 0.0 ? sampleRate : 48000.0; cachedX1 = -1.0f; reset(); }
    void reset()
    {
        for (auto* f : { &lp1, &hp1, &lp2, &hp2, &lp3, &hp3 }) f->reset();
        ap2.reset(); ap3a.reset(); ap3b.reset();
        env.fill (0.0f); gainReductionDb.store (0.0f);
    }
    float getGainReductionDb() const noexcept { return gainReductionDb.load(); }

    void process (juce::AudioBuffer<float>& b, const MultibandParams& p)
    {
        const int nch = juce::jmin (2, b.getNumChannels()), n = b.getNumSamples();
        if (nch == 0 || n == 0) return;
        updateCrossovers (p);
        const float att = std::exp (-1.0f / (juce::jmax (0.05f, p.attackMs) * 0.001f * (float) fs));
        const float rel = std::exp (-1.0f / (juce::jmax (1.0f, p.releaseMs) * 0.001f * (float) fs));
        const float m = juce::jlimit (0.0f, 1.0f, p.mixPct * 0.01f);

        float maxRed = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            float band[2][4] {};
            float peak[4] {};
            for (int ch = 0; ch < nch; ++ch)
            {
                const auto x = b.getSample (ch, i);
                const auto lo1 = lp1.process (ch, x), hi1 = hp1.process (ch, x);
                band[ch][0] = ap3a.process (ch, ap2.process (ch, lo1));
                const auto lo2 = lp2.process (ch, hi1), hi2 = hp2.process (ch, hi1);
                band[ch][1] = ap3b.process (ch, lo2);
                band[ch][2] = lp3.process (ch, hi2);
                band[ch][3] = hp3.process (ch, hi2);
                for (int k = 0; k < 4; ++k) peak[k] = juce::jmax (peak[k], std::abs (band[ch][k]));
            }
            float g[4];
            for (int k = 0; k < 4; ++k)
            {
                const auto over = dsp::gainToDb (peak[k]) - p.threshDb[(size_t) k];
                const auto target = over > 0.0f ? over * (1.0f - 1.0f / juce::jmax (1.0f, p.ratio[(size_t) k])) : 0.0f;
                auto& e = env[(size_t) k];
                e = target > e ? att * e + (1.0f - att) * target : rel * e + (1.0f - rel) * target;
                maxRed = juce::jmax (maxRed, e);
                g[k] = dsp::dbToGain (p.gainDb[(size_t) k] - e);
            }
            for (int ch = 0; ch < nch; ++ch)
            {
                float dry = 0.0f, wet = 0.0f;
                for (int k = 0; k < 4; ++k) { dry += band[ch][k]; wet += band[ch][k] * g[k]; }
                b.getWritePointer (ch)[i] = dry + m * (wet - dry);
            }
        }
        gainReductionDb.store (maxRed);
    }

private:
    struct LR4
    {
        dsp::Biquad a, c;
        void set (double fs, double f, bool low)
        {
            if (low) { a.setLowPass (fs, f); c.setLowPass (fs, f); }
            else { a.setHighPass (fs, f); c.setHighPass (fs, f); }
        }
        void reset() { a.reset(); c.reset(); }
        float process (int ch, float x) noexcept { return c.process (ch, a.process (ch, x)); }
    };
    struct LR4AllPass
    {
        LR4 lo, hi;
        void set (double fs, double f) { lo.set (fs, f, true); hi.set (fs, f, false); }
        void reset() { lo.reset(); hi.reset(); }
        float process (int ch, float x) noexcept { return lo.process (ch, x) + hi.process (ch, x); }
    };
    void updateCrossovers (const MultibandParams& p)
    {
        if (p.x1 == cachedX1 && p.x2 == cachedX2 && p.x3 == cachedX3)
            return;
        cachedX1 = p.x1; cachedX2 = p.x2; cachedX3 = p.x3;
        const double f1 = p.x1;
        const double f2 = juce::jmax ((double) p.x2, f1 * 1.5);
        const double f3 = juce::jmax ((double) p.x3, f2 * 1.5);
        lp1.set (fs, f1, true); hp1.set (fs, f1, false);
        lp2.set (fs, f2, true); hp2.set (fs, f2, false);
        lp3.set (fs, f3, true); hp3.set (fs, f3, false);
        ap2.set (fs, f2); ap3a.set (fs, f3); ap3b.set (fs, f3);
    }
    double fs = 48000.0;
    LR4 lp1, hp1, lp2, hp2, lp3, hp3;
    LR4AllPass ap2, ap3a, ap3b;
    std::array<float, 4> env {};
    float cachedX1 = -1.0f, cachedX2 = -1.0f, cachedX3 = -1.0f;
    std::atomic<float> gainReductionDb { 0.0f };
};
} // namespace drench
