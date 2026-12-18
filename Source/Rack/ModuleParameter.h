#pragma once

#include <juce_core/juce_core.h>
#include <atomic>
#include <cmath>

namespace audyo
{

struct ParamSpec
{
    juce::String id;
    juce::String name;
    float minValue = 0.0f;
    float maxValue = 1.0f;
    float defaultValue = 0.0f;
    float step = 0.0f;
    float midPoint = 0.0f;     // non-zero => skewed knob (for example 1000 Hz on a 20..20000 Hz range)
    juce::String unit;
    juce::StringArray choices; // non-empty => discrete choice parameter
};

class Param
{
public:
    explicit Param (ParamSpec specToUse)
        : spec (std::move (specToUse)), value (spec.defaultValue)
    {
    }

    const ParamSpec& getSpec() const noexcept { return spec; }
    const juce::String& getId() const noexcept { return spec.id; }

    float get() const noexcept { return value.load (std::memory_order_relaxed); }

    void set (float newValue) noexcept
    {
        value.store (clampValue (newValue), std::memory_order_relaxed);
    }

    float getNormalised() const noexcept
    {
        const float range = spec.maxValue - spec.minValue;
        if (range <= 0.0f)
            return 0.0f;
        return juce::jlimit (0.0f, 1.0f, (get() - spec.minValue) / range);
    }

    void setNormalised (float normalised) noexcept
    {
        set (spec.minValue + juce::jlimit (0.0f, 1.0f, normalised) * (spec.maxValue - spec.minValue));
    }

    bool isChoice() const noexcept { return ! spec.choices.isEmpty(); }

    int getChoiceIndex() const noexcept
    {
        if (! isChoice())
            return 0;
        return juce::jlimit (0, spec.choices.size() - 1, (int) std::lround (get() - spec.minValue));
    }

    juce::String formatValue (float v) const
    {
        if (isChoice())
        {
            const int index = juce::jlimit (0, spec.choices.size() - 1, (int) std::lround (v - spec.minValue));
            return spec.choices[index];
        }

        if (spec.unit == "Hz")
        {
            if (std::abs (v) >= 1000.0f)
                return juce::String (v / 1000.0f, 2) + " kHz";
            if (std::abs (v) < 100.0f)
                return juce::String (v, 1) + " Hz";
            return juce::String (v, 0) + " Hz";
        }

        if (spec.unit == "%")
            return juce::String (v * 100.0f, 0) + "%";

        if (spec.unit.isEmpty())
            return juce::String (v, 2);

        if (spec.step >= 1.0f)
            return juce::String (v, 0) + " " + spec.unit;

        return juce::String (v, 2) + " " + spec.unit;
    }

    juce::String getDisplayText() const { return formatValue (get()); }

private:
    float clampValue (float v) const noexcept
    {
        if (! std::isfinite (v))
            v = spec.defaultValue;

        v = juce::jlimit (spec.minValue, spec.maxValue, v);

        if (isChoice())
        {
            v = std::round (v);
        }
        else if (spec.step > 0.0f)
        {
            v = spec.minValue + std::round ((v - spec.minValue) / spec.step) * spec.step;
        }

        return juce::jlimit (spec.minValue, spec.maxValue, v);
    }

    ParamSpec spec;
    std::atomic<float> value;
};

} // namespace audyo
