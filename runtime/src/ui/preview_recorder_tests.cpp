// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/ui/preview_recorder.h"

#include <cstdio>
#include <string>

namespace {

bool expect(const bool value, const char* what) {
    if (!value) {
        std::fprintf(stderr, "preview_recorder_tests: %s\n", what);
    }
    return value;
}

}  // namespace

int main() {
    bool ok = true;
    ok &= expect(galaxy::ui::preview_recorder::kCaptureStepInterval == 4u, "15 fps capture interval");
    ok &= expect(galaxy::ui::preview_recorder::default_clip_suite().size() == 10u, "five movement toggles x on/off");
    const auto& first = galaxy::ui::preview_recorder::default_clip_suite().front();
    ok &= expect(first.target.setting_key == "movement.quick_turnaround", "first clip key");
    ok &= expect(first.keys.size() >= 2u, "script has keyframes");
    const std::string json =
        galaxy::ui::preview_recorder::write_manifest_json(galaxy::ui::preview_recorder::ManifestStatus::Skipped, "2026-01-01T00:00:00Z");
    ok &= expect(json.find("\"status\":\"skipped\"") != std::string::npos, "manifest status");
    ok &= expect(galaxy::ui::preview_recorder::progress_line(0u, 10u, first.target).find("1/10") != std::string::npos, "progress");
    std::vector<std::uint8_t> rgba;
    std::vector<std::uint8_t> rgb = {255u, 0u, 0u, 0u, 255u, 0u, 0u, 0u, 255u, 0u, 0u, 255u};
    ok &= expect(galaxy::ui::preview_recorder::downscale_rgb_to_rgba(rgb.data(), 2u, 2u, rgba, 1u, 1u), "downscale");
    ok &= expect(rgba.size() == 4u && rgba[0] == 255u, "downscale red");
    std::fprintf(stderr, "%s\n", ok ? "preview_recorder_tests: every case holds" : "preview_recorder_tests: FAILED");
    return ok ? 0 : 1;
}