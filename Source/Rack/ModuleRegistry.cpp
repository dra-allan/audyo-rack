#include "ModuleRegistry.h"

namespace audyo
{

ModuleRegistry& ModuleRegistry::getInstance()
{
    static ModuleRegistry instance;
    return instance;
}

void ModuleRegistry::registerType (ModuleTypeInfo info)
{
    if (info.typeId.isEmpty() || ! info.create)
        return;

    const juce::ScopedLock sl (lock);

    for (const auto& existing : types)
        if (existing.typeId == info.typeId)
            return;

    types.push_back (std::move (info));
}

std::shared_ptr<Module> ModuleRegistry::create (const juce::String& typeId) const
{
    std::function<std::shared_ptr<Module>()> factory;

    {
        const juce::ScopedLock sl (lock);
        for (const auto& info : types)
        {
            if (info.typeId == typeId)
            {
                factory = info.create;
                break;
            }
        }
    }

    return factory ? factory() : nullptr;
}

std::vector<ModuleTypeInfo> ModuleRegistry::getTypes() const
{
    const juce::ScopedLock sl (lock);
    return types;
}

bool ModuleRegistry::contains (const juce::String& typeId) const
{
    const juce::ScopedLock sl (lock);
    for (const auto& info : types)
        if (info.typeId == typeId)
            return true;
    return false;
}

void ModuleRegistry::clear()
{
    const juce::ScopedLock sl (lock);
    types.clear();
}

} // namespace audyo
