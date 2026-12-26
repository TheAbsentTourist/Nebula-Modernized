#include "Game/Screen/NebulaFirstBoot.hpp"
#include "Game/System/NebulaHost.hpp"
#include <nebula_game_api.h>

namespace NebulaFirstBoot {
    bool isHolding() { return NebulaHost::option(NEBULA_OPTION_FIRST_BOOT_HOLD) != 0; }
}