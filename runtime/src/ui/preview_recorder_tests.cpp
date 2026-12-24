// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/preview_scene_pose.h"
#include "galaxy/ui/preview_recorder.h"

#include "galaxy/render/galaxy_select.h"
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
    const galaxy::ui::preview_recorder::SceneStart observatory = galaxy::ui::preview_recorder::default_record_scene();
    ok &= expect(observatory.stage_id == galaxy::render::kObservatoryId, "observatory stage id");
    ok &= expect(observatory.grand_stars && observatory.grand_count == galaxy::ui::preview_recorder::kRecordGrandStars,
                 "grand-star travel to observatory");
    ok &= expect(!galaxy::ui::preview_recorder::progress_line_has_title_prefix("1/10 · test (on)"), "progress line has no duplicate title");
    const std::vector<galaxy::ui::preview_recorder::ClipScript> suite = galaxy::ui::preview_recorder::default_clip_suite();
    ok &= expect(suite.size() == 14u, "seven movement toggles x on/off");
    const auto& first = suite.front();
    ok &= expect(first.target.setting_key == "movement.quick_turnaround", "first clip key");
    ok &= expect(first.target.movement_toggle == &galaxy::ModernizedMovementSettings::quick_turnaround, "movement ptr");
    for (const auto& clip : suite) {
        ok &= expect(!clip.keys.empty(), "default clip has input keyframes");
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

    galaxy::ui::preview_recorder::ClipScript scripted = z_clip;
    scripted.scene = observatory;
    scripted.mario.set = true;
    scripted.mario.x = 10.0f;
    scripted.mario.y = 20.0f;
    scripted.mario.z = 30.0f;
    scripted.mario.front_x = 0.0f;
    scripted.mario.front_y = 0.0f;
    scripted.mario.front_z = 1.0f;
    scripted.camera.set = true;
    scripted.camera.eye_x = 1.0f;
    scripted.camera.eye_y = 2.0f;
    scripted.camera.eye_z = 3.0f;
    scripted.camera.forward_x = 0.0f;
    scripted.camera.forward_y = -0.2f;
    scripted.camera.forward_z = 1.0f;
    scripted.camera.up_x = 0.0f;
    scripted.camera.up_y = 1.0f;
    scripted.camera.up_z = 0.0f;
    scripted.camera.has_orbit = true;
    scripted.camera.orbit_yaw = 15.0f;
    scripted.camera.orbit_pitch = -5.0f;
    scripted.keys = {{0u, static_cast<std::uint32_t>(NEBULA_EXT_BUTTON_A), 0.1f, 0.2f, true, 0.3f, -0.1f}};
    scripted.duration_frames = 96u;
    const std::string script_json = galaxy::ui::preview_recorder::write_script_json(scripted);
  const std::optional<galaxy::ui::preview_recorder::ClipScript> parsed =
        galaxy::ui::preview_recorder::read_script_json(script_json, scripted.target);
    ok &= expect(parsed.has_value(), "script json round-trip");
    if (parsed) {
        ok &= expect(parsed->scene.stage_id == observatory.stage_id, "script stage id");
        ok &= expect(parsed->mario.set && parsed->mario.x == 10.0f && parsed->mario.z == 30.0f, "script mario pose");
        ok &= expect(parsed->camera.set && parsed->camera.has_orbit && parsed->camera.orbit_yaw == 15.0f, "script camera pose");
        ok &= expect(parsed->keys.size() == 1u && parsed->keys.front().has_look, "script look keyframe");
        ok &= expect(parsed->duration_frames == 96u, "script duration");
    }
    ok &= expect(!galaxy::ui::preview_recorder::read_script_json("not json", scripted.target).has_value(), "malformed script rejected");
    const std::filesystem::path script_dir = temp_dir / "scripts" / "movement_quick_turnaround";
    std::filesystem::create_directories(script_dir, error);
    {
        std::ofstream bad(script_dir / "on.json");
        bad << "{\"schema_version\":1,\"keys\":[]}";
    }
    ok &= expect(!galaxy::ui::preview_recorder::load_script_file(script_dir / "on.json", scripted.target).has_value(),
                 "empty keys script rejected");
    const std::string stage_json =
        "{\"schema_version\":1,\"setting_key\":\"movement.quick_turnaround\",\"state\":\"on\",\"duration_frames\":60,"
        "\"stage\":\"AstroGalaxy\",\"scenario\":1,\"grand_stars\":false,\"grand_count\":6,"
        "\"keys\":[{\"f\":0,\"b\":0,\"sx\":0.0,\"sy\":1.0}]}";
    if (const std::optional<galaxy::ui::preview_recorder::ClipScript> stage_only =
            galaxy::ui::preview_recorder::read_script_json(stage_json, scripted.target)) {
        ok &= expect(!stage_only->scene.grand_stars, "grand_stars false honored");
    } else {
        ok &= expect(false, "grand_stars false script parses");
    }
    const std::string sparse_keys =
        "{\"schema_version\":1,\"setting_key\":\"k\",\"state\":\"on\",\"duration_frames\":10,\"stage\":\"AstroGalaxy\","
        "\"scenario\":1,\"grand_stars\":true,\"grand_count\":6,\"keys\":[{\"f\":0},{\"f\":5,\"lx\":1.0,\"ly\":-2.0}]}";
    if (const std::optional<galaxy::ui::preview_recorder::ClipScript> sparse =
            galaxy::ui::preview_recorder::read_script_json(sparse_keys, scripted.target)) {
        ok &= expect(sparse->keys.size() == 2u && sparse->keys[0].buttons == 0u && sparse->keys[0].stick_y == 0.0f, "sparse keyframe defaults");
        ok &= expect(sparse->keys[1].has_look && sparse->keys[1].look_x == 1.0f && sparse->keys[1].buttons == 0u,
                     "sparse look keyframe without stale fields");
    } else {
        ok &= expect(false, "sparse key script parses");
    }

    ok &= expect(galaxy::ui::preview_recorder::general_preview_row_label("movement.quick_turnaround") == "QUICK TURNAROUND",
                 "general row label for quick turnaround");
    ok &= expect(galaxy::ui::preview_recorder::general_preview_row_label("movement.unknown").empty(), "unknown key has no row");

    galaxy::preview_scene_pose::clear();
    galaxy::ui::preview_recorder::apply_scene_pose(scripted, galaxy::ui::preview_recorder::kScenePoseApplyMario);
    galaxy::preview_scene_pose::Pose queued{};
    ok &= expect(galaxy::preview_scene_pose::take_apply(queued), "mario-only pose queued");
    ok &= expect((queued.flags & galaxy::preview_scene_pose::kApplyMario) != 0u, "mario-only pose includes mario");
    ok &= expect((queued.flags & galaxy::preview_scene_pose::kApplyCamera) == 0u, "mario-only pose skips camera");
    galaxy::preview_scene_pose::clear();
    galaxy::ui::preview_recorder::apply_scene_pose(scripted);
    ok &= expect(galaxy::preview_scene_pose::take_apply(queued), "full pose queued");
    ok &= expect((queued.flags & galaxy::preview_scene_pose::kApplyCamera) != 0u, "full pose includes camera");

    std::filesystem::remove_all(temp_dir, error);
    std::fprintf(stderr, "%s\n", ok ? "preview_recorder_tests: every case holds" : "preview_recorder_tests: FAILED");
    return ok ? 0 : 1;
}