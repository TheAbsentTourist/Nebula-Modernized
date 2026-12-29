// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/preview_input_rec_run.h"
#include "galaxy/ui/preview_input_recorder_menu.h"
#include "galaxy/ui/preview_recorder.h"
#include "galaxy/virtual_keys.h"

#include <cstdio>

namespace galaxy::preview_input_rec::menu_test_stub {
void set_running(bool on) noexcept;
void set_status(int status) noexcept;
void reset_calls() noexcept;
void set_gameplay_input(bool on) noexcept;
unsigned begin_calls() noexcept;
unsigned stop_calls() noexcept;
unsigned abort_calls() noexcept;
}  // namespace galaxy::preview_input_rec::menu_test_stub

namespace {

bool expect(const bool value, const char* what) {
    if (!value) {
        std::fprintf(stderr, "preview_input_recorder_menu_tests: %s\n", what);
    }
    return value;
}

galaxy::ui::preview_recorder::ClipTarget g_last_target;
bool g_start_called = false;

bool mock_start(const galaxy::ui::preview_recorder::ClipTarget& target) {
    g_last_target = target;
    g_start_called = true;
    return true;
}

bool mock_reject(const galaxy::ui::preview_recorder::ClipTarget&) { return false; }

}  // namespace

int main() {
    bool ok = true;
    galaxy::ui::preview_recorder::ClipTarget target;
    target.setting_key = "movement.quick_turnaround";
    target.state = "on";

    g_start_called = false;
    galaxy::ui::preview_input_recorder_menu::set_start(nullptr);
    ok &= expect(!galaxy::ui::preview_input_recorder_menu::request_start(target), "null host hook fails");
    ok &= expect(!g_start_called, "null hook does not call start");

    galaxy::ui::preview_input_recorder_menu::set_start(mock_start);
    ok &= expect(galaxy::ui::preview_input_recorder_menu::request_start(target), "wired host hook starts");
    ok &= expect(g_start_called && g_last_target.setting_key == target.setting_key && g_last_target.state == "on",
                 "start receives clip target");

    galaxy::ui::preview_input_recorder_menu::set_start(mock_reject);
    ok &= expect(!galaxy::ui::preview_input_recorder_menu::request_start(target), "rejected start propagates");

    galaxy::ui::preview_input_recorder_menu::open();
    galaxy::preview_input_rec::menu_test_stub::set_running(true);
    galaxy::preview_input_rec::menu_test_stub::set_status(0);
    galaxy::preview_input_rec::menu_test_stub::reset_calls();
    ok &= expect(galaxy::ui::preview_input_recorder_menu::up(), "menu up while session runs");
    galaxy::render::NativeSettingsView hud{};
    ok &= expect(galaxy::ui::preview_input_recorder_menu::fill(hud), "fill overlay view");
    ok &= expect(hud.status == galaxy::render::NativeSettingsStatus::InputRecording, "input recording status");
    ok &= expect(hud.status_number == 0, "position phase number");
    ok &= expect(!hud.status_text.empty(), "position status_text for game question");
    galaxy::preview_input_rec::menu_test_stub::set_status(2);
    hud = {};
    ok &= expect(galaxy::ui::preview_input_recorder_menu::fill(hud), "fill capture pose");
    ok &= expect(hud.status_number == 2, "capture pose phase number");
    ok &= expect(!hud.status_text.empty(), "capture pose status_text");
    galaxy::preview_input_rec::menu_test_stub::set_status(0);
    ok &= expect(galaxy::ui::preview_input_recorder_menu::settings_action(galaxy::render::NativeSettingsInput::Apply),
                 "apply routed");
    ok &= expect(galaxy::preview_input_rec::menu_test_stub::begin_calls() == 1u, "apply begins record in position");
    ok &= expect(galaxy::ui::preview_input_recorder_menu::settings_action(galaxy::render::NativeSettingsInput::Close),
                 "close routed");
    ok &= expect(galaxy::preview_input_rec::menu_test_stub::abort_calls() == 1u, "close aborts run");

    galaxy::preview_input_rec::menu_test_stub::reset_calls();
    galaxy::preview_input_rec::menu_test_stub::set_status(1);
    ok &= expect(galaxy::ui::preview_input_recorder_menu::settings_action(galaxy::render::NativeSettingsInput::Apply),
                 "apply while recording");
    ok &= expect(galaxy::preview_input_rec::menu_test_stub::stop_calls() == 1u, "apply stops recording");
    ok &= expect(galaxy::ui::preview_input_recorder_menu::key(VK_F9, false), "F9 hotkey");
    ok &= expect(galaxy::preview_input_rec::menu_test_stub::stop_calls() == 2u, "F9 saves while recording");
    ok &= expect(!galaxy::ui::preview_input_recorder_menu::key(VK_ESCAPE, false),
                 "escape not consumed during gameplay (B spins)");
    ok &= expect(galaxy::preview_input_rec::menu_test_stub::abort_calls() == 0u, "no abort from escape during gameplay");
    galaxy::preview_input_rec::menu_test_stub::set_gameplay_input(false);
    ok &= expect(galaxy::ui::preview_input_recorder_menu::key(VK_ESCAPE, false), "escape cancels when not in gameplay");
    ok &= expect(galaxy::preview_input_rec::menu_test_stub::abort_calls() == 1u, "escape aborts pre-gameplay");

    galaxy::ui::preview_input_recorder_menu::close();
    galaxy::preview_input_rec::menu_test_stub::set_running(false);

    std::fprintf(stderr, "%s\n",
                 ok ? "preview_input_recorder_menu_tests: every case holds" : "preview_input_recorder_menu_tests: FAILED");
    return ok ? 0 : 1;
}