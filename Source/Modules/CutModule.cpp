#include "CutModule.h"

namespace audyo
{

namespace
{
constexpr float kSmoothingSeconds = 0.02f;
constexpr int kModeCount = 6;
}

CutModule::CutModule()
{
    addParam ({ "mode", "MODE", 0.0f, (float) (kModeCount - 1), 0.0f, 1.0f, 0.0f, {},
                juce::StringArray { "LP 12", "LP 24", "HP 12", "HP 24", "BP 12", "BP 24" } });
    addParam ({ "cutoff", "CUTOFF", 20.0f, 20000.0f, 6000.0f, 0.0f, 1000.0f, "Hz", {} });
    addParam ({ "resonance", "RESO", 0.0f, 1.0f, 0.2f, 0.0f, 0.0f, "%", {} });
    addParam ({ "drive", "DRIVE", 0.0f, 18.0f, 0.0f, 0.0f, 0.0f, "dB", {} });
}

float CutModule::clampCutoff (float hz, double sampleRate) noexcept
{
    const float maxCutoff = juce::jmin (20000.0f, 0.45f * (float) sampleRate);
    return juce::jlimit (20.0f, juce::jmax (20.0f, maxCutoff), hz);
}

float CutModule::mapResonance (float normalised) noexcept
{
    const float n = juce::jlimit (0.0f, 1.0f, normalised);
    return 0.5f + n * n * 15.5f;
}

void CutModule::prepare (double sampleRate, int maxBlockSize)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;

    juce::dsp::ProcessSpec spec { currentSampleRate, (juce::uint32) juce::jmax (1, maxBlockSize), 2 };
    stage1.prepare (spec);
    stage2.prepare (spec);

    cutoffSmoothed.reset (currentSampleRate, kSmoothingSeconds);
    resonanceSmoothed.reset (currentSampleRate, kSmoothingSeconds);
    driveSmoothed.reset (currentSampleRate, kSmoothingSeconds);

    reset();
}

void CutModule::reset()
{
    stage1.reset();
    stage2.reset();

    cutoffSmoothed.setCurrentAndTargetValue (clampCutoff (getParam (1).get(), currentSampleRate));
    resonanceSmoothed.setCurrentAndTargetValue (mapResonance (getParam (2).get()));
    driveSmoothed.setCurrentAndTargetValue (getParam (3).get());

    lastCutoff = -1.0f;
    lastResonance = -1.0f;
}

void CutModule::process (juce::AudioBuffer<float>& buffer, const ProcessContext&)
{
    const int numChannels = juce::jmin (2, buffer.getNumChannels());
    const int numSamples = buffer.getNumSamples();
    if (numChannels <= 0 || numSamples <= 0)
        return;

    const int mode = getParam (0).getChoiceIndex();
    Filter::Type type = Filter::Type::lowpass;
    bool secondStage = false;

    switch (mode)
    {
        case 0: type = Filter::Type::lowpass; break;
        case 1: type = Filter::Type::lowpass; secondStage = true; break;
        case 2: type = Filter::Type::highpass; break;
        case 3: type = Filter::Type::highpass; secondStage = true; break;
        case 4: type = Filter::Type::bandpass; break;
        default: type = Filter::Type::bandpass; secondStage = true; break;
    }

    stage1.setType (type);
    if (secondStage)
        stage2.setType (type);

    cutoffSmoothed.setTargetValue (clampCutoff (getParam (1).get(), currentSampleRate));
    resonanceSmoothed.setTargetValue (mapResonance (getParam (2).get()));
    driveSmoothed.setTargetValue (getParam (3).get());

    for (int i = 0; i < numSamples; ++i)
    {
        const float cutoff = cutoffSmoothed.getNextValue();
        const float resonance = resonanceSmoothed.getNextValue();

        if (cutoff != lastCutoff || resonance != lastResonance)
        {
            stage1.setCutoffFrequency (cutoff);
            stage1.setResonance (resonance);
            if (secondStage)
            {
                stage2.setCutoffFrequency (cutoff);
                stage2.setResonance (resonance);
            }
            lastCutoff = cutoff;
            lastResonance = resonance;
        }

        const float driveDb = driveSmoothed.getNextValue();
        const bool useDrive = driveDb > 0.01f;
        const float driveGain = useDrive ? juce::Decibels::decibelsToGain (driveDb) : 1.0f;
        const float driveNormalise = useDrive ? 1.0f / std::tanh (driveGain) : 1.0f;

        for (int ch = 0; ch < numChannels; ++ch)
        {
            float sample = buffer.getSample (ch, i);

            if (useDrive)
                sample = std::tanh (sample * driveGain) * driveNormalise;

            sample = stage1.processSample (ch, sample);

            if (secondStage)
                sample = stage2.processSample (ch, sample);

            buffer.setSample (ch, i, sample);
        }
    }
}

} // namespace audyo
