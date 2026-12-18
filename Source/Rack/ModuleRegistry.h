#pragma once

#include <juce_core/juce_core.h>
#include <functional>
#include <memory>
#include <vector>
#include "Module.h"

namespace audyo
{

struct ModuleTypeInfo
{
    juce::String typeId;
    juce::String displayName;
    juce::String description;
    std::function<std::shared_ptr<Module>()> create;
};

class ModuleRegistry
{
public:
    static ModuleRegistry& getInstance();

    /** Registers a module type. Duplicate type ids are ignored. */
    void registerType (ModuleTypeInfo info);

    std::shared_ptr<Module> create (const juce::String& typeId) const;
    std::vector<ModuleTypeInfo> getTypes() const;
    bool contains (const juce::String& typeId) const;
    void clear();

private:
    mutable juce::CriticalSection lock;
    std::vector<ModuleTypeInfo> types;
};

/** Adds every module shipped with Audyo Rack to the registry. */
void registerBuiltInModules (ModuleRegistry& registry);

} // namespace audyo
