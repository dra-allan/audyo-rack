#pragma once

#include <array>

// Parameter state for the suite modules. Filled by buildParameterState() in
// PluginProcessor.cpp from the host parameters declared in
// DrenchParameters.suite.inc. Include this from DrenchModules.h and add the
// structs to DrenchParamState (input, eq, comp, gate, transient, deEsser).

namespace drench
{

struct InputParams
{
    bool  enabled = true;
    float gainDb = 0.0f;
    bool  invert = false;
    float pan = 0.0f;         // -100..100
    bool  mono = false;
};

struct EqBandParams
{
    bool  on = false;
    float freq = 1000.0f;
    float gainDb = 0.0f;      // unused for HP/LP
    float q = 0.71f;          // unused for HP/LP
    int   slopeDbPerOct = 12; // HP/LP only: 12, 24, 36, 48
};

struct EqParams
{
    bool  enabled = true;
    float outGainDb = 0.0f;
    EqBandParams hp, lowShelf, bell1, bell2, highShelf, lp;
    static constexpr int extraBandCount = 18;
    struct DynamicBell
    {
        EqBandParams band;
        // Bell, low shelf, high shelf, notch, band pass, high pass, low pass.
        int shape = 0;
        float rangeDb = 0.0f;
        float thresholdDb = -24.0f;
    };
    std::array<DynamicBell, extraBandCount> extra;
    float target = 0.0f;
    bool focusEnabled = false;
    float focusLow = 200.0f;
    float focusHigh = 8000.0f;
};

struct CompParams
{
    int model = 1;       // 0 clean, 1 black FET, 2 blue FET
    int ratioMode = 0;   // 4, 8, 12, 20, all
    float inputDb = 0.0f;
    bool autoMakeup = false;
    bool  enabled = true;
    float thresholdDb = -18.0f;
    float ratio = 4.0f;
    float attackMs = 10.0f;
    float releaseMs = 120.0f;
    float kneeDb = 6.0f;
    float scHpfHz = 20.0f;
    float mixPct = 100.0f;
    bool  rmsDetect = false;
    bool useSidechain = false;
    float makeupDb = 0.0f;
    float target = 0.0f;
    bool focusEnabled = false;
    float focusLow = 200.0f;
    float focusHigh = 8000.0f;
};

struct GateParams
{
    bool noiseReduction = false;
    float reduction = 50.0f;
    bool useSidechain = false;
    bool  enabled = true;
    float thresholdDb = -45.0f;
    float rangeDb = -60.0f;
    float attackMs = 0.5f;
    float holdMs = 50.0f;
    float releaseMs = 150.0f;
    float scHpfHz = 20.0f;
    float target = 0.0f;
    bool focusEnabled = false;
    float focusLow = 200.0f;
    float focusHigh = 8000.0f;
};

struct TransientParams
{
    bool  enabled = true;
    float attack = 0.0f;      // -100..100
    float sustain = 0.0f;     // -100..100
    float target = 0.0f;
    bool focusEnabled = false;
    float focusLow = 200.0f;
    float focusHigh = 8000.0f;
};

struct DeEsserParams
{
    bool useSidechain = false;
    bool  enabled = true;
    float thresholdDb = -30.0f;
    float freqHz = 6500.0f;
    float ratio = 4.0f;
    float attackMs = 1.0f;
    float releaseMs = 60.0f;
    float mixPct = 100.0f;
    float target = 0.0f;
    bool focusEnabled = false;
    float focusLow = 200.0f;
    float focusHigh = 8000.0f;
};



struct RiderParams
{
    bool enabled = true;
    float targetDb = -18.0f;
    float rangeDb = 6.0f;
    float speedMs = 300.0f;
    float floorDb = -50.0f;
    bool useSidechain = false;
};


struct SpacerParams
{
    bool enabled = true;
    float amount = 50.0f;
    float rangeDb = 12.0f;
    float attackMs = 5.0f;
    float releaseMs = 120.0f;
};


struct MultibandParams
{
    bool enabled = true;
    float x1 = 120.0f, x2 = 1000.0f, x3 = 5000.0f;
    std::array<float, 4> threshDb { -20.0f, -20.0f, -20.0f, -20.0f };
    std::array<float, 4> ratio { 2.0f, 2.0f, 2.0f, 2.0f };
    std::array<float, 4> gainDb { 0.0f, 0.0f, 0.0f, 0.0f };
    float attackMs = 10.0f, releaseMs = 150.0f, mixPct = 100.0f;
};


struct ResonanceParams
{
    bool enabled = true;
    float depth = 40.0f;
    float focusLow = 250.0f;
    float focusHigh = 9000.0f;
    float speedMs = 80.0f;
    float mixPct = 100.0f;
};


struct VoiceParams
{
    bool enabled = true;
    float amount = 50.0f;
    float tone = 0.0f;
    float doubler = 30.0f;
    float space = 25.0f;
};
} // namespace drench
