#include "ParamKnob.h"
#include "AudyoRackLookAndFeel.h"

namespace audyo
{

ParamKnob::ParamKnob (Param& paramToControl, juce::Colour accentColour)
    : param (paramToControl), accent (accentColour)
{
    const auto& spec = param.getSpec();

    addAndMakeVisible (nameLabel);
    nameLabel.setText (spec.name, juce::dontSendNotification);
    nameLabel.setJustificationType (juce::Justification::centred);
    nameLabel.setFont (audyoFont (9.5f, true));
    nameLabel.setColour (juce::Label::textColourId, Palette::textDim);
    nameLabel.setInterceptsMouseClicks (false, false);

    if (param.isChoice())
    {
        usesCombo = true;
        addAndMakeVisible (combo);

        for (int i = 0; i < spec.choices.size(); ++i)
            combo.addItem (spec.choices[i], i + 1);

        combo.setSelectedItemIndex (param.getChoiceIndex(), juce::dontSendNotification);
        combo.setColour (juce::ComboBox::outlineColourId, accent.withAlpha (0.55f));
        combo.onChange = [this] {
            if (updating)
                return;
            const auto& paramSpec = param.getSpec();
            param.set ((float) (paramSpec.minValue + combo.getSelectedItemIndex()));
        };
    }
    else
    {
        usesSlider = true;
        addAndMakeVisible (slider);

        slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, true, 70, 14);
        slider.setRange (spec.minValue, spec.maxValue, spec.step > 0.0f ? spec.step : 0.0);
        if (spec.midPoint > spec.minValue && spec.midPoint < spec.maxValue)
            slider.setSkewFactorFromMidPoint (spec.midPoint);
        slider.setValue (param.get(), juce::dontSendNotification);
        slider.setDoubleClickReturnValue (true, spec.defaultValue);
        slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
        slider.textFromValueFunction = [this] (double v) { return param.formatValue ((float) v); };
        slider.onValueChange = [this] {
            if (updating)
                return;
            param.set ((float) slider.getValue());
        };
        slider.onDragStart = [this] { dragging = true; };
        slider.onDragEnd = [this] { dragging = false; };
    }

    startTimerHz (20);
}

ParamKnob::~ParamKnob()
{
    stopTimer();
}

void ParamKnob::resized()
{
    auto area = getLocalBounds();
    nameLabel.setBounds (area.removeFromTop (14));

    if (usesSlider)
        slider.setBounds (area.reduced (1));
    else if (usesCombo)
        combo.setBounds (area.withSizeKeepingCentre (juce::jmin (area.getWidth(), 108), 26));
}

void ParamKnob::timerCallback()
{
    if (usesCombo)
    {
        const int index = param.getChoiceIndex();
        if (combo.getSelectedItemIndex() != index)
        {
            updating = true;
            combo.setSelectedItemIndex (index, juce::dontSendNotification);
            updating = false;
        }
        return;
    }

    if (usesSlider && ! dragging)
    {
        const float value = param.get();
        if (std::abs ((float) slider.getValue() - value) > 1.0e-5f)
        {
            updating = true;
            slider.setValue (value, juce::dontSendNotification);
            updating = false;
        }
    }
}

} // namespace audyo
