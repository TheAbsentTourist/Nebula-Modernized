// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace galaxy::main_menu {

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
inline constexpr float kLogoGapAbovePlay = 28.0f;
inline constexpr float kLogoTopMargin = 18.0f;
inline constexpr float kLogoPreferredScale = 0.82f;
inline constexpr float kStackPillGap = 8.0f;
inline constexpr float kQuitBottomMargin = 22.0f;
// Menu pill stack sits slightly below the canvas origin so the logo keeps the upper half.
inline constexpr float kStackCenterYOffset = -46.0f;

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
};

[[nodiscard]] inline float stack_gap_for_pill(float pill_height) noexcept {
    return pill_height + kStackPillGap;
}

[[nodiscard]] inline VerticalLayout compute_vertical_layout(VerticalLayoutInput in) noexcept {
    VerticalLayout out{};
    const float bottom_limit = -in.screen_half_height + kQuitBottomMargin;
    const float max_logo_top = in.screen_half_height - kLogoTopMargin;

    float play_y = kStackCenterYOffset + in.stack_gap;
    constexpr float kMinPlayCenterY = -96.0f;

    for (int attempt = 0; attempt < 64; ++attempt) {
        const float quit_y = play_y - 2.0f * in.stack_gap;
        const float quit_bottom = quit_y - in.pill_height * 0.5f;
        const float play_top = play_y + in.pill_height * 0.5f;

        float logo_scale = kLogoPreferredScale;
        if (in.logo_art_height > 0.0f) {
            const float available = max_logo_top - (play_top + kLogoGapAbovePlay);
            if (available > 0.0f) {
                const float max_scale = available / in.logo_art_height;
                logo_scale = std::min(logo_scale, max_scale);
            } else {
                logo_scale = 0.1f;
            }
        }

        const float logo_half = in.logo_art_height * logo_scale * 0.5f;
        const float logo_center = play_top + kLogoGapAbovePlay + logo_half;
        const float logo_top = logo_center + logo_half;
        const float logo_bottom = logo_center - logo_half;
        const bool quit_fits = quit_bottom >= bottom_limit;
        const bool logo_fits = in.logo_art_height <= 0.0f || logo_top <= max_logo_top + 1e-3f;

        if (quit_fits && logo_fits) {
            out.play_center_y = play_y;
            out.settings_center_y = play_y - in.stack_gap;
            out.quit_center_y = quit_y;
            out.logo_center_y = logo_center;
            out.logo_scale = logo_scale;
            out.play_top_y = play_top;
            out.logo_top_y = logo_top;
            out.logo_bottom_y = logo_bottom;
            out.quit_bottom_y = quit_bottom;
            return out;
        }

        play_y -= 4.0f;
        if (play_y < kMinPlayCenterY) {
            break;
        }
    }

    // Best-effort fallback: lowest play_y tried with clamped scale.
    play_y = std::max(kMinPlayCenterY, kStackCenterYOffset + in.stack_gap - 4.0f * 63.0f);
    const float play_top = play_y + in.pill_height * 0.5f;
    float logo_scale = kLogoPreferredScale;
    if (in.logo_art_height > 0.0f) {
        const float available = max_logo_top - (play_top + kLogoGapAbovePlay);
        if (available > 0.0f) {
            logo_scale = std::min(logo_scale, available / in.logo_art_height);
        }
    }
    const float logo_half = in.logo_art_height * logo_scale * 0.5f;
    out.play_center_y = play_y;
    out.settings_center_y = play_y - in.stack_gap;
    out.quit_center_y = play_y - 2.0f * in.stack_gap;
    out.logo_center_y = play_top + kLogoGapAbovePlay + logo_half;
    out.logo_scale = logo_scale;
    out.play_top_y = play_top;
    out.logo_top_y = out.logo_center_y + logo_half;
    out.logo_bottom_y = out.logo_center_y - logo_half;
    out.quit_bottom_y = out.quit_center_y - in.pill_height * 0.5f;
    return out;
}

}  // namespace galaxy::main_menu