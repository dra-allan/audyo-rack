#include "../Rack/ModuleRegistry.h"
#include "CutModule.h"
#include "SpaceModule.h"
#include "MoveModule.h"
#include "UnderwaterModule.h"

namespace audyo
{

void registerBuiltInModules (ModuleRegistry& registry)
{
    registry.registerType ({ CutModule::kTypeId, "CUT", "Low / high / band roll-off with drive",
                             [] { return std::make_shared<CutModule>(); } });
    registry.registerType ({ SpaceModule::kTypeId, "SPACE", "Stereo reverb with pre-delay and tone",
                             [] { return std::make_shared<SpaceModule>(); } });
    registry.registerType ({ MoveModule::kTypeId, "MOVE", "Stereo tremolo / auto-pan movement",
                             [] { return std::make_shared<MoveModule>(); } });
    registry.registerType ({ UnderwaterModule::kTypeId, "UNDERWATER", "Tempo-synced sweeping low-pass",
                             [] { return std::make_shared<UnderwaterModule>(); } });
}

} // namespace audyo
