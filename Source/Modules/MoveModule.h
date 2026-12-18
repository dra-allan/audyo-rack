#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include "../Rack/Module.h"

namespace audyo
{

/**
 * MOVE - stereo tremolo / auto-pan.
 *
 * A free-running LFO modulates channel gain between 1 and (1 - depth).
 * The stereo control offsets the right channel's LFO phase up to 180 degrees,
 * so at full stereo the image sweeps between the speakers.
 */
class MoveModule : public Module
{
public:
    static constexpr const char* kTypeId = "move";

    MoveModule();

    juce::String getTypeId() const override { return kTypeId; }
    juce::String getDisplayName() const override { return "MOVE"; }
    juce::String getDescription() const override { return "Stereo tremolo / auto-pan movement"; }
    juce::Colour getAccentColour() const override { return juce::Colour (0xff35d0a5); }

    void prepare (double sampleRate, int maxBlockSize) override;
    void reset() override;
    void process (juce::AudioBuffer<float>& buffer, const ProcessContext& context) override;

private:
    static float wave (int shape, float phase) noexcept;

    juce::SmoothedValue<float> rateSmoothed, depthSmoothed, stereoSmoothed;
    double currentSampleRate = 44100.0;
    double phase = 0.0;
    float gainSmoothL = 1.0f;
    float gainSmoothR = 1.0f;
    float gainSmoothCoeff = 1.0f;
};

} // namespace audyo
