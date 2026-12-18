#include "../Rack/ModuleRegistry.h"
#include "CutModule.h"

namespace audyo
{

void registerBuiltInModules (ModuleRegistry& registry)
{
    registry.registerType ({ CutModule::kTypeId, "CUT", "Low / high / band roll-off with drive",
                             [] { return std::make_shared<CutModule>(); } });
}

} // namespace audyo
