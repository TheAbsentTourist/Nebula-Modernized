// SPDX-License-Identifier: GPL-3.0-only
// Menu pointer and click helpers shared by the host orbit input path (from NebulaOrbitModes.hpp, without game math).
#pragma once

#include <cstdint>

namespace orbit_input {

inline constexpr std::int32_t kStarPointerModeFileSelect = 5;
inline constexpr std::int32_t kStarPointerModeBlueStar = 20;
inline constexpr std::int32_t kStarPointerModeBlueStarReady = 21;

inline bool grabStarPointerMode(std::int32_t mode) noexcept {
    return mode == kStarPointerModeBlueStar || mode == kStarPointerModeBlueStarReady;
}

inline bool pointerMenuMode(std::int32_t mode) noexcept {
    if (mode < 0) {
        return false;
    }
    const std::uint32_t m = static_cast<std::uint32_t>(mode);
    if (m <= 9u) {
        return true;
    }
    if (m == 16u || m == 17u) {
        return true;
    }
    return false;
}

struct MenuClick {
    bool blocked = false;
};

inline MenuClick menuClickStart() noexcept {
    return MenuClick{};
}

inline MenuClick menuClickStep(const MenuClick& now, bool in_menu, bool left_down, bool entered) noexcept {
    MenuClick next = now;
    if (!in_menu) {
        next.blocked = false;
        return next;
    }
    if (entered && left_down) {
        next.blocked = true;
    }
    if (!left_down) {
        next.blocked = false;
    }
    return next;
}

inline bool menuSelect(const MenuClick& now, bool in_menu, bool left_down) noexcept {
    return in_menu && left_down && !now.blocked;
}

inline bool menuSelectPressed(const MenuClick& now, bool in_menu, bool left_pressed) noexcept {
    return in_menu && left_pressed && !now.blocked;
}

}  // namespace orbit_input