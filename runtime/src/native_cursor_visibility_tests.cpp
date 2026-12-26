// SPDX-FileCopyrightText: 2026 keepvaibin
// SPDX-License-Identifier: GPL-3.0-only

#include "galaxy/pointer_control.h"
#include "galaxy/render/cursor_visibility.h"

#include <cstdio>

namespace {

bool expect(const bool ok, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "native_cursor_visibility_tests: %s\n", what);
    }
    return ok;
}

}  // namespace

int main() {
    using galaxy::input::PointerSource;
    using galaxy::input::kStarPointerModeFileSelect;
    using galaxy::input::kStarPointerModeTitle;
    using galaxy::render::os_arrow_cursor_for_host_menu_input;

    bool ok = true;
    ok &= expect(galaxy::input::star_pointer_mode_suppresses_drawn_pointer(kStarPointerModeTitle),
                 "title mode suppresses the in-game menu pointer");
    ok &= expect(!galaxy::input::star_pointer_mode_suppresses_drawn_pointer(kStarPointerModeFileSelect),
                 "file select mode draws the in-game menu pointer");

    ok &= expect(os_arrow_cursor_for_host_menu_input(false, true, false, -1, PointerSource::None),
                 "host-drawn settings show the OS arrow");
    ok &= expect(os_arrow_cursor_for_host_menu_input(false, false, true, -1, PointerSource::Stick),
                 "launcher shows the OS arrow for controller-led navigation too");
    ok &= expect(!os_arrow_cursor_for_host_menu_input(true, true, false, -1, PointerSource::Mouse),
                 "unified pointer menus hide the OS arrow");
    ok &= expect(os_arrow_cursor_for_host_menu_input(false, false, false, kStarPointerModeTitle, PointerSource::Mouse),
                 "title mode shows the OS arrow for mouse");
    ok &= expect(!os_arrow_cursor_for_host_menu_input(false, false, false, kStarPointerModeTitle, PointerSource::Stick),
                 "title mode hides the OS arrow for controller-led navigation");
    ok &= expect(
        !os_arrow_cursor_for_host_menu_input(false, false, false, kStarPointerModeFileSelect, PointerSource::Mouse),
        "file select draws the in-game pointer instead of the OS arrow");

    if (ok) {
        std::fprintf(stderr, "native_cursor_visibility_tests: ok\n");
        return 0;
    }
    std::fprintf(stderr, "native_cursor_visibility_tests: FAILED\n");
    return 1;
}