// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/preview_input_rec_run.h"

#include "galaxy/input_bindings.h"
#include "galaxy/launch_args.h"
#include "galaxy/platform_paths.h"
#include "galaxy/ui/preview_recorder.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

namespace {

bool expect(const bool value, const char* what) {
    if (!value) {
        std::fprintf(stderr, "preview_input_rec_run_tests: %s\n", what);
    }
    return value;
}

}  // namespace

int main() {
    bool ok = true;
    using galaxy::preview_input_rec::testing::Phase;

    // Keep the test off the real data folder: it writes scripts under <data>/previews/scripts.
    const std::filesystem::path test_data =
        std::filesystem::temp_directory_path() /
        ("nebula_preview_input_rec_run_tests_" + std::to_string(galaxy::current_process_id()));
    std::error_code setup_error;
    std::filesystem::remove_all(test_data, setup_error);
    std::filesystem::create_directories(test_data, setup_error);
    galaxy::g_launch_args.data = test_data;

    galaxy::preview_input_rec::Options options;
    options.target.setting_key = "movement.quick_turnaround";
    options.target.state = "on";
    options.target.toggle_value = true;
    options.target.movement_toggle = &galaxy::ModernizedMovementSettings::quick_turnaround;

    const std::filesystem::path script_path =
        galaxy::ui::preview_recorder::script_path(options.target.setting_key, options.target.state);

    ok &= expect(!galaxy::preview_input_rec::running(), "not running at start");
    ok &= expect(galaxy::preview_input_rec::start(options), "start session");
    ok &= expect(galaxy::preview_input_rec::running(), "running after start");
    ok &= expect(!galaxy::preview_input_rec::start(options), "second start rejected");

    galaxy::preview_input_rec::testing::testing_set_phase(Phase::Arrive);
    ok &= expect(!galaxy::preview_input_rec::gameplay_input_active(), "arrive phase holds gameplay input");
    galaxy::preview_input_rec::testing::testing_set_phase(Phase::Position);
    ok &= expect(galaxy::preview_input_rec::testing::current_phase() == Phase::Position, "position phase");
    ok &= expect(galaxy::preview_input_rec::gameplay_input_active(), "position phase allows gameplay input");
    ok &= expect(!galaxy::preview_input_rec::settings_overlay_holds_controls(),
                 "settings HUD visible must not block gameplay during positioning");
    ok &= expect(galaxy::preview_input_rec::overlay_status_number() == 0, "hud status position");
    {
        std::string line;
        ok &= expect(galaxy::preview_input_rec::live_status(line), "live status in position");
        ok &= expect(!line.empty(), "position status line non-empty for settings question");
    }
    ok &= expect(galaxy::preview_input_rec::overlay_can_begin_record(), "overlay can begin in position");
    ok &= expect(!galaxy::preview_input_rec::overlay_offers_save(), "overlay save only while recording");
    const std::uint32_t l3 = galaxy::input::pad::bit(galaxy::input::pad::kLeftStickBit);
    const std::uint32_t r3 = galaxy::input::pad::bit(galaxy::input::pad::kRightStickBit);
    std::uint32_t pad_l3_only[1] = {l3};
    galaxy::preview_input_rec::poll_recorder_hotkeys(pad_l3_only, 1u);
    ok &= expect(!galaxy::preview_input_rec::testing::testing_begin_record_asked(), "L3 alone (camera reset) does not begin record");
    std::uint32_t pad_none[1] = {0u};
    galaxy::preview_input_rec::poll_recorder_hotkeys(pad_none, 1u);
    std::uint32_t pad_press[1] = {l3 | r3};
    galaxy::preview_input_rec::poll_recorder_hotkeys(pad_press, 1u);
    std::uint32_t pad_hold[1] = {l3};
    galaxy::preview_input_rec::poll_recorder_hotkeys(pad_hold, 1u);
    ok &= expect(galaxy::preview_input_rec::testing::testing_begin_record_asked(), "L3+R3 asks to begin record");
    galaxy::preview_input_rec::request_begin_record();
    ok &= expect(galaxy::preview_input_rec::overlay_can_begin_record(), "still positioning until pose capture runs");
    galaxy::preview_input_rec::abort_run();
    ok &= expect(!galaxy::preview_input_rec::running(), "aborted before record");
    if (!script_path.empty()) {
        std::error_code error;
        ok &= expect(!std::filesystem::exists(script_path, error), "abort before save leaves no script");
    }

    ok &= expect(galaxy::preview_input_rec::start(options), "restart session");
    galaxy::preview_input_rec::testing::testing_set_phase(Phase::Record);
    ok &= expect(galaxy::preview_input_rec::overlay_status_number() == 1, "hud status recording");
    {
        std::string line;
        ok &= expect(galaxy::preview_input_rec::live_status(line), "live status while recording");
        ok &= expect(!line.empty(), "recording status line non-empty for settings question");
    }
    galaxy::preview_input_rec::poll_recorder_hotkeys(pad_none, 1u);
    galaxy::preview_input_rec::poll_recorder_hotkeys(pad_l3_only, 1u);
    ok &= expect(!galaxy::preview_input_rec::testing::testing_stop_requested(), "L3 alone does not request save");
    galaxy::preview_input_rec::poll_recorder_hotkeys(pad_press, 1u);
    galaxy::preview_input_rec::poll_recorder_hotkeys(pad_hold, 1u);
    ok &= expect(galaxy::preview_input_rec::testing::testing_stop_requested(), "L3+R3 requests save");
    galaxy::preview_input_rec::testing::testing_add_script_keyframe();
    if (!script_path.empty()) {
        std::error_code error;
        ok &= expect(std::filesystem::is_regular_file(script_path, error), "first input keyframe persists script");
        ok &= expect(galaxy::preview_input_rec::testing::testing_try_save_recording(), "final save input script");
        ok &= expect(std::filesystem::is_regular_file(script_path, error), "script json exists on disk");
        const std::filesystem::path clip_final =
            galaxy::ui::preview_recorder::clip_final_dir(options.target.setting_key, options.target.state);
        ok &= expect(clip_final.empty() || !std::filesystem::is_directory(clip_final, error),
                     "input-only save does not publish clip pngs");
    }
    galaxy::preview_input_rec::abort_run();
    ok &= expect(!galaxy::preview_input_rec::running(), "session ended after save");

    std::filesystem::remove_all(test_data, setup_error);
    std::fprintf(stderr, "%s\n", ok ? "preview_input_rec_run_tests: every case holds" : "preview_input_rec_run_tests: FAILED");
    return ok ? 0 : 1;
}
