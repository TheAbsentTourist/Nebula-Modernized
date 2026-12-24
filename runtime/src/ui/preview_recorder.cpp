// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/ui/preview_recorder.h"

#include "galaxy/platform_paths.h"
#include "galaxy/ui/setting_previews.h"
#include "nebula_host_extension.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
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

}  // namespace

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

std::vector<ClipScript> build_suite() noexcept {
    std::vector<ClipScript> clips;
    const std::uint32_t dur = kFramesPerClip * kCaptureStepInterval;

    auto add_pair = [&](std::string_view key, std::size_t field, std::vector<InputKeyframe> keys) {
        for (const bool on : {false, true}) {
            ClipScript s;
            s.target.setting_key = std::string(key);
            s.target.state = on ? "on" : "off";
            s.target.toggle_value = on;
            s.target.movement_field = field;
            s.keys = keys;
            s.duration_frames = dur;
            clips.push_back(std::move(s));
        }
    };

    add_pair("movement.quick_turnaround", 1u, {{0u, 0u, 0.0f, 1.0f}, {60u, 0u, 0.0f, 1.0f}, {90u, 0u, 0.0f, -1.0f}});
    add_pair("movement.hip_drop_jump", 0u,
             {{0u, 0u, 0.0f, 0.85f},
              {24u, static_cast<std::uint32_t>(NEBULA_EXT_BUTTON_A), 0.0f, 0.85f},
              {48u, static_cast<std::uint32_t>(NEBULA_EXT_BUTTON_DOWN), 0.0f, 0.0f},
              {72u, static_cast<std::uint32_t>(NEBULA_EXT_BUTTON_A), 0.0f, 0.85f}});
    add_pair("movement.faster_hip_drop", 4u,
             {{0u, 0u, 0.0f, 0.85f},
              {24u, static_cast<std::uint32_t>(NEBULA_EXT_BUTTON_A), 0.0f, 0.85f},
              {48u, static_cast<std::uint32_t>(NEBULA_EXT_BUTTON_DOWN), 0.0f, 0.0f}});
    add_pair("movement.snappier_movement", 5u,
             {{0u, 0u, 1.0f, 0.0f},
              {30u, 0u, -1.0f, 0.0f},
              {60u, 0u, 0.0f, 1.0f},
              {90u, 0u, 0.0f, -1.0f},
              {120u, 0u, 1.0f, 0.0f}});
    add_pair("movement.spin_circle", 6u,
             {{0u, 0u, 0.0f, 1.0f},
              {10u, 0u, 0.7f, 0.7f},
              {20u, 0u, 1.0f, 0.0f},
              {30u, 0u, 0.7f, -0.7f},
              {40u, 0u, 0.0f, -1.0f},
              {50u, 0u, -0.7f, -0.7f},
              {60u, 0u, -1.0f, 0.0f},
              {70u, 0u, -0.7f, 0.7f},
              {80u, 0u, 0.0f, 1.0f}});
    return clips;
}

std::vector<ClipScript> default_clip_suite() noexcept {
    static const std::vector<ClipScript> suite = build_suite();
    return suite;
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
    static constexpr const char* kLabels[] = {"Quick 180 turnaround", "Ground-pound jump boost", "Coyote time",
                                              "Jump buffer",          "Faster ground pound",     "Snappier movement",
                                              "Circle movement to spin"};
    std::string label = target.setting_key;
    if (target.movement_field < std::size(kLabels)) {
        label = kLabels[target.movement_field];
    }
    label += " (";
    label += target.state;
    label += ')';
    return label;
}

std::string progress_line(const std::size_t clip_index, const std::size_t clip_count, const ClipTarget& target) {
    char prefix[48]{};
    std::snprintf(prefix, sizeof(prefix), "Recording previews %zu/%zu: ", clip_index + 1u, clip_count);
    return std::string(prefix) + clip_label(target);
}

void apply_movement_toggle(RuntimeSettings& settings, const ClipTarget& target) noexcept {
    auto& m = settings.modernized_movement;
    switch (target.movement_field) {
    case 0u:
        m.hip_drop_jump = target.toggle_value;
        break;
    case 1u:
        m.quick_turnaround = target.toggle_value;
        break;
    case 2u:
        m.coyote_time = target.toggle_value;
        break;
    case 3u:
        m.jump_buffer = target.toggle_value;
        break;
    case 4u:
        m.faster_hip_drop = target.toggle_value;
        break;
    case 5u:
        m.snappier_movement = target.toggle_value;
        break;
    case 6u:
        m.spin_circle = target.toggle_value;
        break;
    default:
        break;
    }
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
    return out;
}

bool downscale_rgb_to_rgba(const std::uint8_t* rgb, const unsigned src_w, const unsigned src_h, std::vector<std::uint8_t>& rgba,
                            const unsigned dst_w, const unsigned dst_h) noexcept {
    if (rgb == nullptr || src_w == 0u || src_h == 0u || dst_w == 0u || dst_h == 0u) {
        return false;
    }
    rgba.assign(static_cast<std::size_t>(dst_w) * dst_h * 4u, 255u);
    for (unsigned y = 0u; y < dst_h; ++y) {
        const unsigned src_y = y * src_h / dst_h;
        for (unsigned x = 0u; x < dst_w; ++x) {
            const unsigned src_x = x * src_w / dst_w;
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
    in >> width >> height;
    unsigned maxval = 0u;
    in >> maxval;
    if (maxval != 255u || width == 0u || height == 0u) {
        return false;
    }
    in.get();
    rgb.resize(static_cast<std::size_t>(width) * height * 3u);
    in.read(reinterpret_cast<char*>(rgb.data()), static_cast<std::streamsize>(rgb.size()));
    return static_cast<std::size_t>(in.gcount()) == rgb.size();
}

}  // namespace galaxy::ui::preview_recorder