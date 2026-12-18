#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include "../Rack/Module.h"
#include <vector>

namespace audyo
{

/**
 * SPACE - stereo reverb with pre-delay and a one-pole tone control.
 *
 * Built on juce::Reverb (Freeverb). The module outputs wet only; the rack's
 * per-slot dry/wet mix decides how much of the dry signal stays.
 */
class SpaceModule : public Module
{
public:
    static constexpr const char* kTypeId = "space";

    SpaceModule();

    juce::String getTypeId() const override { return kTypeId; }
    juce::String getDisplayName() const override { return "SPACE"; }
    juce::String getDescription() const override { return "Stereo reverb with pre-delay and tone"; }
    juce::Colour getAccentColour() const override { return juce::Colour (0xff9b6bff); }
    float getDefaultDryWet() const override { return 0.35f; }

    void prepare (double sampleRate, int maxBlockSize) override;
    void reset() override;
    void process (juce::AudioBuffer<float>& buffer, const ProcessContext& context) override;

private:
    juce::Reverb reverb;
    juce::Reverb::Parameters lastReverbParams;
    bool reverbParamsValid = false;

    std::vector<float> preDelayLeft, preDelayRight;
    int preDelayWritePos = 0;
    juce::SmoothedValue<float> preDelaySmoothed;

    juce::SmoothedValue<float> toneSmoothed;
    float toneCoeff = 1.0f;
    float toneStateL = 0.0f;
    float toneStateR = 0.0f;

    std::vector<float> monoRightScratch;
    double currentSampleRate = 44100.0;

    float readPreDelay (const std::vector<float>& ring, float delaySamples) const noexcept;
};

} // namespace audyo
