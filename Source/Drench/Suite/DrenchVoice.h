#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>
#include "../DrenchDsp.h"
#include "SuiteParams.h"
#include "DrenchComp.h"

namespace drench
{
/** One-knob vocal macro (Voicentric-style): compression + tilt/air EQ + doubler + short plate. */
class VoiceModule
{
public:
    void prepare (double sampleRate, int maxBlock)
    {
        fs = sampleRate > 0.0 ? sampleRate : 48000.0;
        comp.prepare (fs, maxBlock);
        for (auto& d : dbl) d.prepare ((int) (fs * 0.05));
        reverb.prepare (fs, maxBlock);
        reverb.setVariant (1); // PLATE
        scratch.setSize (2, juce::jmax (1, maxBlock), false, true, true);
        lastTone = lastAmount = -999.0f;
        reset();
    }
    void reset() { comp.reset(); for (auto& d : dbl) d.reset(); reverb.reset(); lowShelf.reset(); highShelf.reset(); lfo = 0.0; }

    void process (juce::AudioBuffer<float>& b, const VoiceParams& p)
    {
        const int nch = juce::jmin (2, b.getNumChannels()), n = b.getNumSamples();
        if (nch == 0 || n == 0 || n > scratch.getNumSamples()) return;
        const float a = juce::jlimit (0.0f, 1.0f, p.amount * 0.01f);
        CompParams cp;
        cp.thresholdDb = -10.0f - 20.0f * a; cp.ratio = 2.0f + 4.0f * a;
        cp.attackMs = 5.0f; cp.releaseMs = 80.0f; cp.kneeDb = 6.0f;
        cp.scHpfHz = 120.0f;
        cp.makeupDb = 0.25f * -cp.thresholdDb * (1.0f - 1.0f / cp.ratio);
        comp.process (b, cp);
        if (p.tone != lastTone || p.amount != lastAmount)
        {
            lastTone = p.tone; lastAmount = p.amount;
            const float t = p.tone * 0.01f;
            lowShelf.setLowShelf (fs, 200.0, -3.0 * t);
            highShelf.setHighShelf (fs, 6000.0, 4.0 * t + 2.0 * a);
        }
        for (int ch = 0; ch < nch; ++ch)
        {
            auto* d = b.getWritePointer (ch);
            for (int i = 0; i < n; ++i) d[i] = highShelf.process (ch, lowShelf.process (ch, d[i]));
        }
        const float dAmt = p.doubler * 0.005f;
        const float sAmt = p.space * 0.0035f;
        for (int ch = 0; ch < 2; ++ch)
            scratch.copyFrom (ch, 0, b, juce::jmin (ch, nch - 1), 0, n);
        for (int i = 0; i < n; ++i)
        {
            float m = 0.0f;
            for (int ch = 0; ch < nch; ++ch) m += b.getSample (ch, i);
            m /= (float) nch;
            dbl[0].push (m); dbl[1].push (m);
            const auto t1 = dbl[0].read ((float) (fs * (0.011 + 0.0006 * std::sin (lfo * 0.3 * 6.2831853))));
            const auto t2 = dbl[1].read ((float) (fs * (0.017 + 0.0006 * std::sin (lfo * 0.4 * 6.2831853))));
            lfo += 1.0 / fs; if (lfo > 100.0) lfo -= 100.0;
            if (nch == 2) { b.getWritePointer (0)[i] += dAmt * t1; b.getWritePointer (1)[i] += dAmt * t2; }
            else b.getWritePointer (0)[i] += dAmt * 0.5f * (t1 + t2);
        }
        if (sAmt > 0.0f)
        {
            juce::AudioBuffer<float> view (scratch.getArrayOfWritePointers(), 2, n);
            reverb.process (view, 1.6f, 30.0f, false, 0.3f);
            for (int ch = 0; ch < nch; ++ch)
            {
                auto* d = b.getWritePointer (ch);
                for (int i = 0; i < n; ++i)
                {
                    const auto wet = nch == 2 ? view.getSample (ch, i) : 0.5f * (view.getSample (0, i) + view.getSample (1, i));
                    d[i] += sAmt * (wet - 0.45f * d[i]);
                }
            }
        }
    }
private:
    double fs = 48000.0;
    CompModule comp;
    std::array<dsp::DelayLine, 2> dbl;
    dsp::ReverbTank reverb;
    juce::AudioBuffer<float> scratch;
    dsp::Biquad lowShelf, highShelf;
    float lastTone = -999.0f, lastAmount = -999.0f;
    double lfo = 0.0;
};
} // namespace drench
