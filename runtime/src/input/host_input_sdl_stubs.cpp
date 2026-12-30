// SPDX-License-Identifier: GPL-3.0-only
// SDL/Linux hosts do not compile host_input.cpp (Win32/XInput). Minimal symbols fork services and preview code expect.
#include "galaxy/input/host_input.h"

namespace galaxy::host {

bool menu_controller_led() noexcept {
    return false;
}

bool pads_drop_injected_window_keys() noexcept {
    return false;
}

void publish_native_pointer_input_origin(bool, bool) noexcept {}

bool native_pointer_input_injected(bool) noexcept {
    return false;
}

bool live_menu_pointer_cursor() noexcept {
    return true;
}

bool live_steam_touch_pointer() noexcept {
    return false;
}

std::uint32_t live_pointer_rest_present_milli() noexcept {
    return 0u;
}

}  // namespace galaxy::host