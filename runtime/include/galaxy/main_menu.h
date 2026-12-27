// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "galaxy/pointer_control.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace galaxy::main_menu {

// NebulaMainMenu uses file-select star pointer mode: title mode hides and invalidates 1P pointer hit-testing.
inline constexpr std::int32_t kStarPointerMode = galaxy::input::kStarPointerModeFileSelect;

inline constexpr char kReportIssueUrl[] =
    "https://github.com/TheAbsentTourist/Nebula-Modernized/issues/new";

enum class PlayLabel {
    Play,
    NewGame,
};

enum class MenuButton : std::uint8_t {
    Play = 0,
    Settings = 1,
    Quit = 2,
    GitHub = 3,
};

inline constexpr std::uint8_t kMenuButtonCount = 4u;

// Host title-start chord bits (NEBULA_TITLE_START_*).
inline constexpr std::uint32_t kTitleChordSpace = 1u << 0;
inline constexpr std::uint32_t kTitleChordL1 = 1u << 1;
inline constexpr std::uint32_t kTitleChordR1 = 1u << 2;

// Nebula layout canvas (NEBULA_AUTHORED_LINES): 456 lines tall; +Y is up from centre.
inline constexpr float kAuthoredScreenLines = 456.0f;
inline constexpr float kLogoGapAbovePlay = 15.0f;
inline constexpr float kLogoTopMargin = 15.0f;
// PicLogo / PicLogoGalaxy bounds (PicLogoShine excluded) match ink; measured art height is used as-is.
inline constexpr float kLogoPreferredScale = 1.0f;
inline constexpr float kStackPillGap = 8.0f;
inline constexpr float kQuitBottomMargin = 22.0f;
inline constexpr float kCopyrightBottomMargin = 16.0f;
inline constexpr float kQuitGapAboveCopyright = 14.0f;
// Menu pill stack sits below the canvas origin so the logo keeps the upper band and
// © Nintendo keeps a clear strip under Quit.
inline constexpr float kStackCenterYOffset = -64.0f;

[[nodiscard]] inline PlayLabel play_label(bool any_save_created) noexcept {
    return any_save_created ? PlayLabel::Play : PlayLabel::NewGame;
}

[[nodiscard]] inline bool title_start_held(std::uint32_t chord, bool prefer_keyboard) noexcept {
    if (prefer_keyboard) {
        return (chord & kTitleChordSpace) != 0u;
    }
    return (chord & kTitleChordL1) != 0u && (chord & kTitleChordR1) != 0u;
}

[[nodiscard]] inline bool title_start_pressed(std::uint32_t chord, std::uint32_t previous, bool prefer_keyboard) noexcept {
    if (!title_start_held(chord, prefer_keyboard)) {
        return false;
    }
    return !title_start_held(previous, prefer_keyboard);
}

// Matches nebula_game_api.h NebulaInputMode values.
inline constexpr std::int32_t kInputModeAuto = 0;
inline constexpr std::int32_t kInputModeKeyboardMouse = 1;
inline constexpr std::int32_t kInputModeController = 2;
inline constexpr std::int32_t kInputModeWiiRemote = 3;

// Whether pad-style prompts and start chords apply (not keyboard and mouse). In Auto, `host_controller_led` is the host's
// menu_controller_led (last-used device); explicit modes ignore it.
[[nodiscard]] inline bool menu_navigation_controller_led(std::int32_t input_mode, bool host_controller_led) noexcept {
    if (input_mode == kInputModeKeyboardMouse) {
        return false;
    }
    if (input_mode == kInputModeController || input_mode == kInputModeWiiRemote) {
        return true;
    }
    return host_controller_led;
}

[[nodiscard]] inline bool title_prefers_keyboard_prompt(std::int32_t input_mode, bool host_controller_led) noexcept {
    return !menu_navigation_controller_led(input_mode, host_controller_led);
}

