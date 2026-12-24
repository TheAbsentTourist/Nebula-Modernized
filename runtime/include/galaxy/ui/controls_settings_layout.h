// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "galaxy/ui/settings_list_scroll.h"
#include "galaxy/input_bindings.h"
#include "galaxy/ui/settings_model.h"
#include <algorithm>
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

// NebulaSettingsMenu list scroll (NebulaSettingsMenu.cpp cRowHeight and wheel scaling).
inline constexpr float kMenuRowHeightLayout = 38.0f;
inline constexpr float kWheelLayoutDivisor = 1200.0f;

[[nodiscard]] inline float wheel_turn_to_layout_scroll(float wheel_120ths, float layout_screen_height) noexcept {
    return wheel_120ths * layout_screen_height / kWheelLayoutDivisor;
}

[[nodiscard]] inline float wheel_turn_to_row_scroll(float wheel_120ths, float layout_screen_height) noexcept {
    return wheel_turn_to_layout_scroll(wheel_120ths, layout_screen_height) / kMenuRowHeightLayout;
}

// First row index shown after a right-stick scroll (mScrollTarget -= wheel in the game menu).
[[nodiscard]] inline float advance_first_visible_row(float first_visible, float row_delta, unsigned row_count) noexcept {
    if (row_count <= kNativeSettingsVisibleRows) {
        return 0.0f;
    }
    const float max_first = static_cast<float>(row_count - kNativeSettingsVisibleRows);
    return std::clamp(first_visible - row_delta, 0.0f, max_first);
}

// Keeps `selected` on a selectable row inside the pad scroll window; unchanged when still visible.
template <typename IsHeading>
[[nodiscard]] inline unsigned clamp_selected_to_pad_visible_window(unsigned selected, float first_visible,
                                                                     unsigned row_count, IsHeading is_heading) noexcept {
    if (row_count == 0u) {
        return 0u;
    }
    if (row_count <= kNativeSettingsVisibleRows) {
        return selected;
    }
    const unsigned first = static_cast<unsigned>(std::floor(first_visible + 1e-4f));
    unsigned last = first + kNativeSettingsVisibleRows - 1u;
    if (last >= row_count) {
        last = row_count - 1u;
    }
    if (selected >= first && selected <= last) {
        return selected;
    }
    if (selected < first) {
        for (unsigned row = first; row <= last; ++row) {
            if (!is_heading(row)) {
                return row;
            }
        }
    } else {
        for (unsigned row = last; row >= first; --row) {
            if (!is_heading(row)) {
                return row;
            }
            if (row == first) {
                break;
            }
        }
    }
    return selected;
}
}  // namespace settings_pad_scroll

// Settings list scrollbar: one layout for draw and hit-test (NebulaSettingsMenu placeRows / readPointer).
}  // namespace galaxy::ui