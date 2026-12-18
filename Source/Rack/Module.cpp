#include "Module.h"
#include "ModulePanel.h"

namespace audyo
{

Module::~Module() = default;

std::unique_ptr<juce::Component> Module::createEditor()
{
    return std::make_unique<GenericModulePanel> (*this);
}

Param& Module::getParam (int index) noexcept
{
    jassert (juce::isPositiveAndBelow (index, (int) params.size()));
    return *params[(size_t) index];
}

const Param& Module::getParam (int index) const noexcept
{
    jassert (juce::isPositiveAndBelow (index, (int) params.size()));
    return *params[(size_t) index];
}

Param* Module::findParam (juce::StringRef id) noexcept
{
    for (auto& p : params)
        if (p->getId() == id)
            return p.get();
    return nullptr;
}

const Param* Module::findParam (juce::StringRef id) const noexcept
{
    for (const auto& p : params)
        if (p->getId() == id)
            return p.get();
    return nullptr;
}

Param& Module::addParam (ParamSpec spec)
{
    jassert (findParam (spec.id) == nullptr);
    params.push_back (std::make_unique<Param> (std::move (spec)));
    return *params.back();
}

} // namespace audyo
