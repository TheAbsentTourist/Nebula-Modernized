// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/ui/settings_popup_choice.h"

#include <iostream>
#include <stdexcept>

namespace {
void check(bool ok, const char* label) {
    if (!ok) throw std::runtime_error(label);
}
}  // namespace

int main() {
    using galaxy::ui::SettingsPopupChoice;
    try {
        SettingsPopupChoice state;
        state.sync(42u, 3u, true);
        check(state.highlight && state.choice == 0u && state.status == 42u, "controller opens on the leftmost");
        check(state.move(1, 3u) && state.choice == 1u, "right moves along the row");
        check(state.move(-1, 3u) && state.choice == 0u, "left wraps to the leftmost");
        check(state.for_view(3u) == 0u, "view index follows the highlight");
        state.sync(42u, 3u, false);
        check(!state.highlight && state.for_view(3u) == 0u, "keyboard does not publish a highlight");
        state.sync(99u, 2u, true);
        check(state.choice == 0u && state.status == 99u, "a new question resets to the leftmost");
        std::cout << "settings popup choice: passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}