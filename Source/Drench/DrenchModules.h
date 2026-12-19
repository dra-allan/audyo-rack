#pragma once

#include "DrenchDsp.h"
#include "Suite/SuiteParams.h"
#include "Suite/DrenchEq.h"
#include "Suite/DrenchComp.h"
#include "Suite/DrenchGate.h"
#include "Suite/DrenchTransient.h"
#include "Suite/DrenchInput.h"
#include "Suite/DrenchDeEsser.h"
#include "Suite/DrenchRider.h"
#include "Suite/DrenchSpacer.h"
#include "Suite/DrenchMultiband.h"
#include "Suite/DrenchResonance.h"
#include "Suite/DrenchVoice.h"

namespace drench
{

struct ToneParams
{
    bool enabled = true;
    float lowCut = 55.0f;
    float highCut = 16500.0f;
    int slope = 24;
    float tilt = 0.0f;
    float target = 0.0f;
    bool focusEnabled = false;
    float focusLow = 200.0f;
    float focusHigh = 8000.0f;
};

struct MovementParams
{
    bool enabled = true;
    float mix = 40.0f;
    float rate = 0.9f;
    int voices = 4;
    float detune = 28.0f;
    float spread = 75.0f;
};

struct SpaceParams
{
    bool enabled = true;
    float mix = 42.0f;
    int reverbType = 0;
    int delaySync = 2;
    float feedback = 34.0f;
    float decay = 3.4f;
    float preDelay = 24.0f;
    float target = 0.0f;
    bool focusEnabled = false;
    float focusLow = 200.0f;
    float focusHigh = 8000.0f;
};

struct DelayParams
{
    bool enabled = true;
    int sync = 2;
    float feedback = 35.0f, mix = 25.0f;
};

struct ReverbParams
{
    bool enabled = true;
    int type = 0;
    float decay = 2.4f, preDelay = 24.0f, mix = 25.0f, damping = 35.0f;
};

struct WidthParams
{
    bool enabled = true;
    float width = 118.0f;
    float monoMaker = 110.0f;
    float msBal = 0.0f;
    float pan = 0.0f;
};

struct UnderwaterParams
{
    bool enabled = true;
    float depth = 48.0f;
    int sweepBars = 4;
    float resonance = 28.0f;
    float drive = 18.0f;
    bool curveLog = true;
};

struct OutputParams
{
    bool enabled = true;
    float trim = 0.0f;
    float ceiling = -0.3f;
    float threshold = -0.3f;
    float releaseMs = 60.0f;
    bool lufsMomentary = true;
    bool softClip = false;
    float masterMix = 100.0f;
    bool monoCheck = false;
};

struct TapeDriveParams
{
    bool enabled = true;
    float drive = 40.0f;
    float tone = 52.0f;
    int speed = 1;
    float trim = 0.0f;
    float target = 0.0f;
    bool focusEnabled = false;
    float focusLow = 200.0f;
    float focusHigh = 8000.0f;
};

struct GlueCompParams
{
    bool enabled = true;
    float threshold = -18.0f;
    float ratio = 4.0f;
    float attack = 14.0f;
    float release = 120.0f;
    float makeup = 2.5f;
    float target = 0.0f;
    bool focusEnabled = false;
    float focusLow = 200.0f;
    float focusHigh = 8000.0f;
};

struct PumpParams
{
    bool enabled = true;
    float depth = 58.0f;
    float rateBeats = 1.0f;
    float shape = 55.0f;
    float mix = 100.0f;
    bool filterEnabled = false;
    float cutoffLow = 80.0f, cutoffHigh = 18000.0f, resonance = 0.707f;
    float filterAmount = 65.0f, smoothMs = 3.0f, phaseDegrees = 0.0f;
};

struct LofiDriftParams
{
    bool enabled = true;
    float wobble = 42.0f;
    float noise = 22.0f;
    float bitCrush = 12.0f;
    float lowPass = 10500.0f;
};

struct AutoPanParams
{
    bool enabled = true;
    float depth = 52.0f;
    float rateBeats = 2.0f;
    float phaseDegrees = 180.0f;
    float smooth = 45.0f;
    int wave = 0;
};

struct DrenchParamState
{
    bool masterBypass = false;
    float magnitude = 100.0f;
    ToneParams tone;
    MovementParams movement;
    SpaceParams space;
    DelayParams delay;
    ReverbParams reverb;
    WidthParams width;
    UnderwaterParams underwater;
    OutputParams output;
    TapeDriveParams tapeDrive;
    GlueCompParams glueComp;
    PumpParams pump;
    LofiDriftParams lofiDrift;
    AutoPanParams autoPan;
    InputParams input;
    EqParams eq;
    CompParams comp;
    GateParams gate;
    TransientParams transient;
    DeEsserParams deEsser;
    RiderParams rider;
    SpacerParams spacer;
    MultibandParams multiband;
    ResonanceParams resonance;
    VoiceParams voice;
};

struct TransportState
{
    double bpm = 120.0;
    double ppqPosition = 0.0;
    bool isPlaying = false;
    bool hostPositionValid = false;
};

//==============================================================================
class ToneModule
{
public:
    void prepare (double sampleRate, int maximumBlockSize);
    void reset();
    void process (juce::AudioBuffer<float>& buffer, const ToneParams& params);

private:
    void updateCoefficients (const ToneParams& params);

