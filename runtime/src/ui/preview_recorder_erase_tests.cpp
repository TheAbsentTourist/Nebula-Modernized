// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/launch_args.h"
#include "galaxy/ui/preview_recorder.h"
#include "galaxy/ui/setting_previews.h"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

namespace {
bool expect(const bool ok, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "preview_recorder_erase_tests: %s\n", what);
    }
    return ok;
}
}  // namespace

int main() {
    namespace fs = std::filesystem;
    using galaxy::ui::preview_recorder::ClipTarget;
    using galaxy::ui::preview_recorder::clip_final_dir;
    using galaxy::ui::preview_recorder::erase_published_variant;
    using galaxy::ui::preview_recorder::movement_clip_target;
    using galaxy::ui::preview_recorder::script_path;

    bool ok = true;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const fs::path temp = fs::temp_directory_path() / ("galaxy_preview_recorder_erase_" + std::to_string(stamp));
    std::error_code error;
    fs::remove_all(temp, error);
    fs::create_directories(temp, error);
    const std::string prior_data = galaxy::g_launch_args.data;
    galaxy::g_launch_args.data = temp.string();

    const auto& movement = &galaxy::ModernizedMovementSettings::quick_turnaround;
    const ClipTarget target = movement_clip_target("movement.quick_turnaround", true, movement);
    const fs::path script = script_path(target.setting_key, target.state);
    const fs::path frames = clip_final_dir(target.setting_key, target.state);
    fs::create_directories(script.parent_path(), error);
    fs::create_directories(frames, error);
    {
        std::ofstream out(script);
        out << "{}";
    }
    {
        std::ofstream out(frames / "frame_001.png");
        out << "x";
    }

    ok &= expect(fs::exists(script), "script exists before erase");
    ok &= expect(fs::exists(frames), "frames exist before erase");
    ok &= expect(erase_published_variant(target), "erase succeeds");
    ok &= expect(!fs::exists(script), "script removed");
    ok &= expect(!fs::exists(frames), "frames removed");

    const ClipTarget evil = movement_clip_target("..\\evil", true, movement);
    ok &= expect(!erase_published_variant(evil), "reject traversal key");

    galaxy::g_launch_args.data = prior_data;
    fs::remove_all(temp, error);

    std::fprintf(stderr, "%s\n",
                 ok ? "preview_recorder_erase_tests: every case holds" : "preview_recorder_erase_tests: FAILED");
    return ok ? 0 : 1;
}