#include "DrenchParameters.h"
#include <unordered_map>
#include <string_view>

#include <cmath>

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
    return p;
}

} // namespace

const juce::StringArray& moduleIds()
{
    static const juce::StringArray ids {
        "tone", "movement", "space", "width", "underwater", "output",
        "tapeDrive", "glueComp", "pump", "lofiDrift", "autoPan",
        "input", "eq", "comp", "gate", "transient", "deEsser",
        "rider", "spacer", "multiband", "resonance", "voice", "delay", "reverb"
    };
    return ids;
    return ids;
    return ids;
    return ids;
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
