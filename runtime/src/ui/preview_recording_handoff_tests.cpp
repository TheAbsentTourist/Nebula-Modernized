// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/preview_input_rec_run.h"
#include "galaxy/ui/preview_input_recorder_menu.h"
#include "galaxy/ui/settings_popup_choice.h"

#include <cstdio>

namespace galaxy::preview_input_rec::menu_test_stub {
void set_running(bool running) noexcept;
void set_status(int phase) noexcept;
}  // namespace galaxy::preview_input_rec::menu_test_stub

namespace {
bool expect(const bool ok, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "preview_recording_handoff_tests: %s\n", what);
    }
    return ok;
}

unsigned input_rec_popup_choices(int status_number) {
    return (status_number & 0xFFFF) <= 1 ? 2u : 0u;
}
}  // namespace

int main() {
    using galaxy::render::NativeSettingsStatus;
    using galaxy::render::NativeSettingsView;
    bool ok = true;

    galaxy::ui::preview_input_recorder_menu::set_start([](const galaxy::ui::preview_recorder::ClipTarget&) { return true; });
    galaxy::ui::preview_input_recorder_menu::open();
    galaxy::preview_input_rec::menu_test_stub::set_running(true);
    galaxy::preview_input_rec::menu_test_stub::set_status(0);

    NativeSettingsView input_view;
    input_view.open = true;
    input_view.rows.emplace_back();
    ok &= expect(galaxy::ui::preview_input_recorder_menu::fill(input_view), "input recording fill");
    ok &= expect(input_view.status == NativeSettingsStatus::InputRecording, "input recording status");
    ok &= expect(input_view.scene_live, "input recording scene_live");
    ok &= expect(!input_view.status_text.empty(), "input recording status line");
    ok &= expect(input_rec_popup_choices(input_view.status_number) == 2u, "position phase shows record/cancel");

    galaxy::ui::SettingsPopupChoice choice;
    choice.sync(static_cast<std::uint32_t>(NativeSettingsStatus::InputRecording), 2u, true);
    ok &= expect(choice.for_view(2u) == 0u, "default highlights record");

    galaxy::ui::preview_input_recorder_menu::close();
    galaxy::preview_input_rec::menu_test_stub::set_running(false);

    std::fprintf(stderr, "%s\n", ok ? "preview_recording_handoff_tests: every case holds"
                                    : "preview_recording_handoff_tests: FAILED");
    return ok ? 0 : 1;
}