    drench::dsp::Biquad highPass[3];
    drench::dsp::Biquad lowPass[3];
    drench::dsp::Biquad tilt;
    double currentSampleRate = 48000.0;
    int activeSlope = 0;
    float lastLowCut = -1.0f;
    float lastHighCut = -1.0f;
    float lastTilt = -100.0f;
};

//==============================================================================
class MovementModule
{
public:
    void prepare (double sampleRate, int maximumBlockSize);
    void reset();
    void process (juce::AudioBuffer<float>& buffer, const MovementParams& params);

private:
    static constexpr int maxVoices = 6;
    std::array<std::array<drench::dsp::DelayLine, maxVoices>, 2> delays;
    double currentSampleRate = 48000.0;
    double phase = 0.0;
    juce::SmoothedValue<float> wetMix;
};

//==============================================================================
class SpaceModule
{
public:
    void prepare (double sampleRate, int maximumBlockSize);
    void reset();
    void process (juce::AudioBuffer<float>& buffer, const SpaceParams& params, const TransportState& transport);

private:
    std::array<drench::dsp::DelayLine, 2> delayLines;
    drench::dsp::ReverbTank reverb;
    juce::AudioBuffer<float> reverbScratch;
    double currentSampleRate = 48000.0;
    int currentVariant = -1;
    juce::SmoothedValue<float> wetMix;
};

class DelayModule
{
public:
    void prepare (double sampleRate, int maximumBlockSize);
    void reset();
    void process (juce::AudioBuffer<float>&, const DelayParams&, const TransportState&);
private:
    std::array<dsp::DelayLine, 2> lines;
    juce::SmoothedValue<float> delayTime, feedback, wet;
    double rate = 48000.0;
};

class ReverbModule
{
public:
    void prepare (double sampleRate, int maximumBlockSize);
    void reset();
    void process (juce::AudioBuffer<float>&, const ReverbParams&);
private:
    dsp::ReverbTank tank;
    juce::AudioBuffer<float> scratch;
    juce::SmoothedValue<float> wet;
    int variant = -1;
};

//==============================================================================
class WidthModule
{
public:
    void prepare (double sampleRate, int maximumBlockSize);
    void reset();
    void process (juce::AudioBuffer<float>& buffer, const WidthParams& params);

private:
    drench::dsp::Biquad lowPass1;
    drench::dsp::Biquad lowPass2;
    drench::dsp::Biquad highPass1;
    drench::dsp::Biquad highPass2;
    double currentSampleRate = 48000.0;
    float lastMonoMaker = -1.0f;
};

//==============================================================================
class UnderwaterModule
{
public:
    void prepare (double sampleRate, int maximumBlockSize);
    void reset();
    void process (juce::AudioBuffer<float>& buffer, const UnderwaterParams& params, const TransportState& transport);

private:
    drench::dsp::Biquad lowPass;
    double currentSampleRate = 48000.0;
    double freePhase = 0.0;
    juce::SmoothedValue<float> cutoff;
};

//==============================================================================
class OutputModule
{
public:
    void prepare (double sampleRate, int maximumBlockSize);
    void reset();
    void process (juce::AudioBuffer<float>& buffer, const juce::AudioBuffer<float>& dryInput,
                  const OutputParams& params);

    float getGainReductionDb() const noexcept { return lastGainReductionDb; }

private:
    drench::dsp::Limiter limiter;
    double currentSampleRate = 48000.0;
    juce::SmoothedValue<float> mix;
    juce::SmoothedValue<float> trimGain;
    float lastGainReductionDb = 0.0f;
};

//==============================================================================
class TapeDriveModule
{
public:
    void prepare (double sampleRate, int maximumBlockSize);
    void reset();
    void process (juce::AudioBuffer<float>& buffer, const TapeDriveParams& params);

private:
    void updateTone (const TapeDriveParams& params);

    drench::dsp::Biquad lowShelf;
    drench::dsp::Biquad highShelf;
    drench::dsp::Biquad lowPass;
    double currentSampleRate = 48000.0;
    int currentSpeed = -1;
    float lastTone = -100.0f;
};

//==============================================================================
class GlueCompModule
{
public:
    void prepare (double sampleRate, int maximumBlockSize);
    void reset();
    void process (juce::AudioBuffer<float>& buffer, const GlueCompParams& params);

private:
    double currentSampleRate = 48000.0;
    float envelopeDb = -100.0f;
};

//==============================================================================
class PumpModule
{
public:
    void prepare (double sampleRate, int maximumBlockSize);
    void reset();
    void process (juce::AudioBuffer<float>& buffer, const PumpParams& params, const TransportState& transport);

private:
    double currentSampleRate = 48000.0;
    double freePhase = 0.0;
    juce::SmoothedValue<float> mix;
    float smoothedGain = 1.0f, gainCoefficient = 0.0f;
    std::array<float, 2> filterIc1 {}, filterIc2 {};
};

//==============================================================================
class LofiDriftModule
{
public:
    void prepare (double sampleRate, int maximumBlockSize);
    void reset();
    void process (juce::AudioBuffer<float>& buffer, const LofiDriftParams& params);

private:
    std::array<drench::dsp::DelayLine, 2> delayLines;
    drench::dsp::Biquad lowPass;
    drench::dsp::OnePole noiseFilterL;
    drench::dsp::OnePole noiseFilterR;
    juce::Random random { 0x4c4f4649 };
    double currentSampleRate = 48000.0;
    double phase = 0.0;
    float lastLowPass = -1.0f;
};

//==============================================================================
class AutoPanModule
{
public:
    void prepare (double sampleRate, int maximumBlockSize);
    void reset();
    void process (juce::AudioBuffer<float>& buffer, const AutoPanParams& params, const TransportState& transport);

private:
    double currentSampleRate = 48000.0;
    double freePhase = 0.0;
    juce::SmoothedValue<float> leftGain;
    juce::SmoothedValue<float> rightGain;
};

} // namespace drench
