// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "galaxy/ui/settings_list_scroll.h"
#include "galaxy/input_bindings.h"
#include <cmath>
#include <cstdint>

namespace galaxy::ui {

// CONTROLS page: the Steam subcategory is shown only for the device being edited, not merely connected.
[[nodiscard]] constexpr bool controls_steam_settings_visible(galaxy::input::ControlScheme scheme) noexcept {
    return scheme == galaxy::input::ControlScheme::Steam;
}

namespace settings_pad_scroll {
inline constexpr float kRightStickDeadzone = 0.22f;
// Wheel delta per second at full deflection (same units as WM_MOUSEWHEEL: 120 per notch; the game's menu scales).
inline constexpr float kWheelPerSecond = 1800.0f;

[[nodiscard]] inline float right_stick_wheel_delta(float stick_y, std::uint64_t now_ms,
                                                   std::uint64_t& last_sample_ms) noexcept {
    if (last_sample_ms == 0u) {
        last_sample_ms = now_ms;
        return 0.0f;
    }
    const float dt = static_cast<float>(now_ms - last_sample_ms) * 0.001f;
    last_sample_ms = now_ms;
    if (dt <= 0.0f) {
        return 0.0f;
    }
    const float magnitude = std::fabs(stick_y);
    if (magnitude <= kRightStickDeadzone) {
        return 0.0f;
    }
    // NebulaSettingsMenu does mScrollTarget -= wheel: stick down (negative Y) must yield negative wheel.
    const float scaled =
        (magnitude - kRightStickDeadzone) / (1.0f - kRightStickDeadzone);
    return (stick_y / magnitude) * scaled * kWheelPerSecond * dt;
}
}  // namespace settings_pad_scroll

// Settings list scrollbar: one layout for draw and hit-test (NebulaSettingsMenu placeRows / readPointer).
}  // namespace galaxy::ui