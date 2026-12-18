#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>
#include <vector>
#include "ModuleParameter.h"

namespace audyo
{

struct ProcessContext
{
    double sampleRate = 44100.0;
    double bpm = 120.0;
    double ppqPosition = 0.0;   // quarter notes at the start of the buffer
    double samplePosition = 0.0;
    bool isPlaying = false;
    bool hostPositionValid = false;
};

/**
 * Base class for every rack module.
 *
 * A new module is a concrete subclass that:
 *   - implements process(), prepare() and reset()
 *   - declares its parameters in the constructor with addParam()
 *   - optionally overrides createEditor() for a custom panel
 *
 * Modules own their DSP state and expose their parameters through Param objects,
 * so the engine, the host state and the generic panel all work without module
 * specific glue code.
 */
class Module
{
public:
    virtual ~Module();

    virtual juce::String getTypeId() const = 0;
    virtual juce::String getDisplayName() const = 0;
    virtual juce::String getDescription() const { return {}; }

    virtual juce::Colour getAccentColour() const { return juce::Colour (0xfff5a623); }
    virtual float getDefaultDryWet() const { return 1.0f; }

    virtual void prepare (double sampleRate, int maxBlockSize) = 0;
    virtual void reset() = 0;

    /** Processes the buffer in place. Buffer is always valid for getNumSamples() frames. */
    virtual void process (juce::AudioBuffer<float>& buffer, const ProcessContext& context) = 0;

    /** Default implementation builds a generic knob panel from the parameter list. */
    virtual std::unique_ptr<juce::Component> createEditor();

    int getNumParameters() const noexcept { return (int) params.size(); }
    Param& getParam (int index) noexcept;
    const Param& getParam (int index) const noexcept;
    Param* findParam (juce::StringRef id) noexcept;
    const Param* findParam (juce::StringRef id) const noexcept;
    const std::vector<std::unique_ptr<Param>>& getParameters() const noexcept { return params; }

protected:
    Param& addParam (ParamSpec spec);

private:
    std::vector<std::unique_ptr<Param>> params;
};

} // namespace audyo
