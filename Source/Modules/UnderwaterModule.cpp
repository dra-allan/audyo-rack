#include "UnderwaterModule.h"
#include <cmath>

namespace audyo
{

namespace
{
constexpr int kControlInterval = 16;
constexpr float kSmoothingSeconds = 0.02f;
constexpr int kNumDivisions = 8;
constexpr double kDivisionBeats[kNumDivisions] = { 4.0, 2.0, 1.0, 0.5, 0.25, 2.0 / 3.0, 1.0 / 3.0, 0.75 };
}

UnderwaterModule::UnderwaterModule()
{
    addParam ({ "division", "DIVISION", 0.0f, (float) (kNumDivisions - 1), 2.0f, 1.0f, 0.0f, {},
                juce::StringArray { "1/1", "1/2", "1/4", "1/8", "1/16", "1/4T", "1/8T", "1/8." } });
    addParam ({ "shape", "SHAPE", 0.0f, 3.0f, 0.0f, 1.0f, 0.0f, {},
                juce::StringArray { "TRIANGLE", "DOWN", "UP", "SINE" } });
    addParam ({ "cutoff", "CUTOFF", 80.0f, 8000.0f, 600.0f, 0.0f, 800.0f, "Hz", {} });
    addParam ({ "depth", "DEPTH", 0.0f, 3.0f, 1.5f, 0.0f, 0.0f, "oct", {} });
    addParam ({ "resonance", "RESO", 0.0f, 1.0f, 0.55f, 0.0f, 0.0f, "%", {} });
}

float UnderwaterModule::clampCutoff (float hz, double sampleRate) noexcept
{
    const float maxCutoff = juce::jmin (20000.0f, 0.45f * (float) sampleRate);
    return juce::jlimit (20.0f, juce::jmax (20.0f, maxCutoff), hz);
}

double UnderwaterModule::beatsPerCycle (int divisionIndex) noexcept
{
    return kDivisionBeats[juce::jlimit (0, kNumDivisions - 1, divisionIndex)];
}

float UnderwaterModule::sweepPosition (int shape, float p) noexcept
{
    p -= std::floor (p);

    switch (shape)
    {
        case 0: return 1.0f - std::abs (2.0f * p - 1.0f);                           // TRIANGLE: closed -> open -> closed
        case 1: return 1.0f - p;                                                    // DOWN: open -> closed
        case 2: return p;                                                           // UP: closed -> open
        default: return 0.5f - 0.5f * std::cos (p * juce::MathConstants<float>::twoPi); // SINE
    }
}

void UnderwaterModule::prepare (double sampleRate, int maxBlockSize)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;

    juce::dsp::ProcessSpec spec { currentSampleRate, (juce::uint32) juce::jmax (1, maxBlockSize), 2 };
    filter.prepare (spec);
    filter.setType (juce::dsp::StateVariableTPTFilterType::lowpass);

    const double controlRate = currentSampleRate / (double) kControlInterval;
    centreSmoothed.reset (controlRate, kSmoothingSeconds);
    depthSmoothed.reset (controlRate, kSmoothingSeconds);
    resonanceSmoothed.reset (controlRate, kSmoothingSeconds);

    reset();
}

void UnderwaterModule::reset()
{
    filter.reset();

    centreSmoothed.setCurrentAndTargetValue (juce::jlimit (80.0f, 8000.0f, getParam (2).get()));
    depthSmoothed.setCurrentAndTargetValue (juce::jlimit (0.0f, 3.0f, getParam (3).get()));
    resonanceSmoothed.setCurrentAndTargetValue (juce::jlimit (0.0f, 1.0f, getParam (4).get()));

    freeRunningPhase = 0.0;
    lastCutoff = -1.0f;
    lastResonance = -1.0f;
}

void UnderwaterModule::process (juce::AudioBuffer<float>& buffer, const ProcessContext& context)
{
    const int numChannels = juce::jmin (2, buffer.getNumChannels());
    const int numSamples = buffer.getNumSamples();
    if (numChannels <= 0 || numSamples <= 0)
        return;

    const int division = getParam (0).getChoiceIndex();
    const int shape = getParam (1).getChoiceIndex();
    const double cycleBeats = beatsPerCycle (division);
    const double bpm = (context.bpm > 0.0 && std::isfinite (context.bpm)) ? context.bpm : 120.0;

    double phase = freeRunningPhase;
    if (context.hostPositionValid && std::isfinite (context.ppqPosition))
    {
        const double raw = context.ppqPosition / cycleBeats;
        phase = raw - std::floor (raw);
    }

    const double phaseIncrement = (bpm / 60.0) / currentSampleRate / cycleBeats;

    centreSmoothed.setTargetValue (juce::jlimit (80.0f, 8000.0f, getParam (2).get()));
    depthSmoothed.setTargetValue (juce::jlimit (0.0f, 3.0f, getParam (3).get()));
    resonanceSmoothed.setTargetValue (juce::jlimit (0.0f, 1.0f, getParam (4).get()));

    for (int i = 0; i < numSamples; ++i)
    {
        if ((i % kControlInterval) == 0)
        {
            const float position = sweepPosition (shape, (float) phase);
            const float lfo = position * 2.0f - 1.0f;

            const float centre = centreSmoothed.getNextValue();
            const float octaves = depthSmoothed.getNextValue();
            const float res = resonanceSmoothed.getNextValue();
            const float resonance = 0.7f + res * res * 11.3f;

            const float cutoff = clampCutoff (centre * std::pow (2.0f, octaves * lfo), currentSampleRate);

            if (cutoff != lastCutoff || resonance != lastResonance)
            {
                filter.setCutoffFrequency (cutoff);
                filter.setResonance (resonance);
                lastCutoff = cutoff;
                lastResonance = resonance;
            }
        }

        for (int ch = 0; ch < numChannels; ++ch)
            buffer.setSample (ch, i, filter.processSample (ch, buffer.getSample (ch, i)));

        phase += phaseIncrement;
        if (phase >= 1.0)
            phase -= std::floor (phase);
    }

    freeRunningPhase = phase;
}

} // namespace audyo
