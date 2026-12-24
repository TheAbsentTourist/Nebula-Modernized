// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <cstdint>

namespace galaxy::ui {

// Controller highlight for a status-popup's row of choices (left-to-right). Keyboard and mouse leave highlight off.
struct SettingsPopupChoice {
    std::uint32_t status = 0u;
    unsigned choice = 0u;
    bool highlight = false;

    void sync(std::uint32_t new_status, unsigned choice_count, bool controller_led) noexcept;
    bool move(int delta, unsigned choice_count) noexcept;
    [[nodiscard]] unsigned for_view(unsigned choice_count) const noexcept;
};

}  // namespace galaxy::ui