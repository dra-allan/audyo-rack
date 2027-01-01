#pragma once
#include "PluginProcessor.h"
#include <memory>
#include <algorithm>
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
            if (id != "space") available.addItem (id, available.getNumItems() + 1);
        available.setSelectedItemIndex (0, juce::dontSendNotification);
        addAndMakeVisible (presets);
        addAndMakeVisible (expand);
        presets.setTextWhenNothingSelected ("Preset");
        presets.onChange = [this] { applyPreset(); };
        expand.onClick = [this]
        {
            viewport.setVisible (! viewport.isVisible());
            expand.setButtonText (viewport.isVisible() ? "↓" : "↑");
        };
        chain.onChange = [this] { showSelected(); };
        add.onClick = [this]
        {
            auto id = available.getText();
            if (id.isEmpty() || order.size() >= 25) return;
            if (order.contains (id))
            {
                int bank = 1;
                while (bank <= 24 && std::any_of (order.begin(), order.end(), [bank] (const juce::String& item)
                    { return item.endsWith ("~" + juce::String (bank)); })) ++bank;
                if (bank > 24) return;
                processor.resetCopyBank (bank - 1);
                id += "~" + juce::String (bank);
                processor.setParameterFromUI (id + ".enabled", true);
            }
            else
                processor.setParameterFromUI (id + ".enabled", true);
            const auto output = order.indexOf ("output");
            order.insert (output < 0 ? order.size() : output, id);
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
        rebuildChain (order.isEmpty() ? juce::String() : order[0]);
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
        presets.setBounds (first.removeFromLeft (juce::jmin (90, first.getWidth() / 3)).reduced (2, 0));
        expand.setBounds (first.removeFromLeft (24).reduced (2, 0));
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

    void refreshPresets()
    {
        presets.clear (juce::dontSendNotification);
        presets.addItem ("Default", 1);
        const auto type = chain.getText().upToFirstOccurrenceOf ("~", false, false);
        const auto state = processor.getUiStateVar();
        if (auto* root = state.getDynamicObject())
            if (auto* all = root->getProperty ("nativeModulePresets").getDynamicObject())
            {
                const auto list = all->getProperty (type);
                if (auto* entries = list.getArray())
                    for (int i = 0; i < entries->size(); ++i)
                        presets.addItem ("User " + juce::String (i + 1), i + 2);
            }
        presets.addItem ("Save current…", presets.getNumItems() + 1);
        presets.setSelectedId (0, juce::dontSendNotification);
    }

    void applyPreset()
    {
        const auto id = chain.getText();
        if (id.isEmpty()) return;
        const auto type = id.upToFirstOccurrenceOf ("~", false, false);
        const auto prefix = type + ".";
        const int selected = presets.getSelectedId();
        const bool save = selected == presets.getNumItems();
        auto state = processor.getUiStateVar();
        auto* root = state.getDynamicObject();
        if (root == nullptr) return;
        auto allVar = root->getProperty ("nativeModulePresets");
        if (allVar.getDynamicObject() == nullptr) allVar = juce::var (new juce::DynamicObject());
        auto* all = allVar.getDynamicObject();
        auto list = all->getProperty (type);
        if (! list.isArray()) list = juce::var (juce::Array<juce::var>());
        if (save)
        {
            auto* values = new juce::DynamicObject();
            juce::var valueOwner (values);
            for (const auto& spec : drench::allParameters())
                if (spec.id.startsWith (prefix))
                    values->setProperty (spec.id.substring (type.length() + 1), processor.getParameterValueForUI (id + spec.id.substring (type.length())));
            list.getArray()->add (valueOwner);
            all->setProperty (type, list);
            root->setProperty ("nativeModulePresets", allVar);
            processor.setUiStateJSON (juce::JSON::toString (state));
        }
        else if (selected > 0)
        {
            juce::DynamicObject* values = nullptr;
            if (selected >= 2 && selected - 2 < list.getArray()->size())
                values = (*list.getArray())[selected - 2].getDynamicObject();
            for (const auto& spec : drench::allParameters())
                if (spec.id.startsWith (prefix))
                {
                    const auto suffix = spec.id.substring (type.length() + 1);
                    const auto paramId = id + "." + suffix;
                    const auto value = values != nullptr ? values->getProperty (suffix) : juce::var();
                    if (values != nullptr && values->hasProperty (suffix))
                        processor.setParameterFromUI (paramId, value);
                    else if (spec.type == drench::ParamType::choice)
                        processor.setParameterFromUI (paramId, drench::choiceRawForIndex (spec, spec.defaultChoiceIndex));
                    else if (spec.type == drench::ParamType::boolValue)
                        processor.setParameterFromUI (paramId, spec.defaultRaw >= 0.5f);
                    else
                        processor.setParameterFromUI (paramId, spec.defaultRaw);
                }
            showSelected();
        }
        refreshPresets();
    }

    void showSelected()
    {
        refreshPresets();
        rows.clear();
        const auto id = chain.getText();
        const auto type = id.upToFirstOccurrenceOf ("~", false, false);
        const bool copy = id.containsChar ('~');
        const auto prefix = type + ".";
        if (id.isNotEmpty())
            for (const auto& spec : drench::allParameters())
            {
                if (! spec.id.startsWith (prefix)) continue;
                auto row = std::make_unique<Row>();
                row->label.setText (spec.label + (spec.unit.isEmpty() ? "" : " (" + spec.unit + ")"),
                                    juce::dontSendNotification);
                row->label.setColour (juce::Label::textColourId, juce::Colours::white);
                controls.addAndMakeVisible (row->label);
                const auto paramId = id + spec.id.substring (type.length());
                if (copy)
                {
                    const auto value = processor.getParameterValueForUI (paramId);
                    if (spec.type == drench::ParamType::boolValue)
                    {
                        row->control = &row->toggle;
                        row->toggle.setToggleState ((bool) value, juce::dontSendNotification);
                        row->toggle.onClick = [this, r = row.get(), paramId]
                            { processor.setParameterFromUI (paramId, r->toggle.getToggleState()); };
                    }
                    else if (spec.type == drench::ParamType::choice)
                    {
                        row->control = &row->choice;
                        for (const auto& choice : spec.choices)
                            row->choice.addItem (choice.label, row->choice.getNumItems() + 1);
                        row->choice.setSelectedItemIndex (drench::choiceIndexForRaw (spec, value), juce::dontSendNotification);
                        row->choice.onChange = [this, r = row.get(), paramId, specPtr = &spec]
                        {
                            const int index = r->choice.getSelectedItemIndex();
                            if (index >= 0) processor.setParameterFromUI (paramId, drench::choiceRawForIndex (*specPtr, index));
                        };
                    }
                    else
                    {
                        row->control = &row->slider;
                        row->slider.setSliderStyle (juce::Slider::LinearHorizontal);
                        row->slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 75, 24);
                        row->slider.setRange (spec.minValue, spec.maxValue);
                        if (spec.logarithmic)
                            row->slider.setNormalisableRange (juce::NormalisableRange<double> (spec.minValue, spec.maxValue,
                                [] (double a, double b, double x) { return a * std::pow (b / a, x); },
                                [] (double a, double b, double x) { return std::log (x / a) / std::log (b / a); }));
                        row->slider.setDoubleClickReturnValue (true, spec.defaultRaw);
                        row->slider.setValue ((double) value, juce::dontSendNotification);
                        row->slider.onValueChange = [this, r = row.get(), paramId]
                            { processor.setParameterFromUI (paramId, r->slider.getValue()); };
                    }
                }
                else if (spec.type == drench::ParamType::boolValue)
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
    juce::ComboBox chain, available, presets;
    juce::TextButton expand { "↓" };
    juce::TextButton add { "Add" }, remove { "Remove" }, up { "Up" }, down { "Down" }, reset { "Filter only" };
    juce::Component controls;
    juce::Viewport viewport;
    std::vector<std::unique_ptr<Row>> rows;
};
}
