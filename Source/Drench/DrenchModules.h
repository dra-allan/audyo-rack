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
    int routing = 0, timing = 0, rightSync = 2, analog = 0;
    bool reverseL = false, reverseR = false, loFi = false, filterLink = false;
    float ms = 500, rightMs = 375, bpm = 120, output = 0, boost = 0;
    float highPass = 0, lowPass = 20000, modDepth = 0, modRate = 0.5f;
};

struct ReverbParams
{
    bool enabled = true;
    int type = 0;
    float decay = 2.4f, preDelay = 24.0f, mix = 25.0f, damping = 35.0f;
    bool vintage = true;
    int vMode = 0, color = 1;
    float vDecay = 2.4f, size = 100, attack = 50, early = 70, late = 75;
    float modRate = 0.7f, modDepth = 30, bassMult = 1.2f, bassFreq = 350;
    float highMult = 0.7f, highFreq = 5000, lowCut = 20, highCut = 20000;
};

struct WidthParams
{
    bool enabled = true;
    float width = 118.0f;
    float monoMaker = 110.0f;
    float msBal = 0.0f;
    float pan = 0.0f;
    bool imager = true, msInput = false;
    float gain = 0.0f, rotation = 0.0f, asymmetry = 0.0f;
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
    bool voxMode = true;
    float gateDb = -80.0f;
    float outputDb = 0.0f;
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

struct Rs56Params
{
    bool enabled = true;
    int mode = 0;
    int monitor = 2;
    bool phase = false;
    float outA = 0.0f;
    float outB = 0.0f;
    bool ABassOn = true;
    int ABassFreq = 1;
    int ABassShape = 0;
    float ABassGain = 0.0f;
    bool ATrebleOn = true;
    int ATrebleFreq = 2;
    int ATrebleShape = 2;
    float ATrebleGain = 0.0f;
    bool ATopOn = true;
    int ATopFreq = 0;
    int ATopShape = 5;
    float ATopGain = 0.0f;
    bool BBassOn = true;
    int BBassFreq = 1;
    int BBassShape = 0;
    float BBassGain = 0.0f;
    bool BTrebleOn = true;
    int BTrebleFreq = 2;
    int BTrebleShape = 2;
    float BTrebleGain = 0.0f;
    bool BTopOn = true;
    int BTopFreq = 0;
    int BTopShape = 5;
    float BTopGain = 0.0f;
};

struct Meq5Params
{
    bool enabled = true;
    bool eqOn = true;
    int lowFreq = 0;
    float lowBoost = 0.0f;
    int dipFreq = 0;
    float dip = 0.0f;
    int highFreq = 0;
    float highBoost = 0.0f;
    float gain = 0.0f;
};

struct ClaMixParams
{
    bool enabled = true;
    float input = 0.0f;
    float bass = 0.0f;
    bool bassOn = true;
    float treble = 0.0f;
    bool trebleOn = true;
    float glue = 0.0f;
    int glueType = 0;
    bool glueOn = true;
    float drive = 0.0f;
    bool driveOn = true;
    float output = 0.0f;
    int meter = 1;
    float calL = -18.0f;
    float calR = -18.0f;
    bool link = false;
};

struct GodParticleParams
{
    bool enabled = true;
    float input = 0.0f;
    float output = 0.0f;
    float low = 0.0f;
    float mid = 0.0f;
    float high = 0.0f;
    bool eqOn = true;
    float character = 50.0f;
    bool characterOn = true;
    float limitGain = 0.0f;
    bool limitOn = true;
};

struct DrumButterParams
{
    bool enabled = true;
    float magnitude = 100.0f;
    float boom = 66.858f;
    float shack = 25.0f;
    float shift = 0.0f;
    float space = 13.805f;
    float comp = 69.025f;
    float sat = 14.08f;
    float more = 16.484f;
    float boomThresh = 20.0f;
    float boomPitch = 55.0f;
    float boomDecay = 180.0f;
    float shackThresh = 60.0f;
    float shackDecay = 120.0f;
    float spaceWidth = 90.0f;
    float preDelay = 14.0f;
    int compMode = 0;
    int satMode = 2;
    float satFlavor = 50.0f;
    int moreMode = 1;
};

struct WlmParams
{
    bool enabled = true;
    bool running = true;
    bool reset = false;
    float target = -23.0f;
    float peak = -1.0f;
    int method = 0;
    bool highPass = false;
    float hpFreq = 80.0f;
    bool lowPass = false;
    float lpFreq = 18000.0f;
};

struct WavesTuneParams
{
    bool enabled = true;
    bool correctionOn = true;
    float speed = 20.0f;
    float transition = 60.0f;
    float amount = 100.0f;
    float reference = 440.0f;
    float toleranceTime = 0.0f;
    float toleranceCents = 0.0f;
    bool vibratoOn = false;
    float vibratoDepth = 50.0f;
    int root = 0;
    int scale = 0;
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
    Rs56Params rs56;
    Meq5Params meq5;
    ClaMixParams claMix;
    GodParticleParams godParticle;
    DrumButterParams drumButter;
    WlmParams wlm;
    WavesTuneParams wavesTune;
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

#include "Suite/DrenchPassiveEq.h"

#include "Suite/DrenchBonus.h"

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
    juce::SmoothedValue<float> delayTime, rightTime, feedback, wet, outputGain;
    std::array<float, 2> hpState {}, lpState {}, held {};
    double rate = 48000.0, phase = 0.0, holdPhase = 1.0;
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
    float gateGain = 1.0f, compGain = 1.0f, limitGain = 1.0f;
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
