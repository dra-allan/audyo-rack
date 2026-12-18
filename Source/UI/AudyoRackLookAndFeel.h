#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace audyo
{

namespace Palette
{
    inline const juce::Colour background  { 0xff0a0b0d };
    inline const juce::Colour topBar      { 0xff15171b };
    inline const juce::Colour panel       { 0xff1a1d22 };
    inline const juce::Colour panelLight  { 0xff272b32 };
    inline const juce::Colour line        { 0xff30353d };
    inline const juce::Colour text        { 0xffe8eaee };
    inline const juce::Colour textDim     { 0xff8b929d };
    inline const juce::Colour brand       { 0xfff5a623 };
    inline const juce::Colour ledOn       { 0xff37e07a };
    inline const juce::Colour ledOff      { 0xff2a2e35 };
    inline const juce::Colour bypass      { 0xffe0533d };
    inline const juce::Colour well        { 0xff0d0f12 };
    inline const juce::Colour railDark    { 0xff191c20 };
    inline const juce::Colour railLight   { 0xff3d424a };
}

inline juce::Font audyoFont (float height, bool bold = false)
{
    return juce::Font (juce::FontOptions().withHeight (height).withStyle (bold ? "Bold" : "Regular"));
}

class AudyoRackLookAndFeel : public juce::LookAndFeel_V4
{
public:
    AudyoRackLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

    void drawButtonText (juce::Graphics&, juce::TextButton&,
                         bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

    void drawToggleButton (juce::Graphics&, juce::ToggleButton&,
                           bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH, juce::ComboBox&) override;

    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    juce::Font getLabelFont (juce::Label&) override;
};

} // namespace audyo
