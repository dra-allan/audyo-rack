#pragma once

#include <algorithm>
#include <vector>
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

    void process (juce::AudioBuffer<float>& buffer, const TransportState& transport,
                      const juce::AudioBuffer<float>* sidechain = nullptr);

    float getPeakDbL() const noexcept { return peakDbL.load(); }
    float getPeakDbR() const noexcept { return peakDbR.load(); }
    float getMomentaryLufs() const noexcept { return loudness.momentaryLufs.load(); }
    float getShortTermLufs() const noexcept { return loudness.shortTermLufs.load(); }
    float getGainReductionDb() const noexcept { return gainReductionDb.load(); }
    float getIntegratedLufs() const noexcept { return loudness.integratedLufs.load(); }
    float getLoudnessRange() const noexcept { return loudness.loudnessRange.load(); }
    float getTruePeakDb() const noexcept { return loudness.truePeakDb.load(); }
    void resetLoudnessHistory() noexcept { loudness.requestHistoryReset(); }

    double getSampleRate() const noexcept { return currentSampleRate; }
    int getLatencySamples() const noexcept { return latencySamples; }

private:
    struct TargetDetector
    {
        void prepare (double sampleRate);
        void reset();
        float nextWeight (float left, float right) noexcept;

        double currentSampleRate = 48000.0;
        float fastAttack = 0.9f, fastRelease = 0.99f;
        float slowAttack = 0.99f, slowRelease = 0.999f;
        float fastEnv = 0.0f, slowEnv = 0.0f;
    };

    void processChunk (juce::AudioBuffer<float>& buffer, const TransportState& transport,
                           const juce::AudioBuffer<float>* sidechain);
    const juce::AudioBuffer<float>* currentSidechain = nullptr;
    void applyDelay (std::array<dsp::DelayLine, 2>& lines, juce::AudioBuffer<float>& buffer,
                     int channels, int samples);
    void applyMagnitude (DrenchParamState& params, float magnitude) const;
    void beginTarget (juce::AudioBuffer<float>& buffer, float target, TargetDetector& detector);
    void finishTarget (juce::AudioBuffer<float>& buffer);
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
    InputModule inputModule;
    EqModule eqModule;
    CompModule compModule;
    GateModule gateModule;
    TransientModule transientModule;
    DeEsserModule deEsserModule;
    RiderModule riderModule;
    SpacerModule spacerModule;
    MultibandModule multibandModule;
    ResonanceModule resonanceModule;
    VoiceModule voiceModule;

    juce::SpinLock parameterLock;
    DrenchParamState currentParameters;

    juce::SpinLock orderLock;
    std::vector<int> chainOrder;
    std::vector<int> processOrder;
    int chainLength = 6;

    juce::AudioBuffer<float> dryBuffer;
    std::array<dsp::DelayLine, 2> dryLatency;
    std::array<dsp::DelayLine, 2> endpointLatency;
    int latencySamples = 72;
    juce::SmoothedValue<float> bypassMix;
    juce::SmoothedValue<float> magnitude;
    bool magnitudePrimed = false;
    TargetDetector spaceTargetDetector;
    TargetDetector tapeDriveTargetDetector;
    TargetDetector glueCompTargetDetector;
    TargetDetector toneTargetDetector;
    TargetDetector eqTargetDetector;
    TargetDetector compTargetDetector;
    TargetDetector gateTargetDetector;
    TargetDetector transientTargetDetector;
    TargetDetector deEsserTargetDetector;

    // Focus filter bank (placeholder)
    struct FocusSplitter
    {
        void prepare (double /*sampleRate*/, int /*maxBlock*/) {}
        void setFrequencies (float /*lowHz*/, float /*highHz*/) {}
        void split (juce::AudioBuffer<float>& buffer, juce::AudioBuffer<float>& low, juce::AudioBuffer<float>& mid, juce::AudioBuffer<float>& high, juce::AudioBuffer<float>& /*temp*/)
        {
            low.clear();
            high.clear();
            mid = buffer;
        }
        void merge (juce::AudioBuffer<float>& buffer, const juce::AudioBuffer<float>& low, const juce::AudioBuffer<float>& mid, const juce::AudioBuffer<float>& high)
        {
            buffer = mid;
            buffer.addFrom (0, 0, low, 0, 0, low.getNumSamples(), 1.0f);
            buffer.addFrom (1, 0, low, 0, 0, low.getNumSamples(), 1.0f);
            buffer.addFrom (0, 0, high, 0, 0, high.getNumSamples(), 1.0f);
            buffer.addFrom (1, 0, high, 0, 0, high.getNumSamples(), 1.0f);
        }
    };
    FocusSplitter focusSplitter;
    juce::AudioBuffer<float> focusLow, focusMid, focusHigh, focusTemp;

    juce::AudioBuffer<float> targetWeight;
    juce::AudioBuffer<float> targetRemainder;
    dsp::LoudnessMeter loudness;
    std::atomic<float> peakDbL { -60.0f };
    std::atomic<float> peakDbR { -60.0f };
    std::atomic<float> gainReductionDb { 0.0f };
    double currentSampleRate = 48000.0;
    int maximumBlock = 512;
    bool isPrepared = false;
};

} // namespace drench
