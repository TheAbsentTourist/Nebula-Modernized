// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/orbit_camera/orbit_camera_input.hpp"

#include "galaxy/native_input.h"
#include "galaxy/orbit_camera/orbit_host_bridge.h"

namespace galaxy::orbit_camera {
namespace {

std::uint32_t withoutButton(std::uint32_t buttons, std::uint32_t bit) noexcept {
    if ((buttons & bit) != 0) {
        return buttons - bit;
    }
    return buttons;
}

}  // namespace

bool pointerMenuContext(const PointerContextQuery& query) noexcept {
    if (!query.window_focused) {
        return false;
    }
    if (!query.holds_player) {
        return true;
    }
    if (query.menu_active) {
        return true;
    }
    if (orbit_input::pointerMenuMode(query.star_pointer_mode)) {
        return true;
    }
    if (orbit_input::grabStarPointerMode(query.star_pointer_mode)) {
        return true;
    }
    return false;
}

bool pointerPlayContext(const PointerContextQuery& query, bool pointer_held) noexcept {
    if (pointerMenuContext(query)) {
        return true;
    }
    if (query.star_piece_target || query.mario_launcher) {
        return true;
    }
    return pointer_held;
}

GameControls injectMenuOrRaw(MenuInjectState& state, const PointerContextQuery& query, bool pointer_held, bool left_down,
                             const GameControls& raw) {
    const bool in_menu = pointerMenuContext(query);
    const bool left_pressed = left_down && !state.menu_left_was;
    state.menu_left_was = left_down;
    const bool entered = in_menu && !state.menu_was;
    state.menu_click = orbit_input::menuClickStep(state.menu_click, in_menu, left_down, entered);
    state.menu_was = in_menu;

    GameControls out = raw;
    if (orbit_input::menuSelect(state.menu_click, in_menu, left_down) ||
        orbit_input::menuSelectPressed(state.menu_click, in_menu, left_pressed)) {
        out.buttons |= galaxy::input::kButtonA;
    }

    std::uint8_t pointing = 0;
    if (pointerPlayContext(query, pointer_held)) {
        if (raw.pointer_on != 0u) {
            pointing = raw.pointer_on;
        } else if (query.menu_pointer_cursor) {
            pointing = 1u;
        }
    }
    out.pointer_on = pointing;
    return out;
}

GameControls injectGame(const GameControls& raw, const OrbitPlayInject& play) noexcept {
    GameControls out = raw;
    std::uint32_t buttons = raw.buttons;
    const bool crouch = (buttons & galaxy::input::kButtonZ) != 0u;
    if (play.aiming) {
        buttons = withoutButton(buttons, galaxy::input::kButtonZ);
        buttons = withoutButton(buttons, galaxy::input::kButtonA);
        buttons = withoutButton(buttons, galaxy::input::kButtonB);
    }
    std::uint8_t shake = raw.shake;
    const bool grab = play.grab || orbit_input::grabStarPointerMode(orbit_host_frame().star_pointer_mode);
    // Left trigger crouch (Z) outranks a stale star-bit chord (mouse left / RB) from the previous frame.
    const bool star_bits = play.bits && !crouch;
    if (star_bits) {
        if (grab) {
            buttons |= galaxy::input::kButtonA;
            buttons = withoutButton(buttons, galaxy::input::kButtonB);
        } else {
            buttons = withoutButton(buttons, galaxy::input::kButtonA);
            buttons |= galaxy::input::kButtonB;
        }
        shake = 0;
    } else if (crouch && !play.aiming) {
        buttons = withoutButton(buttons, galaxy::input::kButtonB);
    }
    std::uint8_t pointing = 0;
    if (play.aiming || star_bits || grab) {
        pointing = 1;
    } else if (play.steam_touch_pointer && raw.pointer_on != 0u) {
        pointing = raw.pointer_on;
    }
    out.buttons = buttons;
    out.shake = shake;
    // Mouse aim with no host sample uses the orbit integrator. Pad aim, Steam touch cursor, and host-mouse aim keep the
    // live-controls pointer (raw) when the host has the pointer on.
    const bool raw_pointer =
      play.steam_touch_pointer || (play.aiming && (play.use_host_pointer || raw.pointer_on != 0u));
    if (raw_pointer) {
        out.pointer_x = raw.pointer_x;
        out.pointer_y = raw.pointer_y;
    } else {
        out.pointer_x = play.pointer_x;
        out.pointer_y = play.pointer_y;
    }
    out.pointer_on = pointing;
    return out;
}

}  // namespace galaxy::orbit_camera