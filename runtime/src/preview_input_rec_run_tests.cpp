// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/preview_input_rec_run.h"

#include "galaxy/input_bindings.h"
#include "galaxy/ui/preview_recorder.h"

#include <cstdio>
#include <filesystem>
#include <fstream>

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

    galaxy::preview_input_rec::Options options;
    options.target.setting_key = "movement.quick_turnaround";
    options.target.state = "on";
    options.target.toggle_value = true;
    options.target.movement_toggle = &galaxy::ModernizedMovementSettings::quick_turnaround;

    ok &= expect(!galaxy::preview_input_rec::running(), "not running at start");
    ok &= expect(galaxy::preview_input_rec::start(options), "start session");
    ok &= expect(galaxy::preview_input_rec::running(), "running after start");
    ok &= expect(!galaxy::preview_input_rec::start(options), "second start rejected");

    galaxy::preview_input_rec::testing::testing_set_phase(Phase::Position);
    ok &= expect(galaxy::preview_input_rec::testing::current_phase() == Phase::Position, "position phase");
    ok &= expect(galaxy::preview_input_rec::overlay_status_number() == 0, "hud status position");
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
    ok &= expect(!galaxy::preview_input_rec::testing::testing_staging_has_files(), "cancel before record leaves staging empty");

    ok &= expect(galaxy::preview_input_rec::start(options), "restart session");
    galaxy::preview_input_rec::testing::testing_set_phase(Phase::Record);
    ok &= expect(galaxy::preview_input_rec::overlay_status_number() == 1, "hud status recording");
    galaxy::preview_input_rec::testing::testing_begin_clip_capture();
    galaxy::preview_input_rec::poll_recorder_hotkeys(pad_none, 1u);
    galaxy::preview_input_rec::poll_recorder_hotkeys(pad_l3_only, 1u);
    ok &= expect(!galaxy::preview_input_rec::testing::testing_stop_requested(), "L3 alone does not request save");
    galaxy::preview_input_rec::poll_recorder_hotkeys(pad_press, 1u);
    galaxy::preview_input_rec::poll_recorder_hotkeys(pad_hold, 1u);
    ok &= expect(galaxy::preview_input_rec::testing::testing_stop_requested(), "L3+R3 requests save");
    galaxy::preview_input_rec::testing::testing_add_script_keyframe();
    galaxy::preview_input_rec::testing::testing_set_captured_frames(2u);
    const std::filesystem::path staging =
        galaxy::ui::preview_recorder::clip_staging_dir(options.target.setting_key, options.target.state);
    if (!staging.empty()) {
        std::error_code error;
        std::filesystem::create_directories(staging, error);
        std::ofstream frame1(galaxy::ui::preview_recorder::frame_png_path(staging, 1u), std::ios::binary);
        frame1.put('x');
        frame1.close();
        std::ofstream frame2(galaxy::ui::preview_recorder::frame_png_path(staging, 2u), std::ios::binary);
        frame2.put('x');
        frame2.close();
        const std::filesystem::path other_final =
            galaxy::ui::preview_recorder::clip_final_dir("movement.hip_drop_jump", "off");
        if (!other_final.empty()) {
            std::filesystem::create_directories(other_final, error);
            std::ofstream keep(other_final / "frame_001.png");
            keep.put('k');
        }
        ok &= expect(galaxy::preview_input_rec::testing::testing_try_save_recording(), "save clip and script");
        ok &= expect(std::filesystem::is_directory(galaxy::ui::preview_recorder::clip_final_dir(options.target.setting_key,
                                                                                                options.target.state)),
                     "published clip directory exists");
        if (!other_final.empty()) {
            ok &= expect(std::filesystem::exists(other_final / "frame_001.png"), "other clip preserved on publish");
        }
        const std::filesystem::path manifest = galaxy::ui::preview_recorder::manifest_path();
        if (!manifest.empty()) {
            std::ifstream in(manifest);
            std::string text((std::istreambuf_iterator<char>(in)), {});
            ok &= expect(text.find("\"status\":\"complete\"") != std::string::npos, "manifest marked complete");
        }
    }
    galaxy::preview_input_rec::abort_run();
    ok &= expect(!galaxy::preview_input_rec::running(), "session ended after save");

    std::fprintf(stderr, "%s\n", ok ? "preview_input_rec_run_tests: every case holds" : "preview_input_rec_run_tests: FAILED");
    return ok ? 0 : 1;
}