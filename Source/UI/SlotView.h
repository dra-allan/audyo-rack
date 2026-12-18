#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../Rack/RackEngine.h"

namespace audyo
{

/** Compact dry/wet knob sitting on the right side of a slot. */
class MixKnob : public juce::Component
{
public:
    MixKnob();

    void setAccent (juce::Colour accentColour);
    void setValue (float value, juce::NotificationType notification = juce::dontSendNotification);
    float getValue() const;

    void paint (juce::Graphics&) override;
    void resized() override;

    std::function<void (float)> onValueChange;

private:
    juce::Slider slider;
};

/** One 1U rack slot: faceplate, module header, module panel, bypass, mix and reorder buttons. */
class SlotView : public juce::Component
{
public:
    struct Callbacks
    {
        std::function<void()> onRemove;
        std::function<void (bool)> onBypass;
        std::function<void (float)> onDryWet;
        std::function<void (int delta)> onMove;
    };

    SlotView (const RackEngine::SlotSnapshot& slot, int slotIndex, int totalSlots, Callbacks callbacks);
    ~SlotView() override;

    static constexpr int kSlotHeight = 124;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void applyBypassVisual();

    std::shared_ptr<Module> module;
    juce::Colour accent;
    Callbacks callbacks;
    int slotIndex = 0;
    int totalSlots = 0;

    juce::ToggleButton bypassButton { "BYPASS" };
    MixKnob mixKnob;
    juce::TextButton upButton { "^" };
    juce::TextButton downButton { "v" };
    juce::TextButton removeButton { "X" };
    std::unique_ptr<juce::Component> editor;

    juce::Rectangle<int> nameArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SlotView)
};

} // namespace audyo
