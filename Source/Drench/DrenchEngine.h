#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <memory>
#include <vector>
#include "DrenchModules.h"

namespace drench
{

class DrenchEngine
{
public:
    DrenchEngine();
    static constexpr int copyCount = 24;
    int getCopyType (int bank) const noexcept { return copyTypes[(size_t) bank].load (std::memory_order_acquire); }
    void setCopyParameters (int bank, const DrenchParamState& p)
    {
        if (getCopyType (bank) >= 0) copyEngines[(size_t) bank]->setParameters (p);
    }
    int readCopyVisual (int bank, int type, float* l, float* r, int n) noexcept
    {
        return getCopyType (bank) >= 0 ? copyEngines[(size_t) bank]->readModuleVisual (type, l, r, n) : 0;
    }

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

    static constexpr int visualModuleCount = 32;
    static bool hasVisualTap (int index) noexcept
    {
        switch (index)
        {
            case 0: case 3: case 4: case 7: case 8: case 10: case 12: case 13: case 14:
            case 15: case 16: case 17: case 18: case 19: case 20: case 22: case 23:
                return true;
            default: return false;
        }
    }
    struct GateVisualBlock { float input = 0.0f, output = 0.0f; int samples = 0; };
    int readGateVisual (GateVisualBlock* destination, int capacity) noexcept;
    void enableVisuals (bool enabled) noexcept
    {
        visualEnabled.store (enabled, std::memory_order_relaxed);
        for (auto& child : copyEngines) if (child != nullptr) child->enableVisuals (enabled);
    }
    int readModuleVisual (int index, float* left, float* right, int capacity) noexcept;

    float getClaMeter (int bank, int channel) const noexcept
    {
        const auto* engine = bank < 0 ? this : copyEngines[(size_t) bank].get();
        return engine != nullptr ? engine->claMixModule.meter (channel) : -100.0f;
    }

    std::array<float, 5> getWlmValues (int bank = -1) const noexcept
    {
        const auto* engine = bank < 0 ? this : copyEngines[(size_t) bank].get();
        if (engine == nullptr) return { -100, -100, -100, 0, -100 };
        const auto& m = engine->wlmModule;
        return { m.momentary(), m.shortTerm(), m.integrated(), m.range(), m.peak() };
    }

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
    // Single audio-thread producer and editor-thread consumer. Full rings drop new samples.
    struct VisualTap
    {
        std::array<float, 8192> left {}, right {};
        std::atomic<uint32_t> read { 0 }, write { 0 };
    };
    std::unique_ptr<VisualTap[]> visualTaps { std::make_unique<VisualTap[]> (visualModuleCount) };
    std::array<GateVisualBlock, 8192> gateVisualBlocks {};
    std::atomic<uint32_t> gateVisualRead { 0 }, gateVisualWrite { 0 };
    void writeGateVisual (float input, float output, int samples) noexcept;
    std::atomic<bool> visualEnabled { false };
    void writeModuleVisual (int index, const juce::AudioBuffer<float>& buffer) noexcept;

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

    ClaMixModule claMixModule;
    GodParticleModule godParticleModule;
    DrumButterModule drumButterModule;
    WlmModule wlmModule;
    WavesTuneModule wavesTuneModule;
    Rs56Module rs56Module;
    Meq5Module meq5Module;
    ToneModule toneModule;
    MovementModule movementModule;
    SpaceModule spaceModule;
    DelayModule delayModule;
    ReverbModule reverbModule;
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

    std::array<std::unique_ptr<DrenchEngine>, copyCount> copyEngines;
    std::array<std::atomic<int>, copyCount> copyTypes;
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

    // Each module owns its crossover history. The difference bands reconstruct
    // the input exactly when the focused processor is at unity.
    struct FocusSplitter
    {
        dsp::Biquad lowFilter, highFilter;
        double sampleRate = 48000.0;
        float lastLow = -1.0f, lastHigh = -1.0f;
        void prepare (double sr, int) { sampleRate = sr; lastLow = lastHigh = -1; reset(); }
        void reset() { lowFilter.reset(); highFilter.reset(); }
        void setFrequencies (float lowHz, float highHz)
        {
            lowHz = juce::jlimit (10.0f, (float) sampleRate * 0.44f, lowHz);
            highHz = juce::jlimit (lowHz + 1.0f, (float) sampleRate * 0.45f, highHz);
            if (lowHz != lastLow) { lowFilter.setLowPass (sampleRate, lowHz); lastLow = lowHz; }
            if (highHz != lastHigh) { highFilter.setLowPass (sampleRate, highHz); lastHigh = highHz; }
        }
        void split (const juce::AudioBuffer<float>& input, juce::AudioBuffer<float>& low,
                    juce::AudioBuffer<float>& mid, juce::AudioBuffer<float>& high, juce::AudioBuffer<float>&)
        {
            const int channels = juce::jmin (2, input.getNumChannels()), samples = input.getNumSamples();
            for (int ch = 0; ch < channels; ++ch)
                for (int i = 0; i < samples; ++i)
                {
                    const float x = input.getSample (ch, i);
                    const float l = lowFilter.process (ch, x), h = highFilter.process (ch, x);
                    low.setSample (ch, i, l);
                    mid.setSample (ch, i, h - l);
                    high.setSample (ch, i, x - h);
                }
        }
        void merge (juce::AudioBuffer<float>& output, const juce::AudioBuffer<float>& low,
                    const juce::AudioBuffer<float>& mid, const juce::AudioBuffer<float>& high)
        {
            for (int ch = 0; ch < mid.getNumChannels(); ++ch)
                for (int i = 0; i < mid.getNumSamples(); ++i)
                    output.setSample (ch, i, low.getSample (ch, i) + mid.getSample (ch, i) + high.getSample (ch, i));
        }
    };
    std::array<FocusSplitter, visualModuleCount> focusSplitters;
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
