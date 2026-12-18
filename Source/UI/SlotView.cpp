#include "SlotView.h"
#include "AudyoRackLookAndFeel.h"

namespace audyo
{

//==============================================================================
MixKnob::MixKnob()
{
    addAndMakeVisible (slider);

    slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, true, 54, 14);
    slider.setRange (0.0, 1.0, 0.001);
    slider.setValue (1.0, juce::dontSendNotification);
    slider.setDoubleClickReturnValue (true, 1.0);
    slider.textFromValueFunction = [] (double v) {
        return juce::String (juce::roundToInt (v * 100.0)) + "%";
    };
    slider.onValueChange = [this] {
        if (onValueChange)
            onValueChange ((float) slider.getValue());
    };
}

void MixKnob::setAccent (juce::Colour accentColour)
{
    slider.setColour (juce::Slider::rotarySliderFillColourId, accentColour);
}

void MixKnob::setValue (float value, juce::NotificationType notification)
{
    slider.setValue (value, notification);
}

float MixKnob::getValue() const
{
    return (float) slider.getValue();
}

void MixKnob::paint (juce::Graphics& g)
{
    g.setFont (audyoFont (9.5f, true));
    g.setColour (Palette::textDim);
    g.drawText ("MIX", getLocalBounds().removeFromTop (14), juce::Justification::centred);
}

void MixKnob::resized()
{
    auto area = getLocalBounds();
    area.removeFromTop (14);
    slider.setBounds (area);
}

//==============================================================================
SlotView::SlotView (const RackEngine::SlotSnapshot& slot, int index, int total, Callbacks cb)
    : module (slot.module),
      accent (module != nullptr ? module->getAccentColour() : Palette::brand),
      callbacks (std::move (cb)),
      slotIndex (index),
      totalSlots (total)
{
    setInterceptsMouseClicks (true, true);

    bypassButton.setToggleState (slot.bypassed, juce::dontSendNotification);
    bypassButton.setColour (juce::ToggleButton::tickColourId, Palette::bypass);
    bypassButton.onClick = [this] {
        applyBypassVisual();
        if (callbacks.onBypass)
            callbacks.onBypass (bypassButton.getToggleState());
    };
    addAndMakeVisible (bypassButton);

    mixKnob.setAccent (accent);
    mixKnob.setValue (slot.dryWet, juce::dontSendNotification);
    mixKnob.onValueChange = [this] (float value) {
        if (callbacks.onDryWet)
            callbacks.onDryWet (value);
    };
    addAndMakeVisible (mixKnob);

    upButton.setEnabled (index > 0);
    downButton.setEnabled (index < total - 1);

    upButton.onClick = [this] {
        if (callbacks.onMove)
            callbacks.onMove (-1);
    };
    downButton.onClick = [this] {
        if (callbacks.onMove)
            callbacks.onMove (1);
    };
    removeButton.onClick = [this] {
        if (callbacks.onRemove)
            callbacks.onRemove();
    };

    for (auto* button : { &upButton, &downButton, &removeButton })
    {
        button->setColour (juce::TextButton::buttonColourId, juce::Colour (0xff1d2026));
        addAndMakeVisible (*button);
    }

    removeButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2a1917));

    if (module != nullptr)
    {
        editor = module->createEditor();
        if (editor != nullptr)
            addAndMakeVisible (*editor);
    }

    applyBypassVisual();
}

SlotView::~SlotView() = default;

void SlotView::applyBypassVisual()
{
    const bool bypassed = bypassButton.getToggleState();

    if (editor != nullptr)
        editor->setAlpha (bypassed ? 0.35f : 1.0f);

    repaint();
}

void SlotView::paint (juce::Graphics& g)
{
    const bool bypassed = bypassButton.getToggleState();
    auto bounds = getLocalBounds().toFloat();

    // Faceplate.
    juce::ColourGradient face (juce::Colour (0xff24282f), 0.0f, bounds.getY(),
                               juce::Colour (0xff171a1f), 0.0f, bounds.getBottom(), false);
    g.setGradientFill (face);
    g.fillRoundedRectangle (bounds.reduced (0.5f), 6.0f);

    // Brushed top highlight and bottom shadow.
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.drawHorizontalLine (1, 8.0f, bounds.getWidth() - 8.0f);
    g.setColour (juce::Colour (0xff090a0c));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 6.0f, 1.0f);

    // Accent strip on the left edge.
    auto strip = bounds.reduced (9.0f, 9.0f).removeFromLeft (5.0f);
    g.setColour (bypassed ? accent.withSaturation (0.15f).darker (0.55f) : accent);
    g.fillRoundedRectangle (strip, 2.5f);

    // Module name block.
    auto textArea = nameArea;
    g.setFont (audyoFont (9.0f, true));
    g.setColour (bypassed ? Palette::textDim.withAlpha (0.7f) : accent);
    g.drawText ("SLOT " + juce::String (slotIndex + 1).paddedLeft ('0', 2),
                textArea.removeFromTop (14), juce::Justification::centredLeft);

    g.setFont (audyoFont (17.0f, true));
    g.setColour (bypassed ? Palette::textDim : Palette::text);
    g.drawFittedText (module != nullptr ? module->getDisplayName() : juce::String ("EMPTY"),
                      textArea.removeFromTop (22), juce::Justification::centredLeft, 1);

    if (module != nullptr && module->getDescription().isNotEmpty())
    {
        g.setFont (audyoFont (10.0f));
        g.setColour (Palette::textDim.withAlpha (bypassed ? 0.55f : 0.85f));
        g.drawFittedText (module->getDescription(), textArea.reduced (0, 1), juce::Justification::topLeft, 2);
    }

    // Screws in the faceplate corners.
    auto drawScrew = [&g] (float cx, float cy) {
        g.setColour (juce::Colour (0xff101215));
        g.fillEllipse (cx - 4.0f, cy - 4.0f, 8.0f, 8.0f);
        g.setColour (juce::Colour (0xff444a53));
        g.drawEllipse (cx - 3.0f, cy - 3.0f, 6.0f, 6.0f, 1.0f);
        g.setColour (juce::Colour (0xff15171a));
        g.drawLine (cx - 2.0f, cy - 2.0f, cx + 2.0f, cy + 2.0f, 1.0f);
    };
    drawScrew (bounds.getWidth() - 12.0f, 12.0f);
    drawScrew (bounds.getWidth() - 12.0f, bounds.getHeight() - 12.0f);
}

void SlotView::resized()
{
    auto inner = getLocalBounds().reduced (20, 10);

    auto buttonsColumn = inner.removeFromRight (34);
    inner.removeFromRight (6);
    auto mixColumn = inner.removeFromRight (62);
    inner.removeFromRight (6);
    nameArea = inner.removeFromLeft (136);
    inner.removeFromLeft (8);

    if (editor != nullptr)
        editor->setBounds (inner.withSizeKeepingCentre (inner.getWidth(), juce::jmin (92, inner.getHeight())));

    mixKnob.setBounds (mixColumn.withSizeKeepingCentre (62, 92));

    auto buttonStack = buttonsColumn.withSizeKeepingCentre (34, 3 * 28 + 2 * 4);
    upButton.setBounds (buttonStack.removeFromTop (28));
    buttonStack.removeFromTop (4);
    downButton.setBounds (buttonStack.removeFromTop (28));
    buttonStack.removeFromTop (4);
    removeButton.setBounds (buttonStack.removeFromTop (28));

    auto nameControls = nameArea;
    bypassButton.setBounds (nameControls.removeFromBottom (24).withWidth (98));
}

} // namespace audyo
