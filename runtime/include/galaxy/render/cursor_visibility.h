#pragma once

#include "galaxy/pointer_control.h"

namespace galaxy::render {

// When the host should show the system arrow cursor instead of hiding it for gameplay.
[[nodiscard]] constexpr bool os_arrow_cursor_for_host_menu_input(
    const bool unified_pointer,
    const bool settings_overlay_visible,
    const bool launcher_visible,
    const std::int32_t star_pointer_mode,
    const galaxy::input::PointerSource pointer_owner) noexcept {
    if (unified_pointer) {
        return false;
    }
    if (settings_overlay_visible || launcher_visible) {
        return true;
    }
    if (galaxy::input::star_pointer_mode_suppresses_drawn_pointer(star_pointer_mode)) {
        return pointer_owner == galaxy::input::PointerSource::Mouse ||
               pointer_owner == galaxy::input::PointerSource::Keys;
    }
    return false;
}

}  // namespace galaxy::render