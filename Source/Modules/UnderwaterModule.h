#pragma once

#include <juce_dsp/juce_dsp.h>
#include "../Rack/Module.h"

namespace audyo
{

/**
 * UNDERWATER - tempo-synced low-pass sweep.
 *
 * The sweep phase is derived from the host PPQ position divided by the chosen
 * note division, so every bar starts the same way no matter when playback
 * starts. When the host gives no position the module free-runs at the reported
 * tempo (120 BPM fallback).
 */
class UnderwaterModule : public Module
{
public:
    static constexpr const char* kTypeId = "underwater";

    UnderwaterModule();

    juce::String getTypeId() const override { return kTypeId; }
    juce::String getDisplayName() const override { return "UNDERWATER"; }
    juce::String getDescription() const override { return "Tempo-synced sweeping low-pass"; }
    juce::Colour getAccentColour() const override { return juce::Colour (0xff2f9bff); }

    void prepare (double sampleRate, int maxBlockSize) override;
    void reset() override;
    void process (juce::AudioBuffer<float>& buffer, const ProcessContext& context) override;

private:
    static float sweepPosition (int shape, float phase) noexcept;
    static double beatsPerCycle (int divisionIndex) noexcept;
    static float clampCutoff (float hz, double sampleRate) noexcept;

    juce::dsp::StateVariableTPTFilter<float> filter;
    juce::SmoothedValue<float> centreSmoothed, depthSmoothed, resonanceSmoothed;
    double currentSampleRate = 44100.0;
    double freeRunningPhase = 0.0;
    float lastCutoff = -1.0f;
    float lastResonance = -1.0f;
};

} // namespace audyo
