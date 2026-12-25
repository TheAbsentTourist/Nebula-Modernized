// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "galaxy/ui/settings_list_scroll.h"
#include "galaxy/content_viewport.h"
#include "galaxy/input_bindings.h"
#include "galaxy/ui/settings_model.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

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

// NebulaSettingsMenu list scroll wheel scaling (row height: settings_list_scroll::kMenuRowHeightLayout).
inline constexpr float kWheelLayoutDivisor = 1200.0f;
// NebulaSettingsMenu::readPointer: screen Y 0..NEBULA_AUTHORED_LINES through convertScreenPosToLayoutPos.
inline constexpr float kAuthoredScreenLines = 456.0f;

[[nodiscard]] constexpr float settings_menu_layout_vertical_fit(double content_aspect) noexcept {
    constexpr double kDesignAspect = 16.0 / 9.0;
    const double aspect = std::clamp(content_aspect, kNarrowestContentAspect, kWidestContentAspect);
    return static_cast<float>(std::max(1.0, kDesignAspect / aspect));
}

// Layout height for wheel = turn * height / 1200 (matches fabsf(bottom.y - top.y) in readPointer).
[[nodiscard]] constexpr float settings_menu_wheel_layout_height(double content_aspect) noexcept {
    return kAuthoredScreenLines * settings_menu_layout_vertical_fit(content_aspect);
}
// NebulaSettingsMenu::placeRows eases mScroll toward mScrollTarget by this factor each frame.
inline constexpr float kListScrollEaseFactor = 0.5f;

[[nodiscard]] inline float ease_list_scroll_layout(float current, float target) noexcept {
    return current + (target - current) * kListScrollEaseFactor;
}

[[nodiscard]] inline float wheel_turn_to_layout_scroll(float wheel_120ths, float layout_screen_height) noexcept {
    return wheel_120ths * layout_screen_height / kWheelLayoutDivisor;
}

[[nodiscard]] inline float wheel_turn_to_row_scroll(float wheel_120ths, float layout_screen_height) noexcept {
    return wheel_turn_to_layout_scroll(wheel_120ths, layout_screen_height) /
           settings_list_scroll::kMenuRowHeightLayout;
}

// First row index shown after a right-stick scroll (mScrollTarget -= wheel in the game menu).
[[nodiscard]] inline float advance_first_visible_row(float first_visible, float row_delta, unsigned row_count,
                                                     unsigned visible_rows) noexcept {
    if (row_count <= visible_rows) {
        return 0.0f;
    }
    const float max_first = static_cast<float>(row_count - visible_rows);
    return std::clamp(first_visible - row_delta, 0.0f, max_first);
}

// Selectable row indices that stay in view at fractional scroll `first_visible` (row indices scrolled past the
// top edge). Uses the same scroll margin as NebulaSettingsMenu::placeRows so the host does not move selection before
// the eased list catches up to pointer_wheel scroll.
[[nodiscard]] inline std::pair<unsigned, unsigned> pad_fully_visible_row_indices(
    float first_visible, unsigned row_count, unsigned visible_rows) noexcept {
    if (row_count == 0u) {
        return {0u, 0u};
    }
    if (row_count <= visible_rows) {
        return {0u, row_count - 1u};
    }
    using settings_list_scroll::kSettingsListSelectionScrollMarginRows;
    const float max_first = static_cast<float>(row_count - visible_rows);
    const float scroll = std::clamp(first_visible, 0.0f, max_first);
    const float first_row =
        std::floor(scroll - kSettingsListSelectionScrollMarginRows + 1e-4f);
    const float last_row = std::floor(scroll + static_cast<float>(visible_rows) - 1.0f +
                                    kSettingsListSelectionScrollMarginRows + 1e-4f);
    unsigned first = static_cast<unsigned>(std::max(0.0f, first_row));
    unsigned last = static_cast<unsigned>(std::max(0.0f, last_row));
    if (first >= row_count) {
        first = row_count - 1u;
    }
    if (last >= row_count) {
        last = row_count - 1u;
    }
    if (first > last) {
        last = first;
    }
    return {first, last};
}

// Keeps `selected` on a selectable row inside the pad scroll window; unchanged when still visible.
template <typename IsHeading>
[[nodiscard]] inline unsigned clamp_selected_to_pad_visible_window(unsigned selected, float first_visible,
                                                                     unsigned row_count, unsigned visible_rows,
                                                                     IsHeading is_heading) noexcept {
    if (row_count == 0u) {
        return 0u;
    }
    if (row_count <= visible_rows) {
        return selected;
    }
    const auto [first, last] = pad_fully_visible_row_indices(first_visible, row_count, visible_rows);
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