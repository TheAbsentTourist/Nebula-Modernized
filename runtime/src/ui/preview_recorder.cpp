// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/ui/preview_recorder.h"

#include "galaxy/atomic_file.h"
#include "galaxy/platform_paths.h"
#include "galaxy/preview_scene_pose.h"
#include "galaxy/ui/setting_previews.h"
#include "nebula_host_extension.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <ctime>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <limits>
#include <iomanip>
#include <sstream>

namespace galaxy::ui::preview_recorder {
namespace {

bool parse_json_uint(const std::string& text, std::string_view key, unsigned& out) noexcept {
    const std::string needle = std::string("\"") + std::string(key) + "\":";
    const std::size_t at = text.find(needle);
    if (at == std::string::npos) {
        return false;
    }
    std::size_t i = at + needle.size();
    while (i < text.size() && std::isspace(static_cast<unsigned char>(text[i])) != 0) {
        ++i;
    }
    const char* begin = text.data() + i;
    const char* end = text.data() + text.size();
    const auto parsed = std::from_chars(begin, end, out);
    return parsed.ec == std::errc{};
}

bool parse_json_string(const std::string& text, std::string_view key, std::string& out) noexcept {
    const std::string needle = std::string("\"") + std::string(key) + "\":\"";
    const std::size_t at = text.find(needle);
    if (at == std::string::npos) {
        return false;
    }
    const std::size_t start = at + needle.size();
    const std::size_t end = text.find('"', start);
    if (end == std::string::npos) {
        return false;
    }
    out = text.substr(start, end - start);
    return true;
}

ManifestStatus status_from_name(std::string_view name) noexcept {
    if (name == "complete") return ManifestStatus::Complete;
    if (name == "skipped") return ManifestStatus::Skipped;
    if (name == "failed") return ManifestStatus::Failed;
    return ManifestStatus::Missing;
}

[[nodiscard]] std::string_view label_for_key(std::string_view setting_key) noexcept {
    if (setting_key == "movement.quick_turnaround") return "Quick turnaround";
    if (setting_key == "movement.hip_drop_jump") return "Ground-pound jump boost";
    if (setting_key == "movement.faster_hip_drop") return "Faster ground pound";
    if (setting_key == "movement.snappier_movement") return "Snappier movement";
    if (setting_key == "movement.spin_circle") return "Circle movement to spin";
    if (setting_key == "movement.coyote_time") return "Coyote time";
    if (setting_key == "movement.jump_buffer") return "Jump buffer";
    return setting_key;
}

bool read_ppm_dimension(std::istream& in, unsigned& value) noexcept {
    value = 0u;
    for (;;) {
        const int ch = in.peek();
        if (ch == std::char_traits<char>::eof()) {
            return false;
        }
        if (ch == '#') {
            in.ignore(static_cast<std::streamsize>(std::numeric_limits<std::streamsize>::max()), '\n');
            continue;
        }
        if (std::isspace(static_cast<unsigned char>(ch)) != 0) {
            in.get();
            continue;
        }
        break;
    }
    in >> value;
    return in.good() && value > 0u;
}

constexpr unsigned kPpmDimensionCap = 16384u;

std::string escape_json_string(std::string_view text) {
    std::string out;
    out.reserve(text.size() + 8u);
    for (const char ch : text) {
        switch (ch) {
        case '\\':
            out += "\\\\";
            break;
        case '"':
            out += "\\\"";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\r':
            out += "\\r";
            break;
        case '\t':
            out += "\\t";
            break;
        default:
            out += ch;
            break;
        }
    }
    return out;
}

void append_json_float(std::ostringstream& out, const float value) {
    out << std::setprecision(9) << value;
}

bool parse_json_bool(const std::string_view json, std::string_view key, bool& out) noexcept {
    const std::string needle_true = std::string("\"") + std::string(key) + "\":true";
    const std::string needle_false = std::string("\"") + std::string(key) + "\":false";
    if (json.find(needle_true) != std::string_view::npos) {
        out = true;
        return true;
    }
    if (json.find(needle_false) != std::string_view::npos) {
        out = false;
        return true;
    }
    return false;
}

}  // namespace

ClipTarget movement_clip_target(const std::string_view setting_key, const bool state_on,
                                bool ModernizedMovementSettings::*movement_toggle) noexcept {
    ClipTarget target;
    target.setting_key = std::string(setting_key);
    target.state = state_on ? "on" : "off";
    target.toggle_value = state_on;
    target.movement_toggle = movement_toggle;
    return target;
}

std::filesystem::path manifest_path() {
    const std::filesystem::path root = previews_folder();
    if (root.empty()) {
        return {};
    }
    return root / "manifest.json";
}

std::filesystem::path staging_root() {
    const std::filesystem::path root = previews_folder();
    if (root.empty()) {
        return {};
    }
    return root / ".staging";
}

ManifestInfo read_manifest_info(const std::filesystem::path& path) noexcept {
    ManifestInfo info;
    const std::filesystem::path file = path.empty() ? manifest_path() : path;
    if (file.empty()) {
        return info;
    }
    std::error_code error;
    if (!std::filesystem::is_regular_file(file, error)) {
        return info;
    }
    std::ifstream in(file);
    if (!in) {
        return info;
    }
    std::string text((std::istreambuf_iterator<char>(in)), {});
    unsigned schema = 0u;
    unsigned recorder = 0u;
    if (!parse_json_uint(text, "schema_version", schema) || !parse_json_uint(text, "recorder_version", recorder)) {
        info.status = ManifestStatus::Missing;
        return info;
    }
    info.schema_version = schema;
    info.recorder_version = recorder;
    std::string status_name;
    if (!parse_json_string(text, "status", status_name)) {
        info.status = ManifestStatus::Missing;
        return info;
    }
    info.status = status_from_name(status_name);
    return info;
}

bool manifest_needs_recording(const std::filesystem::path& path) noexcept {
    const ManifestInfo info = read_manifest_info(path);
    if (info.status != ManifestStatus::Complete && info.status != ManifestStatus::Skipped) {
        return true;
    }
    return info.schema_version != kRecorderSchemaVersion || info.recorder_version != kRecorderVersion;
}

std::string manifest_status_name(const ManifestStatus status) noexcept {
    switch (status) {
    case ManifestStatus::Complete:
        return "complete";
    case ManifestStatus::Skipped:
        return "skipped";
    case ManifestStatus::Failed:
        return "failed";
    default:
        return "missing";
    }
}

std::string write_manifest_json(const ManifestStatus status, const std::string_view iso8601_utc) noexcept {
    std::ostringstream out;
    out << "{\"schema_version\":" << kRecorderSchemaVersion << ",\"recorder_version\":" << kRecorderVersion
        << ",\"status\":\"" << manifest_status_name(status) << "\",\"recorded_at\":\"" << iso8601_utc << "\"}";
    return out.str();
}

SceneStart default_record_scene() noexcept {
    SceneStart scene;
    scene.stage_id = kRecordStageId;
    scene.scenario = kRecordStageScenario;
    scene.grand_stars = true;
    scene.grand_count = kRecordGrandStars;
    return scene;
}

std::filesystem::path scripts_root() {
    const std::filesystem::path root = previews_folder();
    if (root.empty()) {
        return {};
    }
    return root / "scripts";
}

std::filesystem::path script_path(const std::string_view setting_key, const std::string_view state) {
    const std::filesystem::path root = scripts_root();
    if (root.empty()) {
        return {};
    }
    const std::string key = sanitize_preview_key(setting_key);
    const std::string slug = sanitize_preview_state(state);
    if (key.empty() || slug.empty()) {
        return {};
    }
    return root / key / (slug + ".json");
}

bool input_script_exists(const std::string_view setting_key, const std::string_view state) noexcept {
    const std::filesystem::path script = script_path(setting_key, state);
    if (script.empty()) {
        return false;
    }
    std::error_code error;
    return std::filesystem::is_regular_file(script, error);
}

std::vector<ClipScript> build_suite() noexcept {
    std::vector<ClipScript> clips;
    const std::uint32_t dur = kFramesPerClip * kCaptureStepInterval;
    const SceneStart scene = default_record_scene();

    auto add_pair = [&](std::string_view key, bool ModernizedMovementSettings::*field, const std::vector<InputKeyframe>& keys) {
        for (const bool on : {false, true}) {
            ClipScript s;
            s.target.setting_key = std::string(key);
            s.target.state = on ? "on" : "off";
            s.target.toggle_value = on;
            s.target.movement_toggle = field;
            s.scene = scene;
            s.keys = keys;
            s.duration_frames = dur;
            clips.push_back(std::move(s));
        }
    };

    add_pair("movement.quick_turnaround", &ModernizedMovementSettings::quick_turnaround,
             {{0u, 0u, 0.0f, 0.75f}, {36u, 0u, 0.0f, 0.75f}, {60u, 0u, 0.0f, -0.75f}});
    add_pair("movement.hip_drop_jump", &ModernizedMovementSettings::hip_drop_jump,
             {{0u, 0u, 0.0f, 0.65f},
              {20u, static_cast<std::uint32_t>(NEBULA_EXT_BUTTON_A), 0.0f, 0.65f},
              {44u, static_cast<std::uint32_t>(NEBULA_EXT_BUTTON_Z), 0.0f, 0.0f},
              {68u, static_cast<std::uint32_t>(NEBULA_EXT_BUTTON_A), 0.0f, 0.65f}});
    add_pair("movement.faster_hip_drop", &ModernizedMovementSettings::faster_hip_drop,
             {{0u, 0u, 0.0f, 0.65f},
              {20u, static_cast<std::uint32_t>(NEBULA_EXT_BUTTON_A), 0.0f, 0.65f},
              {44u, static_cast<std::uint32_t>(NEBULA_EXT_BUTTON_Z), 0.0f, 0.0f}});
    add_pair("movement.snappier_movement", &ModernizedMovementSettings::snappier_movement,
             {{0u, 0u, 0.75f, 0.0f},
              {24u, 0u, -0.75f, 0.0f},
              {48u, 0u, 0.0f, 0.75f},
              {72u, 0u, 0.0f, -0.75f}});
    add_pair("movement.spin_circle", &ModernizedMovementSettings::spin_circle,
             {{0u, 0u, 0.0f, 0.75f},
              {10u, 0u, 0.55f, 0.55f},
              {20u, 0u, 0.75f, 0.0f},
              {30u, 0u, 0.55f, -0.55f},
              {40u, 0u, 0.0f, -0.75f},
              {50u, 0u, -0.55f, -0.55f},
              {60u, 0u, -0.75f, 0.0f},
              {70u, 0u, -0.55f, 0.55f},
              {80u, 0u, 0.0f, 0.75f}});
    add_pair("movement.coyote_time", &ModernizedMovementSettings::coyote_time,
             {{0u, 0u, 0.0f, 0.75f}, {28u, 0u, 0.0f, 0.75f}, {48u, static_cast<std::uint32_t>(NEBULA_EXT_BUTTON_A), 0.0f, 0.75f}});
    add_pair("movement.jump_buffer", &ModernizedMovementSettings::jump_buffer,
             {{0u, static_cast<std::uint32_t>(NEBULA_EXT_BUTTON_A), 0.0f, 0.65f},
              {8u, 0u, 0.0f, 0.65f},
              {36u, 0u, 0.0f, 0.65f}});
    return clips;
}

std::vector<ClipScript> default_clip_suite() noexcept { return build_suite(); }

std::vector<ClipScript> load_clip_suite() noexcept {
    std::vector<ClipScript> clips = default_clip_suite();
    for (ClipScript& clip : clips) {
        const std::filesystem::path path = script_path(clip.target.setting_key, clip.target.state);
        if (path.empty()) {
            continue;
        }
        if (std::optional<ClipScript> loaded = load_script_file(path, clip.target)) {
            clip = std::move(*loaded);
        }
    }
    return clips;
}

std::filesystem::path clip_staging_dir(const std::string_view setting_key, const std::string_view state) {
    const std::filesystem::path root = staging_root();
    if (root.empty()) {
        return {};
    }
    const std::string key = sanitize_preview_key(setting_key);
    const std::string slug = sanitize_preview_state(state);
    if (key.empty() || slug.empty()) {
        return {};
    }
    return root / key / slug;
}

std::filesystem::path clip_final_dir(const std::string_view setting_key, const std::string_view state) {
    return preview_dir(setting_key, state);
}

std::filesystem::path frame_png_path(const std::filesystem::path& clip_dir, const unsigned index_1_based) {
    char name[32]{};
    std::snprintf(name, sizeof(name), "frame_%03u.png", index_1_based);
    return clip_dir / name;
}

std::string clip_label(const ClipTarget& target) {
    std::string label(label_for_key(target.setting_key));
    label += " (";
    label += target.state;
    label += ')';
    return label;
}

std::string general_preview_row_label(const std::string_view setting_key) noexcept {
    if (setting_key == "movement.quick_turnaround") return "QUICK TURNAROUND";
    if (setting_key == "movement.hip_drop_jump") return "GROUND-POUND JUMP";
    if (setting_key == "movement.faster_hip_drop") return "FASTER GROUND POUND";
    if (setting_key == "movement.snappier_movement") return "SNAPPIER MOVEMENT";
    if (setting_key == "movement.spin_circle") return "CIRCLE TO SPIN";
    if (setting_key == "movement.coyote_time") return "COYOTE TIME";
    if (setting_key == "movement.jump_buffer") return "JUMP BUFFER";
    return {};
}

std::string progress_line(const std::size_t clip_index, const std::size_t clip_count, const ClipTarget& target) {
    char line[96]{};
    std::snprintf(line, sizeof(line), "%zu/%zu · %s", clip_index + 1u, clip_count, clip_label(target).c_str());
    return line;
}

bool progress_line_has_title_prefix(const std::string_view line) noexcept {
    return line.find("Recording previews") != std::string_view::npos;
}

void apply_movement_toggle(RuntimeSettings& settings, const ClipTarget& target) noexcept {
    if (target.movement_toggle != nullptr) {
        settings.modernized_movement.*(target.movement_toggle) = target.toggle_value;
    }
}

void apply_scene_pose(const ClipScript& script, const std::uint32_t apply_mask) noexcept {
    const bool want_mario = (apply_mask & kScenePoseApplyMario) != 0u && script.mario.set;
    const bool want_camera = (apply_mask & kScenePoseApplyCamera) != 0u && script.camera.set;
    if (!want_mario && !want_camera) {
        return;
    }
    galaxy::preview_scene_pose::Pose pose{};
    if (want_mario) {
        pose.flags |= galaxy::preview_scene_pose::kApplyMario;
        pose.mario_x = script.mario.x;
        pose.mario_y = script.mario.y;
        pose.mario_z = script.mario.z;
        pose.mario_front_x = script.mario.front_x;
        pose.mario_front_y = script.mario.front_y;
        pose.mario_front_z = script.mario.front_z;
    }
    if (want_camera) {
        pose.flags |= galaxy::preview_scene_pose::kApplyCamera;
        pose.cam_eye_x = script.camera.eye_x;
        pose.cam_eye_y = script.camera.eye_y;
        pose.cam_eye_z = script.camera.eye_z;
        pose.cam_forward_x = script.camera.forward_x;
        pose.cam_forward_y = script.camera.forward_y;
        pose.cam_forward_z = script.camera.forward_z;
        pose.cam_up_x = script.camera.up_x;
        pose.cam_up_y = script.camera.up_y;
        pose.cam_up_z = script.camera.up_z;
        if (script.camera.has_orbit) {
            pose.flags |= galaxy::preview_scene_pose::kHasOrbit;
            pose.orbit_yaw = script.camera.orbit_yaw;
            pose.orbit_pitch = script.camera.orbit_pitch;
        }
    }
    galaxy::preview_scene_pose::request_apply(pose);
}

void request_capture_scene_pose() noexcept { galaxy::preview_scene_pose::request_read(); }

bool poll_capture_scene_pose(ClipScript& script) noexcept {
    galaxy::preview_scene_pose::Pose pose;
    if (!galaxy::preview_scene_pose::take_read_result(pose)) {
        return false;
    }
    script.mario.set = true;
    script.mario.x = pose.mario_x;
    script.mario.y = pose.mario_y;
    script.mario.z = pose.mario_z;
    script.mario.front_x = pose.mario_front_x;
    script.mario.front_y = pose.mario_front_y;
    script.mario.front_z = pose.mario_front_z;
    script.camera.set = true;
    script.camera.eye_x = pose.cam_eye_x;
    script.camera.eye_y = pose.cam_eye_y;
    script.camera.eye_z = pose.cam_eye_z;
    script.camera.forward_x = pose.cam_forward_x;
    script.camera.forward_y = pose.cam_forward_y;
    script.camera.forward_z = pose.cam_forward_z;
    script.camera.up_x = pose.cam_up_x;
    script.camera.up_y = pose.cam_up_y;
    script.camera.up_z = pose.cam_up_z;
    script.camera.has_orbit = (pose.flags & galaxy::preview_scene_pose::kHasOrbit) != 0u;
    script.camera.orbit_yaw = pose.orbit_yaw;
    script.camera.orbit_pitch = pose.orbit_pitch;
    return true;
}

void request_release_preview_camera() noexcept { galaxy::preview_scene_pose::request_release_camera(); }

std::string write_script_json(const ClipScript& script) noexcept {
    std::ostringstream out;
    out << std::fixed;
    out << "{\"schema_version\":" << kScriptSchemaVersion << ",\"setting_key\":\""
        << escape_json_string(script.target.setting_key) << "\",\"state\":\"" << escape_json_string(script.target.state)
        << "\",\"duration_frames\":" << script.duration_frames << ",\"stage\":\"" << escape_json_string(script.scene.stage_id)
        << "\",\"scenario\":" << script.scene.scenario << ",\"grand_stars\":" << (script.scene.grand_stars ? "true" : "false")
        << ",\"grand_count\":" << script.scene.grand_count;
    if (script.mario.set) {
        out << ",\"mario\":{\"x\":";
        append_json_float(out, script.mario.x);
        out << ",\"y\":";
        append_json_float(out, script.mario.y);
        out << ",\"z\":";
        append_json_float(out, script.mario.z);
        out << ",\"front_x\":";
        append_json_float(out, script.mario.front_x);
        out << ",\"front_y\":";
        append_json_float(out, script.mario.front_y);
        out << ",\"front_z\":";
        append_json_float(out, script.mario.front_z);
        out << '}';
    }
    if (script.camera.set) {
        out << ",\"camera\":{\"eye_x\":";
        append_json_float(out, script.camera.eye_x);
        out << ",\"eye_y\":";
        append_json_float(out, script.camera.eye_y);
        out << ",\"eye_z\":";
        append_json_float(out, script.camera.eye_z);
        out << ",\"forward_x\":";
        append_json_float(out, script.camera.forward_x);
        out << ",\"forward_y\":";
        append_json_float(out, script.camera.forward_y);
        out << ",\"forward_z\":";
        append_json_float(out, script.camera.forward_z);
        out << ",\"up_x\":";
        append_json_float(out, script.camera.up_x);
        out << ",\"up_y\":";
        append_json_float(out, script.camera.up_y);
        out << ",\"up_z\":";
        append_json_float(out, script.camera.up_z);
        if (script.camera.has_orbit) {
            out << ",\"orbit_yaw\":";
            append_json_float(out, script.camera.orbit_yaw);
            out << ",\"orbit_pitch\":";
            append_json_float(out, script.camera.orbit_pitch);
        }
        out << '}';
    }
    out << ",\"keys\":[";
    for (std::size_t i = 0u; i < script.keys.size(); ++i) {
        const InputKeyframe& key = script.keys[i];
        if (i != 0u) {
            out << ',';
        }
        out << "{\"f\":" << key.frame << ",\"b\":" << key.buttons << ",\"sx\":";
        append_json_float(out, key.stick_x);
        out << ",\"sy\":";
        append_json_float(out, key.stick_y);
        if (key.has_look) {
            out << ",\"lx\":";
            append_json_float(out, key.look_x);
            out << ",\"ly\":";
            append_json_float(out, key.look_y);
        }
        out << '}';
    }
    out << "]}";
    return out.str();
}

std::optional<ClipScript> read_script_json(const std::string_view json, const ClipTarget& target) noexcept {
    unsigned schema = 0u;
    if (!parse_json_uint(std::string(json), "schema_version", schema) || schema != kScriptSchemaVersion) {
        return std::nullopt;
    }
    ClipScript script;
    script.target = target;
    script.scene = default_record_scene();
    std::string stage;
    if (parse_json_string(std::string(json), "stage", stage) && !stage.empty()) {
        script.scene.stage_id = stage;
    }
    parse_json_uint(std::string(json), "scenario", script.scene.scenario);
    bool grand_stars = script.scene.grand_stars;
    if (parse_json_bool(json, "grand_stars", grand_stars)) {
        script.scene.grand_stars = grand_stars;
    }
    unsigned grand = 0u;
    if (parse_json_uint(std::string(json), "grand_count", grand) && grand > 0u) {
        script.scene.grand_count = grand;
    }
    parse_json_uint(std::string(json), "duration_frames", script.duration_frames);
    const auto parse_float_after = [&](const std::size_t block_at, std::string_view key, float& out) {
        if (block_at == std::string_view::npos) {
            return;
        }
        const std::string needle = std::string("\"") + std::string(key) + "\":";
        const std::size_t at = json.find(needle, block_at);
        const std::size_t block_end = json.find('}', block_at);
        if (at == std::string_view::npos || (block_end != std::string_view::npos && at > block_end)) {
            return;
        }
        out = std::strtof(json.data() + at + needle.size(), nullptr);
    };
    const std::size_t mario_at = json.find("\"mario\":");
    if (mario_at != std::string_view::npos) {
        script.mario.set = true;
        parse_float_after(mario_at, "x", script.mario.x);
        parse_float_after(mario_at, "y", script.mario.y);
        parse_float_after(mario_at, "z", script.mario.z);
        parse_float_after(mario_at, "front_x", script.mario.front_x);
        parse_float_after(mario_at, "front_y", script.mario.front_y);
        parse_float_after(mario_at, "front_z", script.mario.front_z);
    }
    const std::size_t camera_at = json.find("\"camera\":");
    if (camera_at != std::string_view::npos) {
        script.camera.set = true;
        parse_float_after(camera_at, "eye_x", script.camera.eye_x);
        parse_float_after(camera_at, "eye_y", script.camera.eye_y);
        parse_float_after(camera_at, "eye_z", script.camera.eye_z);
        parse_float_after(camera_at, "forward_x", script.camera.forward_x);
        parse_float_after(camera_at, "forward_y", script.camera.forward_y);
        parse_float_after(camera_at, "forward_z", script.camera.forward_z);
        parse_float_after(camera_at, "up_x", script.camera.up_x);
        parse_float_after(camera_at, "up_y", script.camera.up_y);
        parse_float_after(camera_at, "up_z", script.camera.up_z);
        parse_float_after(camera_at, "orbit_yaw", script.camera.orbit_yaw);
        parse_float_after(camera_at, "orbit_pitch", script.camera.orbit_pitch);
        if (json.find("\"orbit_yaw\":", camera_at) != std::string_view::npos &&
            json.find("\"orbit_yaw\":", camera_at) < json.find('}', camera_at)) {
            script.camera.has_orbit = true;
        }
    }
    const std::size_t keys_at = json.find("\"keys\":");
    if (keys_at != std::string_view::npos) {
        std::size_t i = keys_at;
        while ((i = json.find("\"f\":", i)) != std::string_view::npos) {
            const std::size_t key_end = json.find('}', i);
            if (key_end == std::string_view::npos) {
                break;
            }
            InputKeyframe key{};
            key.frame = static_cast<std::uint32_t>(std::strtoul(json.data() + i + 4u, nullptr, 10));
            const std::size_t b = json.find("\"b\":", i);
            const std::size_t sx = json.find("\"sx\":", i);
            const std::size_t sy = json.find("\"sy\":", i);
            if (b != std::string_view::npos && b < key_end) {
                key.buttons = static_cast<std::uint32_t>(std::strtoul(json.data() + b + 4u, nullptr, 10));
            }
            if (sx != std::string_view::npos && sx < key_end) {
                key.stick_x = std::strtof(json.data() + sx + 5u, nullptr);
            }
            if (sy != std::string_view::npos && sy < key_end) {
                key.stick_y = std::strtof(json.data() + sy + 5u, nullptr);
            }
            const std::size_t lx = json.find("\"lx\":", i);
            if (lx != std::string_view::npos && lx < key_end) {
                key.has_look = true;
                key.look_x = std::strtof(json.data() + lx + 5u, nullptr);
                const std::size_t ly = json.find("\"ly\":", i);
                if (ly != std::string_view::npos && ly < key_end) {
                    key.look_y = std::strtof(json.data() + ly + 5u, nullptr);
                }
            }
            script.keys.push_back(key);
            i = key_end + 1u;
        }
    }
    if (script.duration_frames == 0u || script.keys.empty()) {
        return std::nullopt;
    }
    return script;
}

std::optional<ClipScript> load_script_file(const std::filesystem::path& path, const ClipTarget& target) noexcept {
    if (path.empty()) {
        return std::nullopt;
    }
    std::error_code error;
    if (!std::filesystem::is_regular_file(path, error)) {
        return std::nullopt;
    }
    std::ifstream in(path);
    if (!in) {
        return std::nullopt;
    }
    const std::string text((std::istreambuf_iterator<char>(in)), {});
    return read_script_json(text, target);
}

galaxy::host::controls::NativeInputScriptOverlay sample_script(const ClipScript& clip, const std::uint64_t frame) noexcept {
    galaxy::host::controls::NativeInputScriptOverlay out;
    if (clip.keys.empty()) {
        return out;
    }
    InputKeyframe held = clip.keys.front();
    for (const InputKeyframe& key : clip.keys) {
        if (key.frame <= frame) {
            held = key;
        } else {
            break;
        }
    }
    out.has_stick = true;
    out.stick_x = held.stick_x;
    out.stick_y = held.stick_y;
    const std::uint32_t b = held.buttons;
    out.buttons.a = (b & NEBULA_EXT_BUTTON_A) != 0u;
    out.buttons.b = (b & NEBULA_EXT_BUTTON_B) != 0u;
    out.buttons.up = (b & NEBULA_EXT_BUTTON_UP) != 0u;
    out.buttons.down = (b & NEBULA_EXT_BUTTON_DOWN) != 0u;
    out.buttons.left = (b & NEBULA_EXT_BUTTON_LEFT) != 0u;
    out.buttons.right = (b & NEBULA_EXT_BUTTON_RIGHT) != 0u;
    out.buttons.c = (b & NEBULA_EXT_BUTTON_C) != 0u;
    out.buttons.z = (b & NEBULA_EXT_BUTTON_Z) != 0u;
    if (held.has_look) {
        out.has_look = true;
        out.look_x = held.look_x;
        out.look_y = held.look_y;
    }
    return out;
}

bool downscale_rgb_to_rgba(const std::uint8_t* rgb, const unsigned src_w, const unsigned src_h, std::vector<std::uint8_t>& rgba,
                            const unsigned dst_w, const unsigned dst_h) noexcept {
    if (rgb == nullptr || src_w == 0u || src_h == 0u || dst_w == 0u || dst_h == 0u) {
        return false;
    }
    rgba.assign(static_cast<std::size_t>(dst_w) * dst_h * 4u, 255u);
    for (unsigned y = 0u; y < dst_h; ++y) {
        const unsigned src_y = static_cast<unsigned>((static_cast<std::uint64_t>(y) * src_h) / dst_h);
        for (unsigned x = 0u; x < dst_w; ++x) {
            const unsigned src_x = static_cast<unsigned>((static_cast<std::uint64_t>(x) * src_w) / dst_w);
            const std::size_t src_i = (static_cast<std::size_t>(src_y) * src_w + src_x) * 3u;
            const std::size_t dst_i = (static_cast<std::size_t>(y) * dst_w + x) * 4u;
            rgba[dst_i] = rgb[src_i];
            rgba[dst_i + 1u] = rgb[src_i + 1u];
            rgba[dst_i + 2u] = rgb[src_i + 2u];
        }
    }
    return true;
}

bool read_ppm_rgb_file(const std::filesystem::path& ppm, unsigned& width, unsigned& height, std::vector<std::uint8_t>& rgb) noexcept {
    std::ifstream in(ppm, std::ios::binary);
    if (!in) {
        return false;
    }
    std::string magic;
    in >> magic;
    if (magic != "P6") {
        return false;
    }
    if (!read_ppm_dimension(in, width) || !read_ppm_dimension(in, height)) {
        return false;
    }
    unsigned maxval = 0u;
    if (!read_ppm_dimension(in, maxval)) {
        return false;
    }
    if (maxval != 255u || width > kPpmDimensionCap || height > kPpmDimensionCap) {
        return false;
    }
    in.get();
    const std::size_t bytes = static_cast<std::size_t>(width) * height * 3u;
    rgb.resize(bytes);
    in.read(reinterpret_cast<char*>(rgb.data()), static_cast<std::streamsize>(bytes));
    return static_cast<std::size_t>(in.gcount()) == bytes;
}

bool remove_tree(const std::filesystem::path& dir) noexcept {
    std::error_code error;
    if (!dir.empty()) {
        std::filesystem::remove_all(dir, error);
    }
    return !error;
}

bool path_is_under_root(const std::filesystem::path& root, const std::filesystem::path& path) noexcept {
    if (root.empty() || path.empty()) {
        return false;
    }
    std::error_code error;
    const std::filesystem::path canon_root = std::filesystem::weakly_canonical(root, error);
    if (error) {
        return false;
    }
    const std::filesystem::path canon_path = std::filesystem::weakly_canonical(path, error);
    if (error) {
        return false;
    }
    auto root_it = canon_root.begin();
    auto path_it = canon_path.begin();
    for (; root_it != canon_root.end(); ++root_it, ++path_it) {
        if (path_it == canon_path.end() || *root_it != *path_it) {
            return false;
        }
    }
    return true;
}

bool remove_if_under(const std::filesystem::path& root, const std::filesystem::path& target) noexcept {
    if (target.empty() || !path_is_under_root(root, target)) {
        return false;
    }
    std::error_code error;
    if (std::filesystem::is_directory(target, error)) {
        remove_tree(target);
        return true;
    }
    if (std::filesystem::exists(target, error)) {
        std::filesystem::remove(target, error);
        return !error;
    }
    return true;
}

bool promote_staged_tree(const std::filesystem::path& staging, const std::filesystem::path& final_dir) noexcept {
    std::error_code error;
    if (staging.empty() || final_dir.empty()) {
        return false;
    }
    if (std::filesystem::exists(final_dir, error)) {
        std::filesystem::remove_all(final_dir, error);
        error.clear();
    }
    std::filesystem::create_directories(final_dir.parent_path(), error);
    std::filesystem::rename(staging, final_dir, error);
    return !error;
}

std::string utc_now_iso8601() noexcept {
    const std::time_t now = std::time(nullptr);
    std::tm utc{};
#if defined(_WIN32)
    gmtime_s(&utc, &now);
#else
    gmtime_r(&now, &utc);
#endif
    char text[32]{};
    std::strftime(text, sizeof(text), "%Y-%m-%dT%H:%M:%SZ", &utc);
    return text;
}

bool publish_staged_clip(const std::string_view setting_key, const std::string_view state) noexcept {
    const std::filesystem::path staging = clip_staging_dir(setting_key, state);
    const std::filesystem::path final_dir = clip_final_dir(setting_key, state);
    return promote_staged_tree(staging, final_dir);
}

void discard_staged_clip(const std::string_view setting_key, const std::string_view state) noexcept {
    remove_tree(clip_staging_dir(setting_key, state));
}

bool mark_manifest_complete() noexcept {
    const std::filesystem::path path = manifest_path();
    if (path.empty()) {
        return false;
    }
    const std::string json = write_manifest_json(ManifestStatus::Complete, utc_now_iso8601());
    return galaxy::io::write_file_atomically(path, json);
}

bool erase_published_variant(const ClipTarget& target) noexcept {
    const std::filesystem::path root = previews_folder();
    if (root.empty()) {
        return false;
    }
    if (galaxy::ui::sanitize_preview_key(target.setting_key).empty() ||
        galaxy::ui::sanitize_preview_state(target.state).empty()) {
        return false;
    }
    const std::filesystem::path script = script_path(target.setting_key, target.state);
    const std::filesystem::path published = clip_final_dir(target.setting_key, target.state);
    const std::filesystem::path staging = clip_staging_dir(target.setting_key, target.state);
    if (!script.empty() && !path_is_under_root(root, script)) {
        return false;
    }
    if (!published.empty() && !path_is_under_root(root, published)) {
        return false;
    }
    if (!staging.empty() && !path_is_under_root(root, staging)) {
        return false;
    }
    if (!script.empty()) {
        remove_if_under(root, script);
    }
    if (!published.empty()) {
        remove_if_under(root, published);
    }
    if (!staging.empty()) {
        remove_if_under(root, staging);
    }
    return true;
}

}  // namespace galaxy::ui::preview_recorder