// Vertical pad navigation between the four menu targets; GitHub is below Quit.
[[nodiscard]] inline MenuButton menu_neighbor(MenuButton from, int delta_y) noexcept {
    if (delta_y == 0) {
        return from;
    }
    switch (from) {
    case MenuButton::Play:
        return delta_y > 0 ? MenuButton::Settings : from;
    case MenuButton::Settings:
        return delta_y > 0 ? MenuButton::Quit : MenuButton::Play;
    case MenuButton::Quit:
        return delta_y > 0 ? MenuButton::GitHub : MenuButton::Settings;
    case MenuButton::GitHub:
        return delta_y < 0 ? MenuButton::Quit : from;
    }
    return from;
}

struct VerticalLayoutInput {
    float screen_half_height = kAuthoredScreenLines * 0.5f;
    float pill_height = 40.0f;
    float stack_gap = 48.0f;
    float logo_art_height = 0.0f;
    float copyright_height = 0.0f;
};

struct VerticalLayout {
    float play_center_y = 0.0f;
    float settings_center_y = 0.0f;
    float quit_center_y = 0.0f;
    float logo_center_y = 0.0f;
    float logo_scale = kLogoPreferredScale;
    float play_top_y = 0.0f;
    float logo_top_y = 0.0f;
    float logo_bottom_y = 0.0f;
    float quit_bottom_y = 0.0f;
    float copyright_center_y = 0.0f;
    float copyright_top_y = 0.0f;
    float copyright_bottom_y = 0.0f;
};

// SMGTitleLogo's origin is not the logo art's vertical centre. Shift the pane so the
// measured art centre lands on logo_center_y after logo_scale.
[[nodiscard]] inline float logo_pane_translate_y(float logo_center_y, float art_center_offset_y, float logo_scale) noexcept {
    return logo_center_y - art_center_offset_y * logo_scale;
}

// PicNintendo is a child of SMGTitleLogo: undo the parent scale/translate so the
// copyright keeps authored scale and sits at copyright_center_y in screen space.
[[nodiscard]] inline float copyright_pane_local_scale(float authored_scale, float parent_screen_scale) noexcept {
    if (parent_screen_scale == 0.0f) {
        return authored_scale;
    }
    return authored_scale / parent_screen_scale;
}

[[nodiscard]] inline float copyright_pane_local_y(float copyright_center_y, float parent_screen_y, float parent_screen_scale_y) noexcept {
    if (parent_screen_scale_y == 0.0f) {
        return copyright_center_y - parent_screen_y;
    }
    return (copyright_center_y - parent_screen_y) / parent_screen_scale_y;
}

[[nodiscard]] inline float copyright_pane_local_x(float parent_screen_x, float parent_screen_scale_x) noexcept {
    if (parent_screen_scale_x == 0.0f) {
        return -parent_screen_x;
    }
    return -parent_screen_x / parent_screen_scale_x;
}

[[nodiscard]] inline float stack_gap_for_pill(float pill_height) noexcept {
    return pill_height + kStackPillGap;
}

// Pill height from authored pane sizes. ButtonAppear/Wait may scale StartButton; that scale is
// not the stacked pill's layout height.
[[nodiscard]] inline float pill_height_from_authored(float middle_height, float picture_scale_y,
                                                     float stack_scale) noexcept {
    return middle_height * picture_scale_y * stack_scale;
}

// Keep the last successful logo measure when a later measure fails (kill/appear on return from
// file select). Zeroing metrics is what leaves the title-scale logo on that path: the first
// Main Menu visit still had init's measure, the return visit did not.
[[nodiscard]] inline float retained_measure(float previous, float measured, bool measured_ok) noexcept {
    return measured_ok && measured > 0.0f ? measured : previous;
}

inline void place_copyright_band(VerticalLayout& out, const VerticalLayoutInput& in) noexcept {
    if (in.copyright_height > 0.0f) {
        const float copyright_half = in.copyright_height * 0.5f;
        out.copyright_bottom_y = -in.screen_half_height + kCopyrightBottomMargin;
        out.copyright_center_y = out.copyright_bottom_y + copyright_half;
        out.copyright_top_y = out.copyright_center_y + copyright_half;
    } else {
        out.copyright_bottom_y = -in.screen_half_height;
        out.copyright_center_y = out.copyright_bottom_y;
        out.copyright_top_y = out.copyright_bottom_y;
    }
}

