// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/input/title_start_chord.h"

#include "galaxy/input_bindings.h"

#include <atomic>

#if defined(_WIN32)
#include <windows.h>
#else
constexpr std::uint8_t VK_SPACE = 0x20u;
#endif

namespace galaxy::input::title_start {

namespace {
std::atomic<std::uint32_t> g_chord{0u};
}  // namespace

void note_chord(const std::uint32_t chord) noexcept {
    g_chord.store(chord, std::memory_order_relaxed);
}

std::uint32_t last_chord() noexcept {
    return g_chord.load(std::memory_order_relaxed);
}

void refresh_from_devices(const bool use_keyboard, KeyboardMouseLevels keyboard_levels,
                          const std::span<const galaxy::host::controls::LivePad> pads) noexcept {
    std::uint32_t chord = 0u;
    if (use_keyboard && keyboard_levels.key(VK_SPACE)) {
        chord |= galaxy::main_menu::kTitleChordSpace;
    }
    for (const galaxy::host::controls::LivePad& live_pad : pads) {
        if (!live_pad.sample.connected) {
            continue;
        }
        const std::uint32_t buttons = live_pad.sample.buttons;
        if ((buttons & galaxy::input::pad::bit(galaxy::input::pad::kLeftShoulderBit)) != 0u) {
            chord |= galaxy::main_menu::kTitleChordL1;
        }
        if ((buttons & galaxy::input::pad::bit(galaxy::input::pad::kRightShoulderBit)) != 0u) {
            chord |= galaxy::main_menu::kTitleChordR1;
        }
    }
    note_chord(chord);
}

}  // namespace galaxy::input::title_start