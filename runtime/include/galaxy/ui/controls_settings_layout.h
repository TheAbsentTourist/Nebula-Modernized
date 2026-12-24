// SPDX-License-Identifier: GPL-3.0-only
#pragma once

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
namespace settings_list_scroll {
inline constexpr float kTrackVisualWidth = 4.0f;
inline constexpr float kTrackHitHalfWidth = 12.0f;
inline constexpr float kTrackInsetFromList = 12.0f;
inline constexpr float kTrackInsetInspector = 6.0f;

enum class Hit : std::uint8_t { None, Thumb, Track };

struct Metrics {
    float list_top = 0.0f;
    float track_x = 0.0f;
    float track_center_y = 0.0f;
    float track_height = 0.0f;
    float thumb_height = 0.0f;
    float thumb_center_y = 0.0f;
    float max_scroll = 0.0f;
    float travel = 0.0f;
    bool visible = false;
};

[[nodiscard]] inline float clamp_scroll(float scroll, float max_scroll) noexcept {
    if (scroll < 0.0f) {
        return 0.0f;
    }
    if (scroll > max_scroll) {
        return max_scroll;
    }
    return scroll;
}

[[nodiscard]] inline Metrics metrics(float list_top, float list_bottom, float list_right, float content_height,
                                     float scroll, bool inspector_active) noexcept {
    Metrics out{};
    const float list_height = list_top - list_bottom;
    out.max_scroll = content_height > list_height ? content_height - list_height : 0.0f;
    out.visible = out.max_scroll > 0.5f;
    if (!out.visible) {
        return out;
    }
    out.list_top = list_top;
    out.track_height = list_height;
    out.track_center_y = (list_top + list_bottom) * 0.5f;
    const float inset = inspector_active ? kTrackInsetInspector : kTrackInsetFromList;
    out.track_x = list_right + inset;
    out.thumb_height = list_height * list_height / content_height;
    if (out.thumb_height > list_height) {
        out.thumb_height = list_height;
    }
    out.travel = list_height - out.thumb_height;
    const float ratio = out.max_scroll > 0.0f ? scroll / out.max_scroll : 0.0f;
    out.thumb_center_y = list_top - out.thumb_height * 0.5f - out.travel * ratio;
    return out;
}

[[nodiscard]] inline float scroll_for_thumb_center_y(float thumb_center_y, const Metrics& bar) noexcept {
    if (!bar.visible || bar.travel <= 0.0f) {
        return 0.0f;
    }
    const float numer = bar.list_top - bar.thumb_height * 0.5f - thumb_center_y;
    return clamp_scroll(bar.max_scroll * numer / bar.travel, bar.max_scroll);
}

[[nodiscard]] inline float scroll_from_thumb_drag(float thumb_center_y_at_press, float thumb_center_y_now,
                                                  float scroll_at_press, const Metrics& bar) noexcept {
    if (!bar.visible || bar.travel <= 0.0f) {
        return scroll_at_press;
    }
    const float delta = thumb_center_y_at_press - thumb_center_y_now;
    return clamp_scroll(scroll_at_press + delta * bar.max_scroll / bar.travel, bar.max_scroll);
}

[[nodiscard]] inline Hit hit_test(float x, float y, const Metrics& bar) noexcept {
    if (!bar.visible) {
        return Hit::None;
    }
    if (std::fabs(x - bar.track_x) > kTrackHitHalfWidth) {
        return Hit::None;
    }
    const float track_top = bar.track_center_y + bar.track_height * 0.5f;
    const float track_bottom = bar.track_center_y - bar.track_height * 0.5f;
    if (y > track_top || y < track_bottom) {
        return Hit::None;
    }
    const float thumb_top = bar.thumb_center_y + bar.thumb_height * 0.5f;
    const float thumb_bottom = bar.thumb_center_y - bar.thumb_height * 0.5f;
    if (y <= thumb_top && y >= thumb_bottom) {
        return Hit::Thumb;
    }
    return Hit::Track;
}
}  // namespace settings_list_scroll

}  // namespace galaxy::ui