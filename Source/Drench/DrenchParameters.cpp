#include "DrenchParameters.h"
#include "Suite/SuiteParams.h"
#include <cmath>
#include <unordered_map>
#include <string_view>

namespace drench
{

namespace
{
ChoiceSpec numberChoice (double raw, const char* label)
{
    return { juce::var (raw), juce::String (label) };
}

ChoiceSpec textChoice (const char* raw, const char* label)
{
    return { juce::var (raw), juce::String (label) };
}

bool rawValuesEqual (const juce::var& a, const juce::var& b)
{
    const auto aNumber = a.isInt() || a.isDouble();
    const auto bNumber = b.isInt() || b.isDouble();

    if (aNumber && bNumber)
        return juce::approximatelyEqual ((double) a, (double) b);

    return a.toString() == b.toString();
}

std::vector<ParamSpec> buildParameters()
{
    std::vector<ParamSpec> p;
    p.reserve (123);

    auto addFloat = [&p] (const char* id, const char* label, const char* unit,
                          float minV, float maxV, float defV, bool log, int decimals)
    {
        ParamSpec s;
        s.id = id;
        s.label = label;
        s.unit = unit;
        s.type = ParamType::floatValue;
        s.minValue = minV;
        s.maxValue = maxV;
        s.defaultRaw = defV;
        s.logarithmic = log;
        s.decimals = decimals;
        p.push_back (std::move (s));
    };

    auto addBool = [&p] (const char* id, const char* label, bool defV)
    {
        ParamSpec s;
        s.id = id;
        s.label = label;
        s.type = ParamType::boolValue;
        s.minValue = 0.0f;
        s.maxValue = 1.0f;
        s.defaultRaw = defV ? 1.0f : 0.0f;
        p.push_back (std::move (s));
    };

    auto addChoice = [&p] (const char* id, const char* label, const char* unit,
                           std::vector<ChoiceSpec> choices, int defaultIndex, int decimals = 0)
    {
        ParamSpec s;
        s.id = id;
        s.label = label;
        s.unit = unit;
        s.type = ParamType::choice;
        const int choiceCount = (int) choices.size();
        s.minValue = 0.0f;
        s.maxValue = (float) juce::jmax (0, choiceCount - 1);
        s.decimals = decimals;
        s.defaultChoiceIndex = juce::jlimit (0, juce::jmax (0, choiceCount - 1), defaultIndex);
        s.choices = std::move (choices);
        if (s.choices[(size_t) s.defaultChoiceIndex].rawValue.isDouble()
            || s.choices[(size_t) s.defaultChoiceIndex].rawValue.isInt())
            s.defaultRaw = (float) (double) s.choices[(size_t) s.defaultChoiceIndex].rawValue;
        p.push_back (std::move (s));
    };

    addBool ("master.bypass", "Master Bypass", false);

    // TONE
    addBool ("tone.enabled", "Tone Active", true);
    addFloat ("tone.lowCut", "LOW CUT", "Hz", 20.0f, 500.0f, 55.0f, true, 1);
    addFloat ("tone.highCut", "HIGH CUT", "Hz", 1000.0f, 20000.0f, 16500.0f, true, 0);
    addChoice ("tone.slope", "SLOPE", "dB/oct",
               { numberChoice (12.0, "12dB"), numberChoice (24.0, "24dB"), numberChoice (36.0, "36dB") }, 1);
    addFloat ("tone.tilt", "AIR / TILT", "dB", -6.0f, 6.0f, 0.0f, false, 1);

    // MOVEMENT
    addBool ("movement.enabled", "Movement Active", true);
    addFloat ("movement.mix", "DEPTH / MIX", "%", 0.0f, 100.0f, 40.0f, false, 0);
    addFloat ("movement.rate", "RATE", "Hz", 0.1f, 5.0f, 0.9f, true, 2);
    addChoice ("movement.voices", "VOICES", "",
               { numberChoice (2.0, "2"), numberChoice (4.0, "4"), numberChoice (6.0, "6") }, 1);
    addFloat ("movement.detune", "DETUNE", "%", 0.0f, 100.0f, 28.0f, false, 0);
    addFloat ("movement.spread", "SPREAD", "%", 0.0f, 100.0f, 75.0f, false, 0);

    // SPACE
    addBool ("space.enabled", "Space Active", true);
    addFloat ("space.mix", "MIX", "%", 0.0f, 100.0f, 42.0f, false, 0);
    addChoice ("space.reverbType", "REVERB TYPE", "",
               { textChoice ("HALL", "HALL"), textChoice ("PLATE", "PLATE"),
                 textChoice ("ROOM", "ROOM"), textChoice ("SHIMMER", "SHIMMER"),
                 textChoice ("SPRING", "SPRING") }, 0);
    addChoice ("space.delaySync", "DELAY SYNC", "",
               { textChoice ("1/8", "1/8"), textChoice ("1/8D", "1/8D"),
                 textChoice ("1/4", "1/4"), textChoice ("1/4D", "1/4D"),
                 textChoice ("1/2", "1/2") }, 2);
    addFloat ("space.feedback", "FEEDBACK", "%", 0.0f, 90.0f, 34.0f, false, 0);
    addFloat ("space.decay", "DECAY", "s", 0.4f, 12.0f, 3.4f, true, 1);
    addFloat ("space.preDelay", "PRE-DLY", "ms", 0.0f, 120.0f, 24.0f, false, 0);

    // WIDTH
    addBool ("width.enabled", "Width Active", true);
    addFloat ("width.width", "WIDTH", "%", 0.0f, 200.0f, 118.0f, false, 0);
    addFloat ("width.monoMaker", "MONO LF", "Hz", 20.0f, 300.0f, 110.0f, true, 0);
    addFloat ("width.msBal", "M/S BAL", "%", -100.0f, 100.0f, 0.0f, false, 0);
    addFloat ("width.pan", "PAN", "L/R", -100.0f, 100.0f, 0.0f, false, 0);

    // UNDERWATER
    addBool ("underwater.enabled", "Underwater Active", true);
    addFloat ("underwater.depth", "DEPTH", "%", 0.0f, 100.0f, 48.0f, false, 0);
    addChoice ("underwater.sweep", "SWEEP BARS", "bars",
               { numberChoice (0.0, "OFF"), numberChoice (1.0, "1"), numberChoice (2.0, "2"),
                 numberChoice (4.0, "4"), numberChoice (8.0, "8") }, 3);
    addFloat ("underwater.res", "RES (Q)", "%", 0.0f, 100.0f, 28.0f, false, 0);
    addFloat ("underwater.drive", "DRIVE", "%", 0.0f, 100.0f, 18.0f, false, 0);
    addChoice ("underwater.curve", "CURVE", "",
               { textChoice ("Log", "LOG"), textChoice ("Lin", "LIN") }, 0);

    // OUTPUT
    addBool ("output.enabled", "Output Active", true);
    addFloat ("output.trim", "TRIM", "dB", -18.0f, 18.0f, 0.0f, false, 1);
    addChoice ("output.ceiling", "CEILING", "dBFS",
               { numberChoice (-0.1, "-0.1"), numberChoice (-0.3, "-0.3"),
                 numberChoice (-1.0, "-1.0"), numberChoice (0.0, "OFF") }, 1);
    addChoice ("output.lufsMode", "LUFS Mode", "",
               { textChoice ("M", "M"), textChoice ("S", "S") }, 0);
    addBool ("output.softClip", "SOFT CLIP", false);
    addFloat ("output.masterMix", "WET / DRY", "%", 0.0f, 100.0f, 100.0f, false, 0);
    addBool ("output.monoCheck", "MONO CHECK", false);

    // TAPE DRIVE
    addBool ("tapeDrive.enabled", "Tape Drive Active", true);
    addFloat ("tapeDrive.drive", "DRIVE", "%", 0.0f, 100.0f, 40.0f, false, 0);
    addFloat ("tapeDrive.tone", "TONE", "%", 0.0f, 100.0f, 52.0f, false, 0);
    addChoice ("tapeDrive.speed", "SPEED (IPS)", "IPS",
               { textChoice ("7.5", "7.5"), textChoice ("15", "15"), textChoice ("30", "30") }, 1);
    addFloat ("tapeDrive.trim", "OUTPUT", "dB", -12.0f, 12.0f, 0.0f, false, 1);

    // GLUE COMP
    addBool ("glueComp.enabled", "Glue Comp Active", true);
    addFloat ("glueComp.thresh", "THRESH", "dB", -40.0f, 0.0f, -18.0f, false, 1);
    addChoice ("glueComp.ratio", "RATIO", "",
               { textChoice ("2:1", "2:1"), textChoice ("4:1", "4:1"), textChoice ("10:1", "10:1") }, 1);
    addFloat ("glueComp.attack", "ATTACK", "ms", 1.0f, 100.0f, 14.0f, true, 0);
    addFloat ("glueComp.release", "RELEASE", "ms", 20.0f, 600.0f, 120.0f, true, 0);
    addFloat ("glueComp.makeup", "MAKEUP", "dB", 0.0f, 18.0f, 2.5f, false, 1);

    // PUMP
    addBool ("pump.enabled", "Pump Active", true);
    addFloat ("pump.depth", "DEPTH", "%", 0.0f, 100.0f, 58.0f, false, 0);
    addChoice ("pump.rate", "RATE", "",
               { textChoice ("1/4", "1/4"), textChoice ("1/2", "1/2"), textChoice ("1B", "1 BAR") }, 0);
    addFloat ("pump.shape", "SHAPE", "%", 0.0f, 100.0f, 55.0f, false, 0);
    addFloat ("pump.mix", "MIX", "%", 0.0f, 100.0f, 100.0f, false, 0);

    // LO-FI DRIFT
    addBool ("lofiDrift.enabled", "Lo-Fi Drift Active", true);
    addFloat ("lofiDrift.wobble", "WOBBLE", "%", 0.0f, 100.0f, 42.0f, false, 0);
    addFloat ("lofiDrift.noise", "NOISE", "%", 0.0f, 100.0f, 22.0f, false, 0);
    addFloat ("lofiDrift.bitCrush", "BIT CRUSH", "bit", 4.0f, 16.0f, 12.0f, false, 0);
    addFloat ("lofiDrift.lowPass", "LOW-PASS", "Hz", 1000.0f, 18000.0f, 10500.0f, true, 0);

    // AUTO-PAN
    addBool ("autoPan.enabled", "Auto-Pan Active", true);
    addFloat ("autoPan.depth", "DEPTH", "%", 0.0f, 100.0f, 52.0f, false, 0);
    addChoice ("autoPan.rate", "RATE", "",
               { textChoice ("1/8", "1/8"), textChoice ("1/4", "1/4"),
                 textChoice ("1/2", "1/2"), textChoice ("1B", "1B") }, 2);
    addFloat ("autoPan.phase", "PHASE", "deg", 0.0f, 180.0f, 180.0f, false, 0);
    addFloat ("autoPan.smooth", "SMOOTH", "%", 0.0f, 100.0f, 45.0f, false, 0);

#include "Suite/DrenchParameters.suite.inc"

    // GLOBAL CREATIVE CONTROLS
    addFloat ("master.magnitude", "MAGNITUDE", "%", 0.0f, 100.0f, 100.0f, false, 0);
    addFloat ("tapeDrive.target", "TARGET", "", -100.0f, 100.0f, 0.0f, false, 0);
    addFloat ("glueComp.target", "TARGET", "", -100.0f, 100.0f, 0.0f, false, 0);
    addFloat ("space.target", "TARGET", "", -100.0f, 100.0f, 0.0f, false, 0);
    addFloat ("tone.target", "TARGET", "", -100.0f, 100.0f, 0.0f, false, 0);
    addFloat ("eq.target", "TARGET", "", -100.0f, 100.0f, 0.0f, false, 0);
    addFloat ("comp.target", "TARGET", "", -100.0f, 100.0f, 0.0f, false, 0);
    addFloat ("gate.target", "TARGET", "", -100.0f, 100.0f, 0.0f, false, 0);
    addFloat ("transient.target", "TARGET", "", -100.0f, 100.0f, 0.0f, false, 0);
    addFloat ("deEsser.target", "TARGET", "", -100.0f, 100.0f, 0.0f, false, 0);

    // Focus filters (per-module frequency range) for modules with Target
    auto addFocus = [&p, &addBool, &addFloat] (const char* prefix) {
        juce::String pre (prefix);
        addBool ((pre + ".focusEnabled").toRawUTF8(), (pre + " Focus").toRawUTF8(), false);
        addFloat ((pre + ".focusLow").toRawUTF8(), (pre + " Focus Low").toRawUTF8(), "Hz", 20.0f, 20000.0f, 200.0f, true, 0);
        addFloat ((pre + ".focusHigh").toRawUTF8(), (pre + " Focus High").toRawUTF8(), "Hz", 20.0f, 20000.0f, 8000.0f, true, 0);
    };

    addFocus ("tone");
    addFocus ("eq");
    addFocus ("comp");
    addFocus ("gate");
    addFocus ("transient");
    addFocus ("deEsser");
    addFocus ("space");
    addFocus ("tapeDrive");
    addFocus ("glueComp");

    // Rider
    addBool ("rider.enabled", "Rider Active", true);
    addFloat ("rider.target", "TARGET", "dB", -40.0f, 0.0f, -18.0f, false, 1);
    addFloat ("rider.range", "RANGE", "dB", 0.0f, 12.0f, 6.0f, false, 1);
    addFloat ("rider.speed", "SPEED", "ms", 10.0f, 2000.0f, 300.0f, true, 0);
    addFloat ("rider.floor", "FLOOR", "dBFS", -80.0f, -20.0f, -50.0f, false, 0);
    addBool ("rider.useSc", "MUSIC SC", false);

    // Spacer
    addBool ("spacer.enabled", "Spacer Active", true);
    addFloat ("spacer.amount", "AMOUNT", "%", 0.0f, 100.0f, 50.0f, false, 0);
    addFloat ("spacer.range", "RANGE", "dB", 0.0f, 24.0f, 12.0f, false, 1);
    addFloat ("spacer.attack", "ATTACK", "ms", 0.5f, 100.0f, 5.0f, true, 1);
    addFloat ("spacer.release", "RELEASE", "ms", 10.0f, 1000.0f, 120.0f, true, 0);

    // Multiband
    addBool ("multiband.enabled", "Multiband Active", true);
    addFloat ("multiband.x1", "XOVER 1", "Hz", 40.0f, 500.0f, 120.0f, true, 0);
    addFloat ("multiband.x2", "XOVER 2", "Hz", 300.0f, 4000.0f, 1000.0f, true, 0);
    addFloat ("multiband.x3", "XOVER 3", "Hz", 2000.0f, 14000.0f, 5000.0f, true, 0);
    addFloat ("multiband.th1", "LOW THRESH", "dB", -60.0f, 0.0f, -20.0f, false, 1);
    addFloat ("multiband.ra1", "LOW RATIO", ":1", 1.0f, 20.0f, 2.0f, true, 1);
    addFloat ("multiband.g1", "LOW GAIN", "dB", -12.0f, 12.0f, 0.0f, false, 1);
    addFloat ("multiband.th2", "LO-MID THRESH", "dB", -60.0f, 0.0f, -20.0f, false, 1);
    addFloat ("multiband.ra2", "LO-MID RATIO", ":1", 1.0f, 20.0f, 2.0f, true, 1);
    addFloat ("multiband.g2", "LO-MID GAIN", "dB", -12.0f, 12.0f, 0.0f, false, 1);
    addFloat ("multiband.th3", "HI-MID THRESH", "dB", -60.0f, 0.0f, -20.0f, false, 1);
    addFloat ("multiband.ra3", "HI-MID RATIO", ":1", 1.0f, 20.0f, 2.0f, true, 1);
    addFloat ("multiband.g3", "HI-MID GAIN", "dB", -12.0f, 12.0f, 0.0f, false, 1);
    addFloat ("multiband.th4", "HIGH THRESH", "dB", -60.0f, 0.0f, -20.0f, false, 1);
    addFloat ("multiband.ra4", "HIGH RATIO", ":1", 1.0f, 20.0f, 2.0f, true, 1);
    addFloat ("multiband.g4", "HIGH GAIN", "dB", -12.0f, 12.0f, 0.0f, false, 1);
    addFloat ("multiband.attack", "ATTACK", "ms", 0.1f, 100.0f, 10.0f, true, 1);
    addFloat ("multiband.release", "RELEASE", "ms", 10.0f, 2000.0f, 150.0f, true, 0);
    addFloat ("multiband.mix", "MIX", "%", 0.0f, 100.0f, 100.0f, false, 0);

    // Resonance (Silk Vocal)
    addBool ("resonance.enabled", "Resonance Active", true);
    addFloat ("resonance.depth", "DEPTH", "%", 0.0f, 100.0f, 40.0f, false, 0);
    addFloat ("resonance.low", "LOW", "Hz", 50.0f, 2000.0f, 250.0f, true, 0);
    addFloat ("resonance.high", "HIGH", "Hz", 2000.0f, 16000.0f, 9000.0f, true, 0);
    addFloat ("resonance.speed", "SPEED", "ms", 5.0f, 500.0f, 80.0f, true, 0);
    addFloat ("resonance.mix", "MIX", "%", 0.0f, 100.0f, 100.0f, false, 0);

    // Voice (Voicentric macro)
    addBool ("voice.enabled", "Voice Active", true);
    addFloat ("voice.amount", "AMOUNT", "%", 0.0f, 100.0f, 50.0f, false, 0);
    addFloat ("voice.tone", "TONE", "", -100.0f, 100.0f, 0.0f, false, 0);
    addFloat ("voice.doubler", "DOUBLER", "%", 0.0f, 100.0f, 30.0f, false, 0);
    addFloat ("voice.space", "SPACE", "%", 0.0f, 100.0f, 25.0f, false, 0);

    // Append new parameters to preserve the existing host parameter indices.
    addFloat ("output.threshold", "THRESHOLD", "dB", -30.0f, 0.0f, -0.3f, false, 1);
    addFloat ("output.release", "RELEASE", "ms", 1.0f, 1000.0f, 60.0f, true, 1);

    addBool ("delay.enabled", "Delay Active", true);
    addChoice ("delay.sync", "TIME", "", { textChoice ("1/8", "1/8"), textChoice ("1/8D", "1/8D"), textChoice ("1/4", "1/4"), textChoice ("1/4D", "1/4D"), textChoice ("1/2", "1/2") }, 2);
    addFloat ("delay.feedback", "FEEDBACK", "%", 0, 90, 35, false, 0);
    addFloat ("delay.mix", "MIX", "%", 0, 100, 25, false, 0);
    addBool ("reverb.enabled", "Reverb Active", true);
    addChoice ("reverb.type", "TYPE", "", { textChoice ("HALL", "HALL"), textChoice ("PLATE", "PLATE"), textChoice ("ROOM", "ROOM"), textChoice ("SHIMMER", "SHIMMER"), textChoice ("SPRING", "SPRING") }, 0);
    addFloat ("reverb.decay", "DECAY", "s", 0.4f, 12, 2.4f, true, 1);
    addFloat ("reverb.preDelay", "PRE DELAY", "ms", 0, 120, 24, false, 0);
    addFloat ("reverb.damping", "DAMPING", "%", 0, 100, 35, false, 0);
    addFloat ("reverb.mix", "MIX", "%", 0, 100, 25, false, 0);
    addChoice ("autoPan.wave", "WAVEFORM", "", { textChoice ("BLEND", "BLEND"), textChoice ("SINE", "SINE"), textChoice ("TRI", "TRI"), textChoice ("SAW", "SAW"), textChoice ("SQUARE", "SQUARE") }, 0);
    addBool ("comp.useSc", "External Sidechain", false);
    // Append new parameters to preserve existing host parameter indices.
    addBool ("pump.filterEnabled", "Pump Filter", false);
    addFloat ("pump.cutoffLow", "FILTER LOW", "Hz", 20, 20000, 80, true, 0);
    addFloat ("pump.cutoffHigh", "FILTER HIGH", "Hz", 20, 20000, 18000, true, 0);
    addFloat ("pump.resonance", "RESONANCE", "Q", 0.5f, 5, 0.707f, false, 2);
    addFloat ("pump.filterAmount", "FILTER MIX", "%", 0, 100, 65, false, 0);
    addFloat ("pump.smooth", "SMOOTH", "ms", 0.5f, 20, 3, true, 1);
    addFloat ("pump.phase", "PHASE", "deg", 0, 360, 0, false, 0);
    addBool ("gate.useSc", "Gate External Sidechain", false);
    addBool ("deEsser.useSc", "De-Esser External Sidechain", false);
    addChoice ("comp.model", "Circuit", "",
               { textChoice ("CLEAN", "Clean"), textChoice ("BLACK", "Black FET"),
                 textChoice ("BLUE", "Blue FET") }, 1);
    addChoice ("comp.ratioMode", "FET Ratio", "",
               { textChoice ("4", "4:1"), textChoice ("8", "8:1"), textChoice ("12", "12:1"),
                 textChoice ("20", "20:1"), textChoice ("ALL", "All") }, 0);
    addFloat ("comp.input", "INPUT", "dB", -24.0f, 24.0f, 0.0f, false, 1);
    addBool ("comp.autoMakeup", "Auto makeup", false);
    addBool ("glueComp.voxMode", "Vocal dynamics mode", true);
    addFloat ("glueComp.voxGate", "Gate", "dB", -80, 0, -80, false, 1);
    addFloat ("glueComp.voxGain", "Output gain", "dB", -36, 12, 0, false, 1);
    // Append additional parametric bands without changing existing parameter indices.
    for (int i = 0; i < EqParams::extraBandCount; ++i)
    {
        const auto prefix = "eq.x" + juce::String (i + 1);
        const auto label = "Band " + juce::String (i + 7) + " ";
        const float frequency = 30.0f * std::pow (600.0f, (float) i / 17.0f);
        addBool ((prefix + "On").toRawUTF8(), (label + "Active").toRawUTF8(), false);
        addFloat ((prefix + "Freq").toRawUTF8(), (label + "Frequency").toRawUTF8(), "Hz", 20, 20000, frequency, true, 0);
        addFloat ((prefix + "Gain").toRawUTF8(), (label + "Gain").toRawUTF8(), "dB", -18, 18, 0, false, 1);
        addFloat ((prefix + "Q").toRawUTF8(), (label + "Q").toRawUTF8(), "", 0.1f, 10, 1, true, 2);
        addFloat ((prefix + "Range").toRawUTF8(), (label + "Dynamic range").toRawUTF8(), "dB", -18, 18, 0, false, 1);
        addFloat ((prefix + "Threshold").toRawUTF8(), (label + "Threshold").toRawUTF8(), "dB", -60, 0, -24, false, 1);
    }
    addChoice ("delay.routing", "Routing", "", { textChoice ("STEREO", "Stereo"), textChoice ("PING", "Ping pong"), textChoice ("DUAL", "Dual") }, 0);
    addChoice ("delay.timing", "Sync mode", "", { textChoice ("HOST", "Host"), textChoice ("BPM", "BPM"), textChoice ("MS", "Milliseconds") }, 0);
    addChoice ("delay.rightSync", "Right note", "", { textChoice ("1/8", "1/8"), textChoice ("1/8D", "1/8D"), textChoice ("1/4", "1/4"), textChoice ("1/4D", "1/4D"), textChoice ("1/2", "1/2") }, 2);
    addChoice ("delay.analog", "Analog character", "", { textChoice ("OFF", "Off"), textChoice ("1", "1"), textChoice ("2", "2"), textChoice ("3", "3"), textChoice ("4", "4") }, 0);
    addBool ("delay.reverseL", "Invert left", false);
    addBool ("delay.reverseR", "Invert right", false);
    addBool ("delay.loFi", "LoFi", false);
    addBool ("delay.filterLink", "Link filters", false);
    addFloat ("delay.ms", "TIME L", "ms", 1, 3500, 500, true, 0);
    addFloat ("delay.rightMs", "TIME R", "ms", 1, 3500, 375, true, 0);
    addFloat ("delay.bpm", "BPM", "BPM", 30, 300, 120, false, 1);
    addFloat ("delay.output", "OUTPUT", "dB", -24, 24, 0, false, 1);
    addFloat ("delay.boost", "FEEDBACK DRIVE", "%", 0, 110, 0, false, 0);
    addFloat ("delay.highPass", "HI PASS", "Hz", 0, 20000, 0, false, 0);
    addFloat ("delay.lowPass", "LO PASS", "Hz", 20, 20000, 20000, true, 0);
    addFloat ("delay.modDepth", "MOD DEPTH", "ms", 0, 20, 0, false, 1);
    addFloat ("delay.modRate", "MOD RATE", "Hz", 0.1f, 10, 0.5f, true, 2);
    addBool ("width.imager", "Stereo imager mode", true);
    addBool ("width.msInput", "M/S input", false);
    addFloat ("width.gain", "GAIN", "dB", -24, 24, 0, false, 1);
    addFloat ("width.rotation", "ROTATION", "deg", -45, 45, 0, false, 1);
    addFloat ("width.asymmetry", "ASYMMETRY", "%", -100, 100, 0, false, 0);
    addBool ("reverb.vintage", "Vintage reverb mode", true);
    addChoice ("reverb.vMode", "Reverb algorithm", "", { textChoice ("CONCERT_HALL", "CONCERT HALL"), textChoice ("BRIGHT_HALL", "BRIGHT HALL"), textChoice ("PLATE", "PLATE"), textChoice ("ROOM", "ROOM"), textChoice ("CHAMBER", "CHAMBER"), textChoice ("RANDOM_SPACE", "RANDOM SPACE"), textChoice ("CHORUS_SPACE", "CHORUS SPACE"), textChoice ("AMBIENCE", "AMBIENCE"), textChoice ("SANCTUARY", "SANCTUARY"), textChoice ("DIRTY_HALL", "DIRTY HALL"), textChoice ("DIRTY_PLATE", "DIRTY PLATE"), textChoice ("SMOOTH_PLATE", "SMOOTH PLATE"), textChoice ("SMOOTH_ROOM", "SMOOTH ROOM"), textChoice ("SMOOTH_RANDOM", "SMOOTH RANDOM"), textChoice ("NONLIN", "NONLIN"), textChoice ("CHAOTIC_HALL", "CHAOTIC HALL"), textChoice ("CHAOTIC_CHAMBER", "CHAOTIC CHAMBER"), textChoice ("CHAOTIC_NEUTRAL", "CHAOTIC NEUTRAL"), textChoice ("CATHEDRAL", "CATHEDRAL"), textChoice ("PALACE", "PALACE"), textChoice ("CHAMBER_1979", "CHAMBER 1979"), textChoice ("HALL_1984", "HALL 1984") }, 0);
    addChoice ("reverb.color", "Color", "", { textChoice ("70S", "1970s"), textChoice ("80S", "1980s"), textChoice ("NOW", "Now") }, 1);
    addFloat ("reverb.vDecay", "DECAY", "s", 0.2f, 70, 2.4f, true, 2);
    addFloat ("reverb.size", "SIZE", "%", 10, 200, 100, false, 0);
    addFloat ("reverb.attack", "ATTACK", "%", 0, 100, 50, false, 0);
    addFloat ("reverb.early", "EARLY DIFF", "%", 0, 100, 70, false, 0);
    addFloat ("reverb.late", "LATE DIFF", "%", 0, 100, 75, false, 0);
    addFloat ("reverb.modRate", "MOD RATE", "Hz", 0.05f, 10, 0.7f, true, 2);
    addFloat ("reverb.modDepth", "MOD DEPTH", "%", 0, 100, 30, false, 0);
    addFloat ("reverb.bassMult", "BASS MULT", "x", 0.25f, 4, 1.2f, true, 2);
    addFloat ("reverb.bassFreq", "BASS FREQ", "Hz", 50, 2000, 350, true, 0);
    addFloat ("reverb.highMult", "HIGH MULT", "x", 0.1f, 1.5f, 0.7f, true, 2);
    addFloat ("reverb.highFreq", "HIGH FREQ", "Hz", 1000, 20000, 5000, true, 0);
    addFloat ("reverb.lowCut", "LOW CUT", "Hz", 20, 2000, 20, true, 0);
    addFloat ("reverb.highCut", "HIGH CUT", "Hz", 1000, 20000, 20000, true, 0);
    addBool ("rs56.enabled", "RS56 ENABLED", true);
    addChoice ("rs56.mode", "RS56 MODE", "", { textChoice ("STEREO", "STEREO"), textChoice ("DUO", "DUO"), textChoice ("MS", "MS") }, 0);
    addChoice ("rs56.monitor", "RS56 MONITOR", "", { textChoice ("LEFT_MID", "LEFT_MID"), textChoice ("MONO", "MONO"), textChoice ("STEREO", "STEREO"), textChoice ("RIGHT_SIDE", "RIGHT_SIDE") }, 2);
    addBool ("rs56.phase", "RS56 PHASE", false);
    addFloat ("rs56.outA", "RS56 OUTA", "dB", -24, 12, 0, false, 1);
    addFloat ("rs56.outB", "RS56 OUTB", "dB", -24, 12, 0, false, 1);
    addBool ("rs56.ABassOn", "RS56 ABASSON", true);
    addChoice ("rs56.ABassFreq", "RS56 ABASSFREQ", "", { textChoice ("32", "32"), textChoice ("64", "64"), textChoice ("128", "128"), textChoice ("256", "256") }, 1);
    addChoice ("rs56.ABassShape", "RS56 ABASSSHAPE", "", { textChoice ("LOW_END", "LOW_END"), textChoice ("BLUNT", "BLUNT"), textChoice ("MED_BLUNT", "MED_BLUNT"), textChoice ("MED_SHARP", "MED_SHARP"), textChoice ("SHARP", "SHARP"), textChoice ("HIGH_END", "HIGH_END") }, 0);
    addFloat ("rs56.ABassGain", "RS56 ABASSGAIN", "dB", -20, 20, 0, false, 1);
    addBool ("rs56.ATrebleOn", "RS56 ATREBLEON", true);
    addChoice ("rs56.ATrebleFreq", "RS56 ATREBLEFREQ", "", { textChoice ("512", "512"), textChoice ("1024", "1024"), textChoice ("2048", "2048"), textChoice ("4096", "4096") }, 2);
    addChoice ("rs56.ATrebleShape", "RS56 ATREBLESHAPE", "", { textChoice ("LOW_END", "LOW_END"), textChoice ("BLUNT", "BLUNT"), textChoice ("MED_BLUNT", "MED_BLUNT"), textChoice ("MED_SHARP", "MED_SHARP"), textChoice ("SHARP", "SHARP"), textChoice ("HIGH_END", "HIGH_END") }, 2);
    addFloat ("rs56.ATrebleGain", "RS56 ATREBLEGAIN", "dB", -20, 20, 0, false, 1);
    addBool ("rs56.ATopOn", "RS56 ATOPON", true);
    addChoice ("rs56.ATopFreq", "RS56 ATOPFREQ", "", { textChoice ("5800", "5800"), textChoice ("8192", "8192"), textChoice ("11600", "11600"), textChoice ("16400", "16400") }, 0);
    addChoice ("rs56.ATopShape", "RS56 ATOPSHAPE", "", { textChoice ("LOW_END", "LOW_END"), textChoice ("BLUNT", "BLUNT"), textChoice ("MED_BLUNT", "MED_BLUNT"), textChoice ("MED_SHARP", "MED_SHARP"), textChoice ("SHARP", "SHARP"), textChoice ("HIGH_END", "HIGH_END") }, 5);
    addFloat ("rs56.ATopGain", "RS56 ATOPGAIN", "dB", -20, 20, 0, false, 1);
    addBool ("rs56.BBassOn", "RS56 BBASSON", true);
    addChoice ("rs56.BBassFreq", "RS56 BBASSFREQ", "", { textChoice ("32", "32"), textChoice ("64", "64"), textChoice ("128", "128"), textChoice ("256", "256") }, 1);
    addChoice ("rs56.BBassShape", "RS56 BBASSSHAPE", "", { textChoice ("LOW_END", "LOW_END"), textChoice ("BLUNT", "BLUNT"), textChoice ("MED_BLUNT", "MED_BLUNT"), textChoice ("MED_SHARP", "MED_SHARP"), textChoice ("SHARP", "SHARP"), textChoice ("HIGH_END", "HIGH_END") }, 0);
    addFloat ("rs56.BBassGain", "RS56 BBASSGAIN", "dB", -20, 20, 0, false, 1);
    addBool ("rs56.BTrebleOn", "RS56 BTREBLEON", true);
    addChoice ("rs56.BTrebleFreq", "RS56 BTREBLEFREQ", "", { textChoice ("512", "512"), textChoice ("1024", "1024"), textChoice ("2048", "2048"), textChoice ("4096", "4096") }, 2);
    addChoice ("rs56.BTrebleShape", "RS56 BTREBLESHAPE", "", { textChoice ("LOW_END", "LOW_END"), textChoice ("BLUNT", "BLUNT"), textChoice ("MED_BLUNT", "MED_BLUNT"), textChoice ("MED_SHARP", "MED_SHARP"), textChoice ("SHARP", "SHARP"), textChoice ("HIGH_END", "HIGH_END") }, 2);
    addFloat ("rs56.BTrebleGain", "RS56 BTREBLEGAIN", "dB", -20, 20, 0, false, 1);
    addBool ("rs56.BTopOn", "RS56 BTOPON", true);
    addChoice ("rs56.BTopFreq", "RS56 BTOPFREQ", "", { textChoice ("5800", "5800"), textChoice ("8192", "8192"), textChoice ("11600", "11600"), textChoice ("16400", "16400") }, 0);
    addChoice ("rs56.BTopShape", "RS56 BTOPSHAPE", "", { textChoice ("LOW_END", "LOW_END"), textChoice ("BLUNT", "BLUNT"), textChoice ("MED_BLUNT", "MED_BLUNT"), textChoice ("MED_SHARP", "MED_SHARP"), textChoice ("SHARP", "SHARP"), textChoice ("HIGH_END", "HIGH_END") }, 5);
    addFloat ("rs56.BTopGain", "RS56 BTOPGAIN", "dB", -20, 20, 0, false, 1);
    addBool ("meq5.enabled", "MEQ5 ENABLED", true);
    addBool ("meq5.eqOn", "MEQ5 EQON", true);
    addChoice ("meq5.lowFreq", "MEQ5 LOWFREQ", "", { textChoice ("200", "200"), textChoice ("300", "300"), textChoice ("500", "500"), textChoice ("700", "700"), textChoice ("1000", "1000") }, 0);
    addFloat ("meq5.lowBoost", "MEQ5 LOWBOOST", "dB", 0, 10, 0, false, 1);
    addChoice ("meq5.dipFreq", "MEQ5 DIPFREQ", "", { textChoice ("200", "200"), textChoice ("300", "300"), textChoice ("500", "500"), textChoice ("700", "700"), textChoice ("1000", "1000"), textChoice ("1500", "1500"), textChoice ("2000", "2000"), textChoice ("3000", "3000"), textChoice ("4000", "4000"), textChoice ("5000", "5000"), textChoice ("7000", "7000") }, 0);
    addFloat ("meq5.dip", "MEQ5 DIP", "dB", 0, 10, 0, false, 1);
    addChoice ("meq5.highFreq", "MEQ5 HIGHFREQ", "", { textChoice ("1500", "1500"), textChoice ("2000", "2000"), textChoice ("3000", "3000"), textChoice ("4000", "4000"), textChoice ("5000", "5000") }, 0);
    addFloat ("meq5.highBoost", "MEQ5 HIGHBOOST", "dB", 0, 10, 0, false, 1);
    addFloat ("meq5.gain", "MEQ5 GAIN", "dB", -12, 12, 0, false, 1);
    addBool ("claMix.enabled", "claMix enabled", true);
    addFloat ("claMix.input", "claMix input", "dB", -12, 12, 0, false, 1);
    addFloat ("claMix.bass", "claMix bass", "dB", -10, 10, 0, false, 1);
    addBool ("claMix.bassOn", "claMix bassOn", true);
    addFloat ("claMix.treble", "claMix treble", "dB", -10, 10, 0, false, 1);
    addBool ("claMix.trebleOn", "claMix trebleOn", true);
    addFloat ("claMix.glue", "claMix glue", "dB", -10, 10, 0, false, 1);
    addChoice ("claMix.glueType", "claMix glueType", "", { textChoice ("A", "A"), textChoice ("B", "B") }, 0);
    addBool ("claMix.glueOn", "claMix glueOn", true);
    addFloat ("claMix.drive", "claMix drive", "dB", -10, 10, 0, false, 1);
    addBool ("claMix.driveOn", "claMix driveOn", true);
    addFloat ("claMix.output", "claMix output", "dB", -12, 12, 0, false, 1);
    addChoice ("claMix.meter", "claMix meter", "", { textChoice ("INPUT", "INPUT"), textChoice ("OUTPUT", "OUTPUT"), textChoice ("GR", "GR") }, 1);
    addFloat ("claMix.calL", "claMix calL", "dB", -24, -6, -18, false, 1);
    addFloat ("claMix.calR", "claMix calR", "dB", -24, -6, -18, false, 1);
    addBool ("claMix.link", "claMix link", false);
    addBool ("godParticle.enabled", "godParticle enabled", true);
    addFloat ("godParticle.input", "godParticle input", "dB", -18, 18, 0, false, 1);
    addFloat ("godParticle.output", "godParticle output", "dB", -18, 18, 0, false, 1);
    addFloat ("godParticle.low", "godParticle low", "dB", -12, 12, 0, false, 1);
    addFloat ("godParticle.mid", "godParticle mid", "dB", -12, 12, 0, false, 1);
    addFloat ("godParticle.high", "godParticle high", "dB", -12, 12, 0, false, 1);
    addBool ("godParticle.eqOn", "godParticle eqOn", true);
    addFloat ("godParticle.character", "godParticle character", "%", 0, 100, 50, false, 1);
    addBool ("godParticle.characterOn", "godParticle characterOn", true);
    addFloat ("godParticle.limitGain", "godParticle limitGain", "dB", 0, 18, 0, false, 1);
    addBool ("godParticle.limitOn", "godParticle limitOn", true);
    addBool ("drumButter.enabled", "drumButter enabled", true);
    addFloat ("drumButter.magnitude", "drumButter magnitude", "%", 0, 100, 100, false, 1);
    addFloat ("drumButter.boom", "drumButter boom", "%", 0, 100, 66.858, false, 1);
    addFloat ("drumButter.shack", "drumButter shack", "%", 0, 100, 25, false, 1);
    addFloat ("drumButter.shift", "drumButter shift", "%", -100, 100, 0, false, 1);
    addFloat ("drumButter.space", "drumButter space", "%", 0, 100, 13.805, false, 1);
    addFloat ("drumButter.comp", "drumButter comp", "%", 0, 100, 69.025, false, 1);
    addFloat ("drumButter.sat", "drumButter sat", "%", 0, 100, 14.08, false, 1);
    addFloat ("drumButter.more", "drumButter more", "%", 0, 100, 16.484, false, 1);
    addFloat ("drumButter.boomThresh", "drumButter boomThresh", "%", 0, 100, 20, false, 1);
    addFloat ("drumButter.boomPitch", "drumButter boomPitch", "Hz", 30, 180, 55, false, 1);
    addFloat ("drumButter.boomDecay", "drumButter boomDecay", "ms", 20, 800, 180, false, 1);
    addFloat ("drumButter.shackThresh", "drumButter shackThresh", "%", 0, 100, 60, false, 1);
    addFloat ("drumButter.shackDecay", "drumButter shackDecay", "ms", 10, 500, 120, false, 1);
    addFloat ("drumButter.spaceWidth", "drumButter spaceWidth", "%", 0, 100, 90, false, 1);
    addFloat ("drumButter.preDelay", "drumButter preDelay", "ms", 0, 100, 14, false, 1);
    addChoice ("drumButter.compMode", "drumButter compMode", "", { textChoice ("1", "1"), textChoice ("2", "2"), textChoice ("3", "3"), textChoice ("4", "4"), textChoice ("5", "5"), textChoice ("6", "6") }, 0);
    addChoice ("drumButter.satMode", "drumButter satMode", "", { textChoice ("1", "1"), textChoice ("2", "2"), textChoice ("3", "3"), textChoice ("4", "4"), textChoice ("5", "5"), textChoice ("6", "6") }, 2);
    addFloat ("drumButter.satFlavor", "drumButter satFlavor", "%", 0, 100, 50, false, 1);
    addChoice ("drumButter.moreMode", "drumButter moreMode", "", { textChoice ("1", "1"), textChoice ("2", "2"), textChoice ("3", "3") }, 1);
    addBool ("wlm.enabled", "wlm enabled", true);
    addBool ("wlm.running", "wlm running", true);
    addBool ("wlm.reset", "wlm reset", false);
    addFloat ("wlm.target", "wlm target", "LUFS", -36, -5, -23, false, 1);
    addFloat ("wlm.peak", "wlm peak", "dBTP", -12, 0, -1, false, 1);
    addChoice ("wlm.method", "wlm method", "", { textChoice ("ITU-R BS.1770", "ITU-R BS.1770") }, 0);
    addBool ("wlm.highPass", "wlm highPass", false);
    addFloat ("wlm.hpFreq", "wlm hpFreq", "Hz", 20, 1000, 80, false, 1);
    addBool ("wlm.lowPass", "wlm lowPass", false);
    addFloat ("wlm.lpFreq", "wlm lpFreq", "Hz", 1000, 20000, 18000, false, 1);
    addBool ("wavesTune.enabled", "wavesTune enabled", true);
    addBool ("wavesTune.correctionOn", "wavesTune correctionOn", true);
    addFloat ("wavesTune.speed", "wavesTune speed", "ms", 0, 200, 20, false, 1);
    addFloat ("wavesTune.transition", "wavesTune transition", "ms", 0, 100, 60, false, 1);
    addFloat ("wavesTune.amount", "wavesTune amount", "%", 0, 100, 100, false, 1);
    addFloat ("wavesTune.reference", "wavesTune reference", "Hz", 420, 460, 440, false, 1);
    addFloat ("wavesTune.toleranceTime", "wavesTune toleranceTime", "ms", 0, 200, 0, false, 1);
    addFloat ("wavesTune.toleranceCents", "wavesTune toleranceCents", "ct", 0, 100, 0, false, 1);
    addBool ("wavesTune.vibratoOn", "wavesTune vibratoOn", false);
    addFloat ("wavesTune.vibratoDepth", "wavesTune vibratoDepth", "%", 0, 100, 50, false, 1);
    addChoice ("wavesTune.root", "wavesTune root", "", { textChoice ("C", "C"), textChoice ("C#", "C#"), textChoice ("D", "D"), textChoice ("D#", "D#"), textChoice ("E", "E"), textChoice ("F", "F"), textChoice ("F#", "F#"), textChoice ("G", "G"), textChoice ("G#", "G#"), textChoice ("A", "A"), textChoice ("A#", "A#"), textChoice ("B", "B") }, 0);
    addChoice ("wavesTune.scale", "wavesTune scale", "", { textChoice ("CHROMATIC", "CHROMATIC"), textChoice ("MAJOR", "MAJOR"), textChoice ("MINOR", "MINOR"), textChoice ("DORIAN", "DORIAN"), textChoice ("MIXOLYDIAN", "MIXOLYDIAN"), textChoice ("PENTATONIC", "PENTATONIC") }, 0);
    // Append new parameters to preserve existing automation indices.
    addChoice ("gate.mode", "Gate processing mode", "",
        { textChoice ("NOISE", "Noise reduction"), textChoice ("GATE", "Gate") }, 0);
    addFloat ("gate.reduction", "Noise reduction", "%", 0, 100, 50, false, 1);
    // Append shape choices to preserve the indices of existing automation.
    for (int i = 0; i < EqParams::extraBandCount; ++i)
    {
        const auto id = "eq.x" + juce::String (i + 1) + "Shape";
        const auto label = "Band " + juce::String (i + 7) + " shape";
        addChoice (id.toRawUTF8(), label.toRawUTF8(), "",
            { textChoice ("BELL", "Bell"), textChoice ("LOW_SHELF", "Low shelf"),
              textChoice ("HIGH_SHELF", "High shelf"), textChoice ("NOTCH", "Notch"),
              textChoice ("BAND_PASS", "Band pass"), textChoice ("HIGH_PASS", "High pass"),
              textChoice ("LOW_PASS", "Low pass") }, 0);
    }
    return p;
}

} // namespace

const juce::StringArray& moduleIds()
{
    static const juce::StringArray ids {
        "tone", "movement", "space", "width", "underwater", "output",
        "tapeDrive", "glueComp", "pump", "lofiDrift", "autoPan",
        "input", "eq", "comp", "gate", "transient", "deEsser",
        "rider", "spacer", "multiband", "resonance", "voice", "delay", "reverb", "rs56", "meq5", "claMix", "godParticle", "drumButter", "wlm", "wavesTune"
    };
    return ids;
}

const std::vector<ParamSpec>& allParameters()
{
    static const auto parameters = buildParameters();
    return parameters;
}

const ParamSpec* findParameter (juce::StringRef id)
{
    for (const auto& spec : allParameters())
        if (spec.id == id)
            return &spec;

    return nullptr;
}

int parameterIndexForId (juce::StringRef id)
{
    const auto& parameters = allParameters();
    for (int i = 0; i < (int) parameters.size(); ++i)
        if (parameters[(size_t) i].id == id)
            return i;

    return -1;
}

juce::NormalisableRange<float> makeLogRange (float minValue, float maxValue)
{
    return juce::NormalisableRange<float> (
        minValue, maxValue,
        [] (float start, float end, float norm)
        {
            return start * std::pow (end / start, juce::jlimit (0.0f, 1.0f, norm));
        },
        [] (float start, float end, float value)
        {
            const auto clamped = juce::jlimit (start, end, value);
            return std::log (clamped / start) / std::log (end / start);
        });
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    for (const auto& spec : allParameters())
    {
        const juce::ParameterID id { spec.id, 1 };

        switch (spec.type)
        {
            case ParamType::floatValue:
            {
                auto range = spec.logarithmic
                                 ? makeLogRange (spec.minValue, spec.maxValue)
                                 : juce::NormalisableRange<float> (spec.minValue, spec.maxValue);
                auto attributes = juce::AudioParameterFloatAttributes().withLabel (spec.unit);
                layout.add (std::make_unique<juce::AudioParameterFloat> (
                    id, spec.label, range, spec.defaultRaw, attributes));
                break;
            }

            case ParamType::boolValue:
                layout.add (std::make_unique<juce::AudioParameterBool> (
                    id, spec.label, spec.defaultRaw >= 0.5f));
                break;

            case ParamType::choice:
            {
                juce::StringArray labels;
                for (const auto& choice : spec.choices)
                    labels.add (choice.label);

                layout.add (std::make_unique<juce::AudioParameterChoice> (
                    id, spec.label, labels, spec.defaultChoiceIndex));
                break;
            }
        }
    }

    return layout;
}

int choiceIndexForRaw (const ParamSpec& spec, const juce::var& rawValue)
{
    for (int i = 0; i < (int) spec.choices.size(); ++i)
        if (rawValuesEqual (spec.choices[(size_t) i].rawValue, rawValue))
            return i;

    return -1;
}

juce::var choiceRawForIndex (const ParamSpec& spec, int index)
{
    if (! juce::isPositiveAndBelow (index, (int) spec.choices.size()))
        return {};

    return spec.choices[(size_t) index].rawValue;
}

juce::var choiceRawForIndex (juce::StringRef id, int index)
{
    if (auto* spec = findParameter (id))
        return choiceRawForIndex (*spec, index);

    return {};
}

int choiceIndexForRaw (juce::StringRef id, const juce::var& rawValue)
{
    if (auto* spec = findParameter (id))
        return choiceIndexForRaw (*spec, rawValue);

    return -1;
}


// O(1) parameter index lookup (no allocation, no string comparisons per block)
int parameterIndexForRawId (const char* id)
{
    static const auto table = []() -> std::unordered_map<std::string_view, int>
    {
        std::unordered_map<std::string_view, int> t;
        const auto& ps = allParameters();
        for (int i = 0; i < (int) ps.size(); ++i)
            t.emplace (std::string_view (ps[(size_t) i].id.toRawUTF8()), i);
        return t;
    }();
    const auto it = table.find (std::string_view (id));
    return it != table.end() ? it->second : -1;
}


} // namespace drench
