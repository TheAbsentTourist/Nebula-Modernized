// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/ui/preview_input_recorder_menu.h"
#include "galaxy/ui/preview_recorder.h"

#include <cstdio>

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

    std::fprintf(stderr, "%s\n",
                 ok ? "preview_input_recorder_menu_tests: every case holds" : "preview_input_recorder_menu_tests: FAILED");
    return ok ? 0 : 1;
}