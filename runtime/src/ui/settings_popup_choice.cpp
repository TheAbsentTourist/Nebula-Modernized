// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/ui/settings_popup_choice.h"

namespace galaxy::ui {

void SettingsPopupChoice::sync(const std::uint32_t new_status, const unsigned choice_count,
                               const bool controller_led) noexcept {
    if (choice_count == 0u) {
        status = 0u;
        choice = 0u;
        highlight = false;
        return;
    }
    if (new_status != status) {
        status = new_status;
        choice = 0u;
    }
    highlight = controller_led;
    if (choice >= choice_count) {
        choice = choice_count - 1u;
    }
}

bool SettingsPopupChoice::move(const int delta, const unsigned choice_count) noexcept {
    if (!highlight || choice_count == 0u) {
        return false;
    }
    if (delta < 0) {
        choice = choice == 0u ? choice_count - 1u : choice - 1u;
    } else if (delta > 0) {
        choice = (choice + 1u) % choice_count;
    } else {
        return false;
    }
    return true;
}

unsigned SettingsPopupChoice::for_view(const unsigned choice_count) const noexcept {
    if (!highlight || choice_count == 0u || choice >= choice_count) {
        return 0u;
    }
    return choice;
}

}  // namespace galaxy::ui