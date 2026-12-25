// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <cstdint>

#include "galaxy/input/live_controls_engine.h"
#include "galaxy/input/keyboard_state.h"
#include "galaxy/main_menu.h"

namespace galaxy::input::title_start {

// Bit mask (galaxy::main_menu::kTitleChord*): updated on the game thread when live controls are sampled.
void note_chord(std::uint32_t chord) noexcept;
[[nodiscard]] std::uint32_t last_chord() noexcept;

void refresh_from_devices(bool use_keyboard, KeyboardMouseLevels keyboard_levels,
                          std::span<const galaxy::host::controls::LivePad> pads) noexcept;

}  // namespace galaxy::input::title_start