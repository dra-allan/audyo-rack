#pragma once

#include <juce_dsp/juce_dsp.h>
#include "../Rack/Module.h"

namespace audyo
{

/**
 * CUT - multimode roll-off filter with optional saturation.
 *
 * Modes: LP 12/24, HP 12/24, BP 12/24. The 24 dB modes run two 12 dB TPT
 * stages in series. Drive is a normalised tanh saturator placed before the
 * filter, so the resonance still shapes the saturated signal.
 */
class CutModule : public Module
{
public:
    static constexpr const char* kTypeId = "cut";

    CutModule();

    juce::String getTypeId() const override { return kTypeId; }
    juce::String getDisplayName() const override { return "CUT"; }
    juce::String getDescription() const override { return "Low / high / band roll-off with drive"; }
    juce::Colour getAccentColour() const override { return juce::Colour (0xffe8703a); }

    void prepare (double sampleRate, int maxBlockSize) override;
    void reset() override;
    void process (juce::AudioBuffer<float>& buffer, const ProcessContext& context) override;

private:
    using Filter = juce::dsp::StateVariableTPTFilter<float>;

    static float clampCutoff (float hz, double sampleRate) noexcept;
    static float mapResonance (float normalised) noexcept;

    Filter stage1, stage2;
    juce::SmoothedValue<float> cutoffSmoothed, resonanceSmoothed, driveSmoothed;
    double currentSampleRate = 44100.0;
    float lastCutoff = -1.0f;
    float lastResonance = -1.0f;
};

} // namespace audyo
