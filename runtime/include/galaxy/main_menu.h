// SPDX-License-Identifier: GPL-3.0-only
#pragma once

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

}  // namespace galaxy::main_menu