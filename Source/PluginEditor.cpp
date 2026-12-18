#include "PluginEditor.h"
#include "Rack/ModuleRegistry.h"

namespace audyo
{

class RackCanvas : public juce::Component
{
public:
    RackCanvas()
    {
        setOpaque (true);
    }

    void paint (juce::Graphics& g) override
    {
        const int width = getWidth();
        const int height = getHeight();

        g.fillAll (Palette::well);

        drawRail (g, 0, 34, height, true);
        drawRail (g, width - 34, 34, height, false);

        // Brushed well texture: very faint horizontal lines.
        g.setColour (juce::Colours::white.withAlpha (0.012f));
        for (int y = 0; y < height; y += 4)
            g.drawHorizontalLine (y, 34.0f, (float) (width - 34));
    }

private:
    static void drawRail (juce::Graphics& g, int x, int railWidth, int height, bool left)
    {
        juce::ColourGradient gradient (Palette::railLight, (float) x, 0.0f,
                                       Palette::railDark, (float) (x + railWidth), 0.0f, false);
        g.setGradientFill (gradient);
        g.fillRect (x, 0, railWidth, height);

        g.setColour (juce::Colour (0xff08090b));
        g.drawVerticalLine (left ? x : x + railWidth - 1, 0.0f, (float) height);

        // Rack screw holes, one per slot pitch.
        const float cx = (float) x + (float) railWidth * 0.5f;
        for (int y = 16 + SlotView::kSlotHeight / 2; y < height; y += SlotView::kSlotHeight + 8)
        {
            g.setColour (juce::Colour (0xff0c0e11));
            g.fillRoundedRectangle (cx - 6.0f, (float) y - 6.0f, 12.0f, 12.0f, 2.5f);

            g.setColour (juce::Colour (0xff565c66));
            g.drawEllipse (cx - 4.5f, (float) y - 4.5f, 9.0f, 9.0f, 1.2f);

            g.setColour (juce::Colour (0xff181a1e));
            g.drawLine (cx - 3.0f, (float) y - 3.0f, cx + 3.0f, (float) y + 3.0f, 1.2f);
        }
    }
};

//==============================================================================
AudyoRackEditor::AudyoRackEditor (AudyoRackAudioProcessor& processorToEdit)
    : AudioProcessorEditor (&processorToEdit), processor (processorToEdit)
{
    setLookAndFeel (&lookAndFeel);

    canvas = std::make_unique<RackCanvas>();
    addAndMakeVisible (viewport);
    viewport.setViewedComponent (canvas.get(), false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (10);

    addAndMakeVisible (presetBox);
    presetBox.onChange = [this] {
        const int id = presetBox.getSelectedId();
        if (id <= 1)
            return;
        const int index = id - 2;
        if (juce::isPositiveAndBelow (index, presetFiles.size()))
            loadPresetFile (presetFiles[index]);
    };

    addAndMakeVisible (saveButton);
    saveButton.onClick = [this] { savePresetPrompt(); };

    addButton.setColour (juce::TextButton::buttonColourId, Palette::brand.withMultipliedBrightness (0.35f));
    addButton.setColour (juce::TextButton::textColourOffId, Palette::brand);
    addButton.onClick = [this] { showAddMenu(); };
    canvas->addAndMakeVisible (addButton);

    processor.addChangeListener (this);

    refreshPresetList();
    rebuildSlots();

    setResizable (true, true);
    setResizeLimits (860, 480, 1600, 1200);
    setSize (1000, 700);
}

AudyoRackEditor::~AudyoRackEditor()
{
    processor.removeChangeListener (this);
    viewport.setViewedComponent (nullptr, false);
    setLookAndFeel (nullptr);
}

void AudyoRackEditor::paint (juce::Graphics& g)
{
    g.fillAll (Palette::background);

    auto topBar = getLocalBounds().removeFromTop (60);

    juce::ColourGradient gradient (juce::Colour (0xff1d2026), 0.0f, 0.0f,
                                   juce::Colour (0xff101216), 0.0f, 60.0f, false);
    g.setGradientFill (gradient);
    g.fillRect (topBar);

    g.setColour (juce::Colour (0xff07080a));
    g.drawHorizontalLine (59, 0.0f, (float) getWidth());
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.drawHorizontalLine (0, 0.0f, (float) getWidth());

    // Brand block.
    g.setColour (Palette::brand);
    g.fillEllipse (20.0f, 20.0f, 8.0f, 8.0f);
    g.setColour (Palette::brand.withAlpha (0.35f));
    g.drawEllipse (17.5f, 17.5f, 13.0f, 13.0f, 1.0f);

    g.setColour (Palette::text);
    g.setFont (audyoFont (21.0f, true));
    g.drawText ("AUDYO RACK", juce::Rectangle<int> (38, 13, 220, 26), juce::Justification::centredLeft);

    g.setColour (Palette::textDim);
    g.setFont (audyoFont (9.0f, true));
    g.drawText ("BY AUDYO MACHINE", juce::Rectangle<int> (39, 36, 220, 13), juce::Justification::centredLeft);

    // Slot counter.
    const juce::String countText = juce::String ((int) slotViews.size()) + " / "
                                   + juce::String (RackEngine::kMaxSlots) + " SLOTS";
    g.setFont (audyoFont (9.5f, true));
    g.drawText (countText, juce::Rectangle<int> (190, 27, 140, 16), juce::Justification::centredLeft);

    // Preset label.
    const auto presetBounds = presetBox.getBounds();
    g.setFont (audyoFont (9.0f, true));
    g.setColour (Palette::textDim);
    g.drawText ("PRESET", juce::Rectangle<int> (presetBounds.getX() - 56, presetBounds.getY(),
                                               50, presetBounds.getHeight()),
                juce::Justification::centredRight);

    if (slotViews.empty())
    {
        g.setColour (Palette::textDim.withAlpha (0.7f));
        g.setFont (audyoFont (13.0f));
        const auto well = getLocalBounds().withTrimmedTop (60);
        g.drawFittedText ("RACK IS EMPTY\nPress \"+ ADD MODULE\" to populate the first slot.",
                          well.withSizeKeepingCentre (juce::jmin (well.getWidth(), 460), 60),
                          juce::Justification::centred, 2);
    }
}

void AudyoRackEditor::resized()
{
    auto bounds = getLocalBounds();
    auto topBar = bounds.removeFromTop (60);

    saveButton.setBounds (topBar.getRight() - 16 - 116, topBar.getY() + 16, 116, 28);
    presetBox.setBounds (saveButton.getX() - 8 - 200, topBar.getY() + 16, 200, 28);

    viewport.setBounds (bounds);
    updateCanvasSize();
}

void AudyoRackEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    rebuildSlots();
}

void AudyoRackEditor::rebuildSlots()
{
    for (auto& view : slotViews)
        canvas->removeChildComponent (view.get());
    slotViews.clear();

    const int count = processor.getEngine().getNumSlots();
    auto safe = juce::Component::SafePointer<AudyoRackEditor> (this);

    for (int i = 0; i < count; ++i)
    {
        auto snapshot = processor.getEngine().getSlot (i);
        if (! snapshot.has_value())
            continue;

        SlotView::Callbacks callbacks;
        callbacks.onRemove = [safe, i] {
            juce::MessageManager::callAsync ([safe, i] {
                if (safe != nullptr)
                    safe->removeSlot (i);
            });
        };
        callbacks.onBypass = [safe, i] (bool bypassed) {
            if (safe != nullptr)
                safe->setSlotBypass (i, bypassed);
        };
        callbacks.onDryWet = [safe, i] (float wet) {
            if (safe != nullptr)
                safe->setSlotDryWet (i, wet);
        };
        callbacks.onMove = [safe, i] (int delta) {
            juce::MessageManager::callAsync ([safe, i, delta] {
                if (safe != nullptr)
                    safe->moveSlot (i, delta);
            });
        };

        auto view = std::make_unique<SlotView> (*snapshot, i, count, std::move (callbacks));
        canvas->addAndMakeVisible (*view);
        slotViews.push_back (std::move (view));
    }

    addButton.setVisible (count < RackEngine::kMaxSlots);
    updateCanvasSize();
    repaint();
}

void AudyoRackEditor::updateCanvasSize()
{
    const int count = (int) slotViews.size();

    int contentHeight = 16 + count * (SlotView::kSlotHeight + 8);
    contentHeight += addButton.isVisible() ? (46 + 16) : 16;

    const int viewportWidth = juce::jmax (300, viewport.getWidth());
    const int viewportHeight = juce::jmax (100, viewport.getHeight());
    const bool needsScroll = contentHeight > viewportHeight;
    const int canvasWidth = juce::jmax (520, viewportWidth - (needsScroll ? viewport.getScrollBarThickness() : 0));
    const int canvasHeight = juce::jmax (contentHeight, needsScroll ? contentHeight : viewportHeight);

    canvas->setSize (canvasWidth, canvasHeight);

    const int sideInset = 46;
    const int slotWidth = juce::jmax (400, canvasWidth - sideInset * 2);
    int y = 16;

    for (auto& view : slotViews)
    {
        view->setBounds (sideInset, y, slotWidth, SlotView::kSlotHeight);
        y += SlotView::kSlotHeight + 8;
    }

    if (addButton.isVisible())
        addButton.setBounds (sideInset, y + 4, slotWidth, 42);
}

void AudyoRackEditor::refreshPresetList (const juce::File& selectFile)
{
    presetFiles = processor.getPresetManager().listPresets();

    presetBox.clear (juce::dontSendNotification);
    presetBox.addItem ("INIT / NO PRESET", 1);

    int selectedId = 1;
    for (int i = 0; i < presetFiles.size(); ++i)
    {
        presetBox.addItem (presetFiles[i].getFileNameWithoutExtension(), i + 2);
        if (selectFile != juce::File() && selectFile == presetFiles[i])
            selectedId = i + 2;
    }

    presetBox.setSelectedId (selectedId, juce::dontSendNotification);
}

void AudyoRackEditor::showAddMenu()
{
    const auto types = ModuleRegistry::getInstance().getTypes();
    if (types.empty())
        return;

    juce::PopupMenu menu;
    menu.addSectionHeader ("ADD MODULE");
    for (int i = 0; i < (int) types.size(); ++i)
        menu.addItem (i + 1, types[(size_t) i].displayName + "   " + types[(size_t) i].description);

    auto safe = juce::Component::SafePointer<AudyoRackEditor> (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&addButton),
                        [safe, types] (int result) {
                            if (result > 0 && safe != nullptr)
                                safe->addModule (types[(size_t) (result - 1)].typeId);
                        });
}

