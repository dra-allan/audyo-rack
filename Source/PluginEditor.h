#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "UI/AudyoRackLookAndFeel.h"
#include "UI/SlotView.h"

namespace audyo
{

class RackCanvas;

class AudyoRackEditor : public juce::AudioProcessorEditor,
                        private juce::ChangeListener
{
public:
    explicit AudyoRackEditor (AudyoRackAudioProcessor& processorToEdit);
    ~AudyoRackEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    void rebuildSlots();
    void updateCanvasSize();
    void refreshPresetList (const juce::File& selectFile = {});
    void showAddMenu();
    void savePresetPrompt();

    void addModule (const juce::String& typeId);
    void removeSlot (int index);
    void moveSlot (int index, int delta);
    void setSlotBypass (int index, bool bypassed);
    void setSlotDryWet (int index, float wet);
    void loadPresetFile (const juce::File& file);

    AudyoRackAudioProcessor& processor;
    AudyoRackLookAndFeel lookAndFeel;

    juce::TextButton saveButton { "SAVE PRESET" };
    juce::ComboBox presetBox;
    std::unique_ptr<RackCanvas> canvas;
    juce::Viewport viewport;
    std::vector<std::unique_ptr<SlotView>> slotViews;
    juce::TextButton addButton { "+ ADD MODULE" };
    juce::Array<juce::File> presetFiles;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudyoRackEditor)
};

} // namespace audyo
