// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/launch_args.h"
#include "galaxy/ui/preview_recorder.h"
#include "galaxy/ui/preview_recording_presence.h"
#include "galaxy/ui/setting_previews.h"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

namespace {
bool expect(const bool ok, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "preview_recording_presence_tests: %s\n", what);
    }
    return ok;
}
}  // namespace

int main() {
    namespace fs = std::filesystem;
    using galaxy::ui::preview_recorder::clip_final_dir;
    using galaxy::ui::preview_recorder::erase_published_variant;
    using galaxy::ui::preview_recorder::movement_clip_target;
    using galaxy::ui::preview_recorder::script_path;
    using galaxy::ui::preview_recording_presence::invalidate_all;
    using galaxy::ui::preview_recording_presence::invalidate_setting;
    using galaxy::ui::preview_recording_presence::variant_exists;

    bool ok = true;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const fs::path temp = fs::temp_directory_path() / ("galaxy_preview_recording_presence_" + std::to_string(stamp));
    std::error_code error;
    fs::remove_all(temp, error);
    fs::create_directories(temp, error);
    const fs::path prior_data = galaxy::g_launch_args.data;
    galaxy::g_launch_args.data = temp;
    invalidate_all();

    const auto& movement = &galaxy::ModernizedMovementSettings::quick_turnaround;
    const auto off_target = movement_clip_target("movement.quick_turnaround", false, movement);
    const auto on_target = movement_clip_target("movement.quick_turnaround", true, movement);

    ok &= expect(!variant_exists(off_target.setting_key, off_target.state), "missing off variant");
    ok &= expect(!variant_exists(on_target.setting_key, on_target.state), "missing on variant");

    const fs::path off_script = script_path(off_target.setting_key, off_target.state);
    fs::create_directories(off_script.parent_path(), error);
    {
        std::ofstream out(off_script);
        out << "{}";
    }
    invalidate_setting(off_target.setting_key);
    ok &= expect(variant_exists(off_target.setting_key, "off"), "off script detected");
    ok &= expect(!variant_exists(off_target.setting_key, "on"), "on still missing");

    const fs::path on_frames = clip_final_dir(on_target.setting_key, on_target.state);
    fs::create_directories(on_frames, error);
    {
        std::ofstream out(on_frames / "frame_001.png");
        out << "x";
    }
    invalidate_setting(on_target.setting_key);
    ok &= expect(!variant_exists(on_target.setting_key, "on"), "rendered frames alone do not tint");

    const fs::path on_script = script_path(on_target.setting_key, on_target.state);
    {
        std::ofstream out(on_script);
        out << "{}";
    }
    invalidate_setting(on_target.setting_key);
    ok &= expect(variant_exists(on_target.setting_key, "on"), "on input script detected");

    ok &= expect(erase_published_variant(off_target), "erase off script");
    invalidate_setting(off_target.setting_key);
    ok &= expect(!variant_exists(off_target.setting_key, "off"), "off cleared after erase");
    ok &= expect(variant_exists(on_target.setting_key, "on"), "on script untouched");

    ok &= expect(erase_published_variant(on_target), "erase on variant");
    invalidate_setting(on_target.setting_key);
    ok &= expect(!variant_exists(on_target.setting_key, "on"), "on cleared after erase");
    ok &= expect(!fs::exists(on_frames, error), "erase removes published frames too");

    galaxy::g_launch_args.data = prior_data;
    fs::remove_all(temp, error);

    std::fprintf(stderr, "%s\n",
                 ok ? "preview_recording_presence_tests: every case holds" : "preview_recording_presence_tests: FAILED");
    return ok ? 0 : 1;
}