inline float quit_bottom_limit(const VerticalLayoutInput& in, const VerticalLayout& copyright) noexcept {
    if (in.copyright_height > 0.0f) {
        return copyright.copyright_top_y + kQuitGapAboveCopyright;
    }
    return -in.screen_half_height + kQuitBottomMargin;
}

[[nodiscard]] inline float logo_visible_art_height(float measured_quad_height) noexcept {
    return measured_quad_height > 0.0f ? measured_quad_height : 0.0f;
}

inline void place_logo_in_upper_band(VerticalLayout& out, const VerticalLayoutInput& in, float play_top, float max_logo_top) noexcept {
    float logo_scale = kLogoPreferredScale;
    const float upper_bottom = play_top + kLogoGapAbovePlay;
    const float available = max_logo_top - upper_bottom;
    const float visible_art_height = logo_visible_art_height(in.logo_art_height);
    if (visible_art_height > 0.0f) {
        if (available > 0.0f) {
            logo_scale = std::min(logo_scale, available / visible_art_height);
        } else {
            logo_scale = 0.1f;
        }
    }
    const float visible_half = visible_art_height * logo_scale * 0.5f;
    float logo_center = upper_bottom + visible_half;
    if (visible_art_height > 0.0f && available > 0.0f && (visible_half * 2.0f) <= available) {
        logo_center = (max_logo_top + upper_bottom) * 0.5f;
    }
    out.logo_scale = logo_scale;
    out.logo_center_y = logo_center;
    out.logo_top_y = logo_center + visible_half;
    out.logo_bottom_y = logo_center - visible_half;
}

[[nodiscard]] inline VerticalLayout compute_vertical_layout(VerticalLayoutInput in) noexcept {
    VerticalLayout out{};
    place_copyright_band(out, in);
    const float bottom_limit = quit_bottom_limit(in, out);
    const float max_logo_top = in.screen_half_height - kLogoTopMargin;

    float play_y = kStackCenterYOffset + in.stack_gap;
    constexpr float kMinPlayCenterY = -96.0f;

    for (int attempt = 0; attempt < 64; ++attempt) {
        const float quit_y = play_y - 2.0f * in.stack_gap;
        const float quit_bottom = quit_y - in.pill_height * 0.5f;
        const float play_top = play_y + in.pill_height * 0.5f;

        VerticalLayout candidate = out;
        place_logo_in_upper_band(candidate, in, play_top, max_logo_top);
        const bool quit_fits = quit_bottom >= bottom_limit;
        const bool logo_fits = in.logo_art_height <= 0.0f || candidate.logo_top_y <= max_logo_top + 1e-3f;
        const bool logo_clears_play = in.logo_art_height <= 0.0f || candidate.logo_bottom_y + 1e-3f >= play_top + kLogoGapAbovePlay;

        if (quit_fits && logo_fits && logo_clears_play) {
            candidate.play_center_y = play_y;
            candidate.settings_center_y = play_y - in.stack_gap;
            candidate.quit_center_y = quit_y;
            candidate.play_top_y = play_top;
            candidate.quit_bottom_y = quit_bottom;
            return candidate;
        }

        play_y -= 4.0f;
        if (play_y < kMinPlayCenterY) {
            break;
        }
    }

    // Best-effort fallback: lowest play_y tried with clamped scale.
    play_y = std::max(kMinPlayCenterY, kStackCenterYOffset + in.stack_gap - 4.0f * 63.0f);
    const float play_top = play_y + in.pill_height * 0.5f;
    place_logo_in_upper_band(out, in, play_top, max_logo_top);
    out.play_center_y = play_y;
    out.settings_center_y = play_y - in.stack_gap;
    out.quit_center_y = play_y - 2.0f * in.stack_gap;
    out.play_top_y = play_top;
    out.quit_bottom_y = out.quit_center_y - in.pill_height * 0.5f;
    return out;
}

}  // namespace galaxy::main_menu