void AudyoRackEditor::savePresetPrompt()
{
    const auto suggested = presetBox.getSelectedId() > 1 ? presetBox.getText() : juce::String ("My Rack");

    auto* window = new juce::AlertWindow ("SAVE PRESET", "Name this rack preset:", juce::MessageBoxIconType::NoIcon);
    window->addTextEditor ("name", suggested, "Preset name");
    window->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    auto safe = juce::Component::SafePointer<AudyoRackEditor> (this);
    window->enterModalState (true, juce::ModalCallbackFunction::create ([safe, window] (int result) {
                                 if (result != 1 || safe == nullptr)
                                     return;

                                 const auto name = window->getTextEditorContents ("name");
                                 const auto error = safe->processor.savePreset (name);

                                 if (error.isNotEmpty())
                                 {
                                     juce::AlertWindow::showAsync (
                                         juce::MessageBoxOptions()
                                             .withIconType (juce::MessageBoxIconType::WarningIcon)
                                             .withTitle ("Audyo Rack")
                                             .withMessage (error)
                                             .withButton ("OK"),
                                         nullptr);
                                     return;
                                 }

                                 safe->refreshPresetList (
                                     safe->processor.getPresetManager().getDirectory().getChildFile (
                                         juce::File::createLegalFileName (name.trim())
                                         + RackPresetManager::getFileExtension()));
                             }),
                             true);
}

