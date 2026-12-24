// SPDX-License-Identifier: GPL-3.0-only
#pragma once

// Pure orbit-camera input remapping (galaxy-orbit-camera/source/main.lum): menu pointer context, menu-click gating,
// and injected game controls (Star Bits / pointer aim / pointer_on). No game or host dependencies beyond button bits.

#include "galaxy/orbit_camera/orbit_input_modes.hpp"

#include <cstdint>

namespace galaxy::orbit_camera {

struct GameControls {
    std::uint32_t buttons = 0;
    float stick_x = 0.0f;
    float stick_y = 0.0f;
    float pointer_x = 0.0f;
    float pointer_y = 0.0f;
    std::uint8_t pointer_on = 0;
    std::uint8_t shake = 0;
    std::uint8_t device = 0;
};

struct PointerContextQuery {
    bool window_focused = true;
    bool holds_player = true;
    bool menu_inject = false;
    bool menu_active = false;
    std::int32_t star_pointer_mode = 25;
    bool star_piece_target = false;
    bool mario_launcher = false;
    // Mouse, keyboard pointer keys, or a real Wii Remote: the menu Star Pointer cursor may show when pointer_on is off.
    bool menu_pointer_cursor = true;
};

[[nodiscard]] bool pointerMenuContext(const PointerContextQuery& query) noexcept;
[[nodiscard]] bool pointerPlayContext(const PointerContextQuery& query, bool pointer_held) noexcept;

struct MenuInjectState {
    orbit_input::MenuClick menu_click{};
    bool menu_was = false;
    bool menu_left_was = false;
};

GameControls injectMenuOrRaw(MenuInjectState& state, const PointerContextQuery& query, bool pointer_held, bool left_down,
                             const GameControls& raw);

struct OrbitPlayInject {
    bool aiming = false;
    bool bits = false;
    bool grab = false;
    bool use_host_pointer = false;
    // Steam trackpad touch cursor mode: the host pointer moves on the picture without holding aim.
    bool steam_touch_pointer = false;
    float pointer_x = 0.0f;
    float pointer_y = 0.0f;
};

GameControls injectGame(const GameControls& raw, const OrbitPlayInject& play) noexcept;

}  // namespace galaxy::orbit_camera