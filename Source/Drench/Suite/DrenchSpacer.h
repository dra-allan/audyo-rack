#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>
#include "../DrenchDsp.h"
#include "SuiteParams.h"

namespace drench
{
/** Trackspacer-style: 16 bands. Where the sidechain has energy, cut the
same band in the main signal. */
class SpacerModule
{
public:
    static constexpr int bands = 16;
    void prepare (double sampleRate, int)
    {
        fs = sampleRate > 0.0 ? sampleRate : 48000.0;
        for (int k = 0; k < bands; ++k)
        {
            const auto f = 60.0 * std::pow (200.0, (double) k / (bands - 1)); // 60 Hz .. 12 kHz
            mainBp[(size_t) k].setBandPass (fs, f, 2.0);
            scBp[(size_t) k].setBandPass (fs, f, 2.0);
        }
        reset();
    }
    void reset()
    {
        for (auto& f : mainBp) f.reset();
        for (auto& f : scBp) f.reset();
        env.fill (0.0f); gains.fill (1.0f);
    }
    void process (juce::AudioBuffer<float>& b, const SpacerParams& p, const juce::AudioBuffer<float>* sc)
    {
        const int nch = juce::jmin (2, b.getNumChannels()), n = b.getNumSamples();
        if (nch == 0 || n == 0 || sc == nullptr || sc->getNumChannels() == 0 || sc->getNumSamples() < n) return;
        const int scCh = juce::jmin (2, sc->getNumChannels());
        const float a = std::exp (-1.0f / (juce::jmax (0.1f, p.attackMs) * 0.001f * (float) fs));
        const float r = std::exp (-1.0f / (juce::jmax (1.0f, p.releaseMs) * 0.001f * (float) fs));
        const float amt = juce::jlimit (0.0f, 1.0f, p.amount * 0.01f);
        for (int i = 0; i < n; ++i)
        {
            float scMono = 0.0f;
            for (int ch = 0; ch < scCh; ++ch) scMono += sc->getSample (ch, i);
            scMono /= (float) scCh;
            for (int k = 0; k < bands; ++k)
            {
                const auto lvl = std::abs (scBp[(size_t) k].process (0, scMono));
                auto& e = env[(size_t) k];
                e = lvl > e ? a * e + (1.0f - a) * lvl : r * e + (1.0f - r) * e;
                const auto red = juce::jmin (p.rangeDb, amt * juce::jmax (0.0f, dsp::gainToDb (e) + 60.0f) * 0.4f);
                gains[(size_t) k] = std::exp (-red * 0.11512925f);
            }
            for (int ch = 0; ch < nch; ++ch)
            {
                auto* d = b.getWritePointer (ch);
                float acc = 0.0f;
                for (int k = 0; k < bands; ++k)
                    acc += mainBp[(size_t) k].process (ch, d[i]) * (gains[(size_t) k] - 1.0f);
                d[i] += acc;
            }
        }
    }
private:
    double fs = 48000.0;
    std::array<dsp::Biquad, bands> mainBp, scBp;
    std::array<float, bands> env {}, gains {};
};
} // namespace drench