void AudyoRackEditor::addModule (const juce::String& typeId)
{
    auto module = ModuleRegistry::getInstance().create (typeId);
    if (module == nullptr)
        return;

    if (processor.getEngine().addModule (std::move (module)) >= 0)
        rebuildSlots();
}

void AudyoRackEditor::removeSlot (int index)
{
    if (processor.getEngine().removeModule (index))
        rebuildSlots();
}

void AudyoRackEditor::moveSlot (int index, int delta)
{
    const int target = index + delta;
    if (target < 0 || target >= processor.getEngine().getNumSlots())
        return;

    if (processor.getEngine().moveModule (index, target))
        rebuildSlots();
}

void AudyoRackEditor::setSlotBypass (int index, bool bypassed)
{
    processor.getEngine().setBypassed (index, bypassed);
}

void AudyoRackEditor::setSlotDryWet (int index, float wet)
{
    processor.getEngine().setDryWet (index, wet);
}

void AudyoRackEditor::loadPresetFile (const juce::File& file)
{
    const auto error = processor.loadPresetFile (file);

    if (error.isNotEmpty())
    {
        juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                          .withIconType (juce::MessageBoxIconType::WarningIcon)
                                          .withTitle ("Audyo Rack")
                                          .withMessage (error)
                                          .withButton ("OK"),
                                      nullptr);
        return;
    }

    rebuildSlots();
}

} // namespace audyo
