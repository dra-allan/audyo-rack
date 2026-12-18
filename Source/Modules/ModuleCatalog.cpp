#include "../Rack/ModuleRegistry.h"
#include "CutModule.h"
#include "SpaceModule.h"

namespace audyo
{

void registerBuiltInModules (ModuleRegistry& registry)
{
    registry.registerType ({ CutModule::kTypeId, "CUT", "Low / high / band roll-off with drive",
                             [] { return std::make_shared<CutModule>(); } });
    registry.registerType ({ SpaceModule::kTypeId, "SPACE", "Stereo reverb with pre-delay and tone",
                             [] { return std::make_shared<SpaceModule>(); } });
}

} // namespace audyo
