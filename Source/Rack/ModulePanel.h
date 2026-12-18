#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>
#include <vector>
#include "Module.h"

namespace audyo
{

class ParamKnob;

/** Auto-generated panel: one knob per continuous parameter, one combo box per choice. */
class GenericModulePanel : public juce::Component
{
public:
    explicit GenericModulePanel (Module& moduleToShow);
    ~GenericModulePanel() override;

    void resized() override;

private:
    Module& module;
    std::vector<std::unique_ptr<ParamKnob>> knobs;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GenericModulePanel)
};

} // namespace audyo
