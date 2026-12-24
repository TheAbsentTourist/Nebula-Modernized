// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/ui/preview_recorder.h"

#include "nebula_host_extension.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

bool expect(const bool value, const char* what) {
    if (!value) {
        std::fprintf(stderr, "preview_recorder_tests: %s\n", what);
    }
    return value;
}

bool write_temp_manifest(const std::filesystem::path& path, std::string_view status, unsigned schema, unsigned recorder) {
    std::ofstream out(path);
    if (!out) {
        return false;
    }
    out << "{\"schema_version\":" << schema << ",\"recorder_version\":" << recorder << ",\"status\":\"" << status
        << "\",\"recorded_at\":\"2026-01-01T00:00:00Z\"}";
    return static_cast<bool>(out);
}

}  // namespace

int main() {
    bool ok = true;
    ok &= expect(galaxy::ui::preview_recorder::kCaptureStepInterval == 4u, "15 fps capture interval");
    const std::vector<galaxy::ui::preview_recorder::ClipScript> suite = galaxy::ui::preview_recorder::default_clip_suite();
    ok &= expect(suite.size() == 10u, "five movement toggles x on/off");
    const auto& first = suite.front();
    ok &= expect(first.target.setting_key == "movement.quick_turnaround", "first clip key");
    ok &= expect(first.target.movement_toggle == &galaxy::ModernizedMovementSettings::quick_turnaround, "movement ptr");
    for (const auto& clip : suite) {
        for (const auto& key : clip.keys) {
            ok &= expect(key.frame < clip.duration_frames, "keyframe within clip");
        }
    }
    const galaxy::ui::preview_recorder::ClipScript z_clip = [&]() {
        for (const auto& clip : suite) {
            if (clip.target.setting_key == "movement.hip_drop_jump") {
                return clip;
            }
        }
        return suite.front();
    }();
    galaxy::host::controls::NativeInputScriptOverlay z_sample =
        galaxy::ui::preview_recorder::sample_script(z_clip, 44u);
    ok &= expect(z_sample.buttons.z, "sample_script sets Z for ground pound");
    const std::string json =
        galaxy::ui::preview_recorder::write_manifest_json(galaxy::ui::preview_recorder::ManifestStatus::Skipped, "2026-01-01T00:00:00Z");
    ok &= expect(json.find("\"status\":\"skipped\"") != std::string::npos, "manifest status");
    ok &= expect(galaxy::ui::preview_recorder::progress_line(0u, 10u, first.target).find("1/10") != std::string::npos, "progress");
    std::vector<std::uint8_t> rgba;
    std::vector<std::uint8_t> rgb = {255u, 0u, 0u, 0u, 255u, 0u, 0u, 0u, 255u, 0u, 0u, 255u};
    ok &= expect(galaxy::ui::preview_recorder::downscale_rgb_to_rgba(rgb.data(), 2u, 2u, rgba, 1u, 1u), "downscale");
    ok &= expect(rgba.size() == 4u && rgba[0] == 255u, "downscale red");

    const std::filesystem::path temp_dir = std::filesystem::temp_directory_path() / "galaxy_preview_recorder_tests";
    std::error_code error;
    std::filesystem::remove_all(temp_dir, error);
    std::filesystem::create_directories(temp_dir, error);
    const std::filesystem::path missing = temp_dir / "none.json";
    ok &= expect(galaxy::ui::preview_recorder::manifest_needs_recording(missing), "missing manifest needs recording");
    const std::filesystem::path complete = temp_dir / "complete.json";
    ok &= expect(write_temp_manifest(complete, "complete", galaxy::ui::preview_recorder::kRecorderSchemaVersion,
                                     galaxy::ui::preview_recorder::kRecorderVersion),
                 "write complete manifest");
    ok &= expect(!galaxy::ui::preview_recorder::manifest_needs_recording(complete), "complete manifest ok");
    const std::filesystem::path skipped = temp_dir / "skipped.json";
    ok &= expect(write_temp_manifest(skipped, "skipped", galaxy::ui::preview_recorder::kRecorderSchemaVersion,
                                     galaxy::ui::preview_recorder::kRecorderVersion),
                 "write skipped manifest");
    ok &= expect(!galaxy::ui::preview_recorder::manifest_needs_recording(skipped), "skipped manifest ok");
    const std::filesystem::path stale = temp_dir / "stale.json";
    ok &= expect(write_temp_manifest(stale, "complete", 0u, galaxy::ui::preview_recorder::kRecorderVersion), "write stale manifest");
    ok &= expect(galaxy::ui::preview_recorder::manifest_needs_recording(stale), "schema mismatch needs recording");
    const std::filesystem::path failed = temp_dir / "failed.json";
    ok &= expect(write_temp_manifest(failed, "failed", galaxy::ui::preview_recorder::kRecorderSchemaVersion,
                                     galaxy::ui::preview_recorder::kRecorderVersion),
                 "write failed manifest");
    ok &= expect(galaxy::ui::preview_recorder::manifest_needs_recording(failed), "failed needs recording");

    const std::filesystem::path ppm = temp_dir / "comment.ppm";
    {
        std::ofstream ppm_out(ppm, std::ios::binary);
        ppm_out << "P6\n# comment line\n2 2\n255\n";
        ppm_out.write("\xff\x00\x00\x00\xff\x00\x00\x00\xff\x00\x00\xff", 12);
    }
    unsigned w = 0u;
    unsigned h = 0u;
    std::vector<std::uint8_t> ppm_rgb;
    ok &= expect(galaxy::ui::preview_recorder::read_ppm_rgb_file(ppm, w, h, ppm_rgb), "ppm with header comment");
    ok &= expect(w == 2u && h == 2u && ppm_rgb.size() == 12u, "ppm dimensions");

    std::filesystem::remove_all(temp_dir, error);
    std::fprintf(stderr, "%s\n", ok ? "preview_recorder_tests: every case holds" : "preview_recorder_tests: FAILED");
    return ok ? 0 : 1;
}