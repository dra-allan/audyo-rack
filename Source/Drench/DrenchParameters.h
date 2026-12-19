#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>

namespace drench
{

enum class ParamType
{
    floatValue,
    boolValue,
    choice
};

struct ChoiceSpec
{
    juce::var rawValue;
    juce::String label;
};

struct ParamSpec
{
    juce::String id;
    juce::String label;
    juce::String unit;
    ParamType type = ParamType::floatValue;
    float minValue = 0.0f;
    float maxValue = 1.0f;
    float defaultRaw = 0.0f;
    bool logarithmic = false;
    int decimals = 0;
    int defaultChoiceIndex = 0;
    bool isDsp = true;
    std::vector<ChoiceSpec> choices;
};

/** All 123 host parameters in manifest order. */
const std::vector<ParamSpec>& allParameters();

const ParamSpec* findParameter (juce::StringRef id);

int parameterIndexForId (juce::StringRef id);

/** The IDs of the 17 rack modules in factory order. */
const juce::StringArray& moduleIds();

/** Creates the APVTS layout with exact log mappings and choice tables. */
juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

/** Logarithmic mapping used by the HTML UI: min * (max / min) ^ norm. */
juce::NormalisableRange<float> makeLogRange (float minValue, float maxValue);

/** Choice helpers. */
int choiceIndexForRaw (const ParamSpec& spec, const juce::var& rawValue);
juce::var choiceRawForIndex (const ParamSpec& spec, int index);

/** Maps an APVTS raw choice index to the value expected by the UI. */
juce::var choiceRawForIndex (juce::StringRef id, int index);

/** Maps a UI raw choice value to its APVTS index, or -1 if not found. */
int choiceIndexForRaw (juce::StringRef id, const juce::var& rawValue);


// O(1) parameter index lookup (no allocation, no string comparisons per block)
int parameterIndexForRawId (const char* id);

} // namespace drench
