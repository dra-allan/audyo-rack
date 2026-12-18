#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../Rack/ModuleParameter.h"

namespace audyo
{

/** One parameter control: a hardware-style rotary for continuous params, a combo box for choices. */
class ParamKnob : public juce::Component,
                  private juce::Timer
{
public:
    ParamKnob (Param& paramToControl, juce::Colour accentColour);
    ~ParamKnob() override;

    int getPreferredWidth() const noexcept { return param.isChoice() ? 116 : 74; }
    int getPreferredHeight() const noexcept { return 90; }

    void resized() override;

private:
    void timerCallback() override;

    Param& param;
    juce::Colour accent;
    juce::Label nameLabel;
    juce::Slider slider;
    juce::ComboBox combo;
    bool usesSlider = false;
    bool usesCombo = false;
    bool dragging = false;
    bool updating = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ParamKnob)
};

} // namespace audyo
