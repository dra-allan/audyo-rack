#include "AudyoRackLookAndFeel.h"

namespace audyo
{

AudyoRackLookAndFeel::AudyoRackLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, Palette::background);
    setColour (juce::DocumentWindow::backgroundColourId, Palette::background);

    setColour (juce::Slider::rotarySliderFillColourId, Palette::brand);
    setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff2b2f36));
    setColour (juce::Slider::textBoxTextColourId, Palette::text);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);

    setColour (juce::Label::textColourId, Palette::text);

    setColour (juce::TextButton::buttonColourId, Palette::panelLight);
    setColour (juce::TextButton::buttonOnColourId, Palette::brand);
    setColour (juce::TextButton::textColourOffId, Palette::text);
    setColour (juce::TextButton::textColourOnId, juce::Colours::black);

    setColour (juce::ToggleButton::textColourId, Palette::text);
    setColour (juce::ToggleButton::tickColourId, Palette::brand);

    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff0f1114));
    setColour (juce::ComboBox::outlineColourId, Palette::line);
    setColour (juce::ComboBox::textColourId, Palette::text);
    setColour (juce::ComboBox::arrowColourId, Palette::textDim);

    setColour (juce::PopupMenu::backgroundColourId, Palette::panel);
    setColour (juce::PopupMenu::textColourId, Palette::text);
    setColour (juce::PopupMenu::headerTextColourId, Palette::textDim);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Palette::brand.withAlpha (0.25f));
    setColour (juce::PopupMenu::highlightedTextColourId, Palette::text);

    setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0f1114));
    setColour (juce::TextEditor::textColourId, Palette::text);
    setColour (juce::TextEditor::outlineColourId, Palette::line);
    setColour (juce::TextEditor::focusedOutlineColourId, Palette::brand);

    setColour (juce::ScrollBar::thumbColourId, juce::Colour (0xff3a4048));
    setColour (juce::ScrollBar::trackColourId, juce::Colours::transparentBlack);

    setColour (juce::TooltipWindow::backgroundColourId, Palette::panel);
    setColour (juce::TooltipWindow::textColourId, Palette::text);
    setColour (juce::TooltipWindow::outlineColourId, Palette::line);
}

void AudyoRackLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                             float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                                             juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (2.0f);
    const auto centre = bounds.getCentre();
    const float diameter = juce::jmin (bounds.getWidth(), bounds.getHeight());
    const float radius = diameter * 0.5f;
    const float knobRadius = radius * 0.66f;
    const float lineWidth = juce::jmax (2.0f, diameter * 0.055f);
    const float arcRadius = radius - lineWidth * 0.7f;

    const auto accent = slider.findColour (juce::Slider::rotarySliderFillColourId);
    const auto outline = slider.findColour (juce::Slider::rotarySliderOutlineColourId);
    const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

    // Tick marks around the sweep.
    for (int i = 0; i < 11; ++i)
    {
        const float t = (float) i / 10.0f;
        const float tickAngle = rotaryStartAngle + t * (rotaryEndAngle - rotaryStartAngle);
        const float inner = radius - lineWidth * 1.9f;
        const float outer = radius - lineWidth * 0.9f;

        g.setColour (juce::Colour (0xff3a4049).withAlpha (0.9f));
        g.drawLine (centre.getX() + std::sin (tickAngle) * inner,
                    centre.getY() - std::cos (tickAngle) * inner,
                    centre.getX() + std::sin (tickAngle) * outer,
                    centre.getY() - std::cos (tickAngle) * outer,
                    1.2f);
    }

    // Background arc.
    juce::Path backgroundArc;
    backgroundArc.addCentredArc (centre.getX(), centre.getY(), arcRadius, arcRadius, 0.0f,
                                 rotaryStartAngle, rotaryEndAngle, true);
    g.setColour (outline);
    g.strokePath (backgroundArc, juce::PathStrokeType (lineWidth, juce::PathStrokeType::curved,
                                                       juce::PathStrokeType::rounded));

    // Value arc.
    if (sliderPos > 0.001f)
    {
        juce::Path valueArc;
        valueArc.addCentredArc (centre.getX(), centre.getY(), arcRadius, arcRadius, 0.0f,
                                rotaryStartAngle, angle, true);
        g.setColour (accent);
        g.strokePath (valueArc, juce::PathStrokeType (lineWidth, juce::PathStrokeType::curved,
                                                      juce::PathStrokeType::rounded));
    }

    // Drop shadow under the knob.
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (centre.getX() - knobRadius, centre.getY() - knobRadius + 1.5f,
                   knobRadius * 2.0f, knobRadius * 2.0f);

    // Knob body.
    juce::ColourGradient body (juce::Colour (0xff4b5058),
                               centre.getX() - knobRadius * 0.45f, centre.getY() - knobRadius * 0.65f,
                               juce::Colour (0xff15171b),
                               centre.getX() + knobRadius * 0.55f, centre.getY() + knobRadius * 0.85f,
                               false);
    g.setGradientFill (body);
    g.fillEllipse (centre.getX() - knobRadius, centre.getY() - knobRadius, knobRadius * 2.0f, knobRadius * 2.0f);

    g.setColour (juce::Colour (0xff090a0c));
    g.drawEllipse (centre.getX() - knobRadius, centre.getY() - knobRadius, knobRadius * 2.0f,
                   knobRadius * 2.0f, lineWidth * 0.7f);

    g.setColour (accent.withAlpha (0.35f));
    g.drawEllipse (centre.getX() - knobRadius * 0.78f, centre.getY() - knobRadius * 0.78f,
                   knobRadius * 1.56f, knobRadius * 1.56f, 1.1f);

    // Pointer line.
    juce::Path pointer;
    pointer.startNewSubPath (centre.getX() + std::sin (angle) * knobRadius * 0.25f,
                             centre.getY() - std::cos (angle) * knobRadius * 0.25f);
    pointer.lineTo (centre.getX() + std::sin (angle) * knobRadius * 0.88f,
                    centre.getY() - std::cos (angle) * knobRadius * 0.88f);
    g.setColour (juce::Colour (0xfff4f5f7));
    g.strokePath (pointer, juce::PathStrokeType (lineWidth * 0.95f, juce::PathStrokeType::mitered,
                                                juce::PathStrokeType::rounded));
}

void AudyoRackLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button,
                                                 const juce::Colour& backgroundColour,
                                                 bool shouldDrawButtonAsHighlighted,
                                                 bool shouldDrawButtonAsDown)
{
    auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
    auto colour = backgroundColour;

    if (! button.isEnabled())
        colour = colour.withMultipliedSaturation (0.4f).withMultipliedAlpha (0.5f);
    else if (shouldDrawButtonAsDown)
        colour = colour.brighter (0.2f);
    else if (shouldDrawButtonAsHighlighted)
        colour = colour.brighter (0.08f);

    g.setColour (colour);
    g.fillRoundedRectangle (bounds, 4.0f);

    g.setColour (button.getToggleState() ? Palette::brand.withAlpha (0.8f) : Palette::line);
    g.drawRoundedRectangle (bounds, 4.0f, 1.0f);
}

void AudyoRackLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& button,
                                           bool, bool)
{
    g.setFont (audyoFont (juce::jlimit (8.0f, 12.0f, (float) button.getHeight() * 0.42f), true));

    const auto colour = button.findColour (button.getToggleState() ? juce::TextButton::textColourOnId
                                                                  : juce::TextButton::textColourOffId);
    g.setColour (colour.withMultipliedAlpha (button.isEnabled() ? 1.0f : 0.4f));
    g.drawFittedText (button.getButtonText(), button.getLocalBounds().reduced (2), juce::Justification::centred, 1);
}

void AudyoRackLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                                             bool shouldDrawButtonAsHighlighted, bool)
{
    auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = button.getToggleState();
    const auto onColour = button.findColour (juce::ToggleButton::tickColourId);

    g.setColour (on ? onColour.withAlpha (0.20f)
                    : (shouldDrawButtonAsHighlighted ? juce::Colour (0xff1b1e23) : juce::Colour (0xff14161a)));
    g.fillRoundedRectangle (bounds, 4.0f);

    g.setColour (on ? onColour.withAlpha (0.85f) : Palette::line);
    g.drawRoundedRectangle (bounds, 4.0f, 1.0f);

    auto ledArea = bounds.removeFromLeft (juce::jmin (bounds.getHeight(), 18.0f));
    const float ledDiameter = juce::jmin (8.0f, bounds.getHeight() * 0.38f);

    g.setColour (on ? onColour : Palette::ledOff);
    g.fillEllipse (ledArea.getCentreX() - ledDiameter * 0.5f,
                   ledArea.getCentreY() - ledDiameter * 0.5f,
                   ledDiameter, ledDiameter);

    g.setColour (on ? onColour : button.findColour (juce::ToggleButton::textColourId));
    g.setFont (audyoFont (juce::jlimit (8.0f, 11.0f, bounds.getHeight() * 0.44f), true));
    g.drawFittedText (button.getButtonText(), bounds.toNearestInt(), juce::Justification::centred, 1);
}

void AudyoRackLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool,
                                         int, int, int, int, juce::ComboBox& combo)
{
    auto bounds = juce::Rectangle<float> (0.5f, 0.5f, (float) width - 1.0f, (float) height - 1.0f);

    g.setColour (combo.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (bounds, 4.0f);

    g.setColour (combo.findColour (juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle (bounds, 4.0f, 1.0f);

    juce::Path arrow;
    const float arrowX = (float) width - 16.0f;
    const float arrowY = (float) height * 0.5f;
    arrow.addTriangle (arrowX - 4.0f, arrowY - 2.0f, arrowX + 4.0f, arrowY - 2.0f, arrowX, arrowY + 3.0f);
    g.setColour (combo.findColour (juce::ComboBox::arrowColourId));
    g.fillPath (arrow);
}

juce::Font AudyoRackLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return audyoFont (12.5f, true);
}

juce::Font AudyoRackLookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight)
{
    return audyoFont (juce::jlimit (8.0f, 12.0f, (float) buttonHeight * 0.42f), true);
}

juce::Font AudyoRackLookAndFeel::getLabelFont (juce::Label& label)
{
    return audyoFont (label.getFont().getHeight(), label.getFont().isBold());
}

} // namespace audyo
