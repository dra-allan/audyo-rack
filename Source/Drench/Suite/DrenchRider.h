#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <cmath>
#include "../DrenchDsp.h"
#include "SuiteParams.h"

namespace drench
{
/** Vocal Rider: slow automatic gain riding toward a target RMS, optionally
relative to a music sidechain. Holds gain below the floor so breaths and noise are not pushed up. */
class RiderModule
{
public:
    void prepare (double sampleRate, int)
    {
        fs = sampleRate > 0.0 ? sampleRate : 48000.0;
        detCoef = (float) std::exp (-1.0 / (0.05 * fs));
        reset();
    }
    void reset() { msMain = msSc = 0.0f; gainDb = 0.0f; rideDb.store (0.0f); }
    float getRideDb() const noexcept { return rideDb.load(); }
    void process (juce::AudioBuffer<float>& b, const RiderParams& p, const juce::AudioBuffer<float>* sc)
    {
        const int nch = juce::jmin (2, b.getNumChannels()), n = b.getNumSamples();
        if (nch == 0 || n == 0) return;
        const int scCh = sc != nullptr ? juce::jmin (2, sc->getNumChannels()) : 0;
        const bool useSc = p.useSidechain && scCh > 0 && sc->getNumSamples() >= n;
        const float c = detCoef;
        const float speed = std::exp (-1.0f / (juce::jmax (0.001f, p.speedMs * 0.001f) * (float) fs));
        for (int i = 0; i < n; ++i)
        {
            float e = 0.0f;
            for (int ch = 0; ch < nch; ++ch) { const auto x = b.getSample (ch, i); e += x * x; }
            msMain = c * msMain + (1.0f - c) * (e / (float) nch);
            float target = p.targetDb;
            if (useSc)
            {
                float s = 0.0f;
                for (int ch = 0; ch < scCh; ++ch) { const auto x = sc->getSample (ch, i); s += x * x; }
                msSc = c * msSc + (1.0f - c) * (s / (float) scCh);
                target = 10.0f * std::log10 (msSc + 1.0e-12f) + (p.targetDb + 18.0f);
            }
            const auto levelDb = 10.0f * std::log10 (msMain + 1.0e-12f);
            if (levelDb > p.floorDb)
            {
                const auto want = juce::jlimit (-p.rangeDb, p.rangeDb, target - levelDb);
                gainDb = speed * gainDb + (1.0f - speed) * want;
            }
            const auto g = std::exp (gainDb * 0.11512925f);
            for (int ch = 0; ch < nch; ++ch)
                b.getWritePointer (ch)[i] *= g;
        }
        rideDb.store (gainDb);
    }
private:
    double fs = 48000.0;
    float detCoef = 0.999f, msMain = 0.0f, msSc = 0.0f, gainDb = 0.0f;
    std::atomic<float> rideDb { 0.0f };
};
} // namespace drench
