#include "ModulePanel.h"
#include "../UI/ParamKnob.h"

namespace audyo
{

GenericModulePanel::GenericModulePanel (Module& moduleToShow)
    : module (moduleToShow)
{
    const auto accent = module.getAccentColour();

    for (int i = 0; i < module.getNumParameters(); ++i)
    {
        auto knob = std::make_unique<ParamKnob> (module.getParam (i), accent);
        addAndMakeVisible (*knob);
        knobs.push_back (std::move (knob));
    }
}

GenericModulePanel::~GenericModulePanel() = default;

void GenericModulePanel::resized()
{
    const int count = (int) knobs.size();
    if (count == 0)
        return;

    auto area = getLocalBounds();
    int totalWidth = 0;
    for (const auto& knob : knobs)
        totalWidth += knob->getPreferredWidth();

    const int spare = juce::jmax (0, area.getWidth() - totalWidth);
    const int gap = count > 1 ? juce::jlimit (4, 18, spare / (count - 1)) : 0;
    const int usedWidth = totalWidth + gap * (count - 1);
    int x = area.getX() + juce::jmax (0, (area.getWidth() - usedWidth) / 2);

    for (auto& knob : knobs)
    {
        const int w = knob->getPreferredWidth();
        const int h = juce::jmin (area.getHeight(), knob->getPreferredHeight());
        knob->setBounds (x, area.getY() + (area.getHeight() - h) / 2, w, h);
        x += w + gap;
    }
}

} // namespace audyo
