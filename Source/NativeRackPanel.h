#pragma once
#include "PluginProcessor.h"
#include <memory>
#include <vector>

namespace audyo
{
class NativeRackPanel final : public juce::Component
{
    using State = juce::AudioProcessorValueTreeState;
    struct Row
    {
        juce::Label label;
        juce::Slider slider;
        juce::ToggleButton toggle;
        juce::ComboBox choice;
        std::unique_ptr<State::SliderAttachment> sliderAttachment;
        std::unique_ptr<State::ButtonAttachment> buttonAttachment;
        std::unique_ptr<State::ComboBoxAttachment> choiceAttachment;
        juce::Component* control = nullptr;
    };

public:
    explicit NativeRackPanel (AudyoRackAudioProcessor& p) : processor (p)
    {
        addAndMakeVisible (chain);
        addAndMakeVisible (available);
        for (auto* b : { &add, &remove, &up, &down, &reset })
            addAndMakeVisible (*b);
        addAndMakeVisible (viewport);
        viewport.setViewedComponent (&controls, false);
        viewport.setScrollBarsShown (true, false);
        for (const auto& id : drench::moduleIds())
            available.addItem (id, available.getNumItems() + 1);
        available.setSelectedItemIndex (0, juce::dontSendNotification);
        chain.onChange = [this] { showSelected(); };
        add.onClick = [this]
        {
            const auto id = available.getText();
            if (id.isEmpty() || order.contains (id)) return;
            const auto output = order.indexOf ("output");
            order.insert (output < 0 ? order.size() : output, id);
            if (auto* param = processor.getValueTreeState().getParameter (id + ".enabled"))
                param->setValueNotifyingHost (1.0f);
            commit (id);
        };
        remove.onClick = [this]
        {
            const int i = chain.getSelectedItemIndex();
            if (i < 0 || i >= order.size()) return;
            order.remove (i);
            commit (order.isEmpty() ? juce::String() : order[juce::jmin (i, order.size() - 1)]);
        };
        up.onClick = [this] { move (-1); };
        down.onClick = [this] { move (1); };
        reset.onClick = [this]
        {
            order = { "tone" };
            for (const auto& spec : drench::allParameters())
                if (spec.id.startsWith ("tone."))
                    if (auto* param = processor.getValueTreeState().getParameter (spec.id))
                        param->setValueNotifyingHost (param->getDefaultValue());
            commit ("tone");
        };
        refresh();
    }

    void refresh()
    {
        order = processor.getEngine().getOrder();
        rebuildChain (order[0]);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (0xff161b23));
        g.setColour (juce::Colour (0xffa8b4c4));
        g.setFont (13.0f);
        g.drawText ("NATIVE RACK CONTROLS", 14, 8, 260, 22, juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (12);
        area.removeFromTop (25);
        auto first = area.removeFromTop (30);
        chain.setBounds (first.removeFromLeft (juce::jmin (220, first.getWidth() / 3)));
        first.removeFromLeft (6);
        for (auto* b : { &up, &down, &remove, &reset })
        {
            b->setBounds (first.removeFromLeft (juce::jmin (90, first.getWidth())).reduced (2, 0));
        }
        area.removeFromTop (6);
        auto second = area.removeFromTop (30);
        available.setBounds (second.removeFromLeft (juce::jmin (220, second.getWidth() / 2)));
        add.setBounds (second.removeFromLeft (90).reduced (4, 0));
        area.removeFromTop (10);
        viewport.setBounds (area);
        layoutRows();
    }

private:
    void move (int delta)
    {
        const int i = chain.getSelectedItemIndex(), j = i + delta;
        if (i < 0 || j < 0 || i >= order.size() || j >= order.size()) return;
        const auto id = order[i];
        order.move (i, j);
        commit (id);
    }

    void commit (const juce::String& selected)
    {
        auto state = processor.getUiStateVar();
        if (auto* obj = state.getDynamicObject())
        {
            juce::Array<juce::var> ids;
            for (const auto& id : order) ids.add (id);
            obj->setProperty ("order", juce::var (ids));
            obj->removeProperty ("solo");
            obj->removeProperty ("reason");
            obj->setProperty ("presetIndex", -1);
            processor.setUiStateJSON (juce::JSON::toString (state));
        }
        rebuildChain (selected);
    }

    void rebuildChain (const juce::String& selected)
    {
        chain.clear (juce::dontSendNotification);
        for (const auto& id : order) chain.addItem (id, chain.getNumItems() + 1);
        chain.setSelectedItemIndex (juce::jmax (0, order.indexOf (selected)), juce::dontSendNotification);
        showSelected();
    }

    void showSelected()
    {
        rows.clear();
        const auto id = chain.getText();
        const auto prefix = id + ".";
        if (id.isNotEmpty())
            for (const auto& spec : drench::allParameters())
            {
                if (! spec.id.startsWith (prefix)) continue;
                auto row = std::make_unique<Row>();
                row->label.setText (spec.label + (spec.unit.isEmpty() ? "" : " (" + spec.unit + ")"),
                                    juce::dontSendNotification);
                row->label.setColour (juce::Label::textColourId, juce::Colours::white);
                controls.addAndMakeVisible (row->label);
                if (spec.type == drench::ParamType::boolValue)
                {
                    row->control = &row->toggle;
                    row->buttonAttachment = std::make_unique<State::ButtonAttachment>
                        (processor.getValueTreeState(), spec.id, row->toggle);
                }
                else if (spec.type == drench::ParamType::choice)
                {
                    for (const auto& choice : spec.choices)
                        row->choice.addItem (choice.label, row->choice.getNumItems() + 1);
                    row->control = &row->choice;
                    row->choiceAttachment = std::make_unique<State::ComboBoxAttachment>
                        (processor.getValueTreeState(), spec.id, row->choice);
                }
                else
                {
                    row->slider.setSliderStyle (juce::Slider::LinearHorizontal);
                    row->slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 75, 24);
                    row->control = &row->slider;
                    row->sliderAttachment = std::make_unique<State::SliderAttachment>
                        (processor.getValueTreeState(), spec.id, row->slider);
                }
                controls.addAndMakeVisible (*row->control);
                rows.push_back (std::move (row));
            }
        layoutRows();
        viewport.setViewPosition (0, 0);
    }

    void layoutRows()
    {
        const int w = juce::jmax (200, viewport.getMaximumVisibleWidth());
        controls.setSize (w, juce::jmax (1, (int) rows.size() * 36));
        int y = 0;
        for (auto& row : rows)
        {
            const int labelWidth = juce::jmin (200, w / 3);
            row->label.setBounds (8, y, labelWidth, 34);
            row->control->setBounds (labelWidth + 16, y + 3, w - labelWidth - 28, 28);
            y += 36;
        }
    }

    AudyoRackAudioProcessor& processor;
    juce::StringArray order;
    juce::ComboBox chain, available;
    juce::TextButton add { "Add" }, remove { "Remove" }, up { "Up" }, down { "Down" }, reset { "Filter only" };
    juce::Component controls;
    juce::Viewport viewport;
    std::vector<std::unique_ptr<Row>> rows;
};
}
