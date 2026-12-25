#include "Game/System/NebulaInputLead.hpp"

#include "Game/System/NebulaHost.hpp"
#include "Game/System/NebulaInput.hpp"
#include "Game/Util/PlayerInputUtil.hpp"
#include <nebula_game_api.h>
#include "galaxy/main_menu.h"

namespace NebulaInputLead {
bool menuNavigationControllerLed() {
    bool host_led = false;
    const NebulaHostServices* const host = nebula_host();
    if (host->menu_controller_led != nullptr) {
        host_led = host->menu_controller_led(host->user) != 0;
    } else {
        host_led = MR::isConnectedInput(PLAYER_1);
    }
    return galaxy::main_menu::menu_navigation_controller_led(NebulaHost::option(NEBULA_OPTION_INPUT_MODE), host_led);
}
}  // namespace NebulaInputLead