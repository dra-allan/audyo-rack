#pragma once

#include "DrenchModules.h"

namespace drench
{

class DrenchEngine
{
public:
    DrenchEngine();

    void prepare (double sampleRate, int maximumBlockSize);
    void reset();
    void releaseResources();

    void setParameters (const DrenchParamState& newParameters);
    DrenchParamState getParameters() const;

    /** Sets the serial chain order using module IDs. Unknown IDs are ignored. */
    void setOrder (const juce::StringArray& moduleIds);
    juce::StringArray getOrder() const;

    void process (juce::AudioBuffer<float>& buffer, const TransportState& transport);

    float getPeakDbL() const noexcept { return peakDbL.load(); }
    float getPeakDbR() const noexcept { return peakDbR.load(); }
    float getMomentaryLufs() const noexcept { return loudness.momentaryLufs.load(); }
    float getShortTermLufs() const noexcept { return loudness.shortTermLufs.load(); }
    float getGainReductionDb() const noexcept { return gainReductionDb.load(); }

    double getSampleRate() const noexcept { return currentSampleRate; }

private:
    void processChunk (juce::AudioBuffer<float>& buffer, const TransportState& transport);
    void processModule (int moduleIndex, juce::AudioBuffer<float>& buffer,
                        const DrenchParamState& params, const TransportState& transport);

    ToneModule toneModule;
    MovementModule movementModule;
    SpaceModule spaceModule;
    WidthModule widthModule;
    UnderwaterModule underwaterModule;
    OutputModule outputModule;
    TapeDriveModule tapeDriveModule;
    GlueCompModule glueCompModule;
    PumpModule pumpModule;
    LofiDriftModule lofiDriftModule;
    AutoPanModule autoPanModule;

    juce::SpinLock parameterLock;
    DrenchParamState currentParameters;

    juce::SpinLock orderLock;
    std::array<int, 11> chainOrder { 0, 1, 2, 3, 4, 5, -1, -1, -1, -1, -1 };
    int chainLength = 6;

    juce::AudioBuffer<float> dryBuffer;
    juce::SmoothedValue<float> bypassMix;
    dsp::LoudnessMeter loudness;
    std::atomic<float> peakDbL { -60.0f };
    std::atomic<float> peakDbR { -60.0f };
    std::atomic<float> gainReductionDb { 0.0f };
    double currentSampleRate = 48000.0;
    int maximumBlock = 512;
    bool isPrepared = false;
};

} // namespace drench
