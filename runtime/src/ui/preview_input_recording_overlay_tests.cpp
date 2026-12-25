// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/native_settings_pad.h"
#include "galaxy/ui/preview_input_recorder_menu.h"
#include "galaxy/ui/settings_popup_choice.h"
#include "galaxy/virtual_keys.h"

#include <atomic>
#include <cstdio>
#include <functional>

namespace galaxy::preview_input_rec::menu_test_stub {
void set_running(bool running) noexcept;
void set_status(int phase) noexcept;
}  // namespace galaxy::preview_input_rec::menu_test_stub

namespace {
bool expect(const bool ok, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "preview_input_recording_overlay_tests: %s\n", what);
    }
    return ok;
}

// Mirrors native_settings.cpp input_recording_overlay_key popup routing for unit tests.
bool overlay_key(galaxy::ui::SettingsPopupChoice& choice, std::uintptr_t key, bool was_down, bool accept, bool controller_led,
                 bool gameplay_input, const std::function<void()>& primary, const std::function<void()>& cancel) {
    if (gameplay_input) {
        return false;
    }
    constexpr unsigned kChoices = 2u;
    choice.sync(static_cast<std::uint32_t>(42u), kChoices, controller_led);
    if (!was_down && (key == VK_LEFT || key == VK_RIGHT)) {
        choice.move(key == VK_LEFT ? -1 : 1, kChoices);
        return true;
    }
    if (was_down) {
        return true;
    }
    const unsigned highlighted = choice.for_view(kChoices);
    const bool choose_primary =
        key == VK_RETURN || key == VK_SPACE || (accept && (!choice.highlight || highlighted == 0u));
    const bool choose_cancel =
        key == VK_ESCAPE || key == VK_BACK || (accept && choice.highlight && highlighted == 1u);
    if (choose_primary) {
        primary();
        return true;
    }
    if (choose_cancel) {
        cancel();
        return true;
    }
    return false;
}
}  // namespace

int main() {
    using galaxy::ui::SettingsPopupChoice;
    bool ok = true;
    galaxy::ui::preview_input_recorder_menu::set_start([](const galaxy::ui::preview_recorder::ClipTarget&) { return true; });
    galaxy::ui::preview_input_recorder_menu::open();
    galaxy::preview_input_rec::menu_test_stub::set_running(true);
    galaxy::preview_input_rec::menu_test_stub::set_status(0);
    std::atomic<unsigned> primary{0u};
    std::atomic<unsigned> cancel{0u};
    SettingsPopupChoice choice;

    ok &= expect(overlay_key(choice, VK_RIGHT, false, false, true, false,
                             [&] { primary.fetch_add(1u, std::memory_order_relaxed); },
                             [&] { cancel.fetch_add(1u, std::memory_order_relaxed); }),
                 "right moves focus");
    ok &= expect(choice.for_view(2u) == 1u, "cancel highlighted after right");
    ok &= expect(overlay_key(choice, galaxy::input::settings_pad::kKeyAccept, false, true, true, false,
                             [&] { primary.fetch_add(1u, std::memory_order_relaxed); },
                             [&] { cancel.fetch_add(1u, std::memory_order_relaxed); }),
                 "accept chooses highlight");
    ok &= expect(cancel.load() == 1u && primary.load() == 0u, "accept on cancel runs cancel");

    ok &= expect(!overlay_key(choice, galaxy::input::settings_pad::kKeyAccept, false, true, true, true,
                               [&] { primary.fetch_add(1u, std::memory_order_relaxed); },
                               [&] { cancel.fetch_add(1u, std::memory_order_relaxed); }),
                 "gameplay leaves pad accept for Mario");

    choice.sync(42u, 2u, true);
    ok &= expect(overlay_key(choice, VK_RETURN, false, false, false, false,
                             [&] { primary.fetch_add(1u, std::memory_order_relaxed); },
                             [&] { cancel.fetch_add(1u, std::memory_order_relaxed); }),
                 "enter chooses primary when keyboard");
    ok &= expect(primary.load() == 1u, "enter runs primary");

    galaxy::ui::preview_input_recorder_menu::close();
    galaxy::preview_input_rec::menu_test_stub::set_running(false);

    std::fprintf(stderr, "%s\n", ok ? "preview_input_recording_overlay_tests: every case holds"
                                    : "preview_input_recording_overlay_tests: FAILED");
    return ok ? 0 : 1;
}