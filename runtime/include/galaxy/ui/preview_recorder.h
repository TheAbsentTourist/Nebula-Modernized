// SPDX-License-Identifier: GPL-3.0-only
// Local setting preview recorder: manifest, clip plan, paths, and capture sizing (runtime/src/preview_recorder_run.cpp).
#pragma once

#include "galaxy/input/controls_engine.h"  // NativeInputScriptOverlay
#include "galaxy/render/galaxy_select.h"
#include "galaxy/runtime_settings.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace galaxy::ui::preview_recorder {

inline constexpr unsigned kRecorderSchemaVersion = 1u;
inline constexpr unsigned kRecorderVersion = 2u;
inline constexpr unsigned kScriptSchemaVersion = 1u;

inline constexpr unsigned kCaptureFps = 15u;
inline constexpr unsigned kGameStepsPerSecond = 60u;
inline constexpr unsigned kCaptureStepInterval = kGameStepsPerSecond / kCaptureFps;
inline constexpr unsigned kFramesPerClip = 24u;
inline constexpr unsigned kCaptureWidth = 426u;
inline constexpr unsigned kCaptureHeight = 240u;

inline constexpr const char* kRecordStageId = galaxy::render::kObservatoryId;
inline constexpr std::uint32_t kRecordStageScenario = 1u;
inline constexpr std::uint32_t kRecordGrandStars = 6u;

enum class ManifestStatus : std::uint8_t { Missing, NeedsRecording, Complete, Skipped, Failed };

struct ManifestInfo {
    ManifestStatus status = ManifestStatus::Missing;
    unsigned schema_version = 0u;
    unsigned recorder_version = 0u;
};

struct ClipTarget {
    std::string setting_key;
    std::string state;
    bool toggle_value = false;
    bool ModernizedMovementSettings::*movement_toggle = nullptr;
};

struct SceneStart {
    std::string stage_id = kRecordStageId;
    std::uint32_t scenario = kRecordStageScenario;
    bool grand_stars = true;
    std::uint32_t grand_count = kRecordGrandStars;
};

struct MarioStart {
    bool set = false;
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float front_x = 0.0f;
    float front_y = 0.0f;
    float front_z = 1.0f;
};

struct CameraStart {
    bool set = false;
    float eye_x = 0.0f;
    float eye_y = 0.0f;
    float eye_z = 0.0f;
    float forward_x = 0.0f;
    float forward_y = 0.0f;
    float forward_z = 1.0f;
    float up_x = 0.0f;
    float up_y = 1.0f;
    float up_z = 0.0f;
    bool has_orbit = false;
    float orbit_yaw = 0.0f;
    float orbit_pitch = 0.0f;
};

struct InputKeyframe {
    std::uint32_t frame = 0u;
    std::uint32_t buttons = 0u;
    float stick_x = 0.0f;
    float stick_y = 0.0f;
    bool has_look = false;
    float look_x = 0.0f;
    float look_y = 0.0f;
};

struct ClipScript {
    ClipTarget target;
    SceneStart scene{};
    MarioStart mario{};
    CameraStart camera{};
    std::vector<InputKeyframe> keys;
    std::uint32_t duration_frames = 0u;
};

[[nodiscard]] SceneStart default_record_scene() noexcept;

[[nodiscard]] std::filesystem::path manifest_path();
[[nodiscard]] std::filesystem::path staging_root();
[[nodiscard]] std::filesystem::path scripts_root();
[[nodiscard]] std::filesystem::path script_path(std::string_view setting_key, std::string_view state);
// True when the debug input-recording JSON exists under previews/scripts/.
[[nodiscard]] bool input_script_exists(std::string_view setting_key, std::string_view state) noexcept;
[[nodiscard]] ManifestInfo read_manifest_info(const std::filesystem::path& path = {}) noexcept;
[[nodiscard]] bool manifest_needs_recording(const std::filesystem::path& path = {}) noexcept;

[[nodiscard]] std::string manifest_status_name(ManifestStatus status) noexcept;
[[nodiscard]] std::string write_manifest_json(ManifestStatus status, std::string_view iso8601_utc) noexcept;

[[nodiscard]] std::vector<ClipScript> default_clip_suite() noexcept;
[[nodiscard]] std::vector<ClipScript> load_clip_suite() noexcept;

[[nodiscard]] std::string write_script_json(const ClipScript& script) noexcept;
[[nodiscard]] std::optional<ClipScript> read_script_json(std::string_view json, const ClipTarget& target) noexcept;
[[nodiscard]] std::optional<ClipScript> load_script_file(const std::filesystem::path& path, const ClipTarget& target) noexcept;

[[nodiscard]] std::filesystem::path clip_staging_dir(std::string_view setting_key, std::string_view state);
[[nodiscard]] std::filesystem::path clip_final_dir(std::string_view setting_key, std::string_view state);
[[nodiscard]] std::filesystem::path frame_png_path(const std::filesystem::path& clip_dir, unsigned index_1_based);

[[nodiscard]] std::string clip_label(const ClipTarget& target);
// General settings row label for a movement preview target (preview recording submenu).
[[nodiscard]] std::string general_preview_row_label(std::string_view setting_key) noexcept;
[[nodiscard]] std::string progress_line(std::size_t clip_index, std::size_t clip_count, const ClipTarget& target);
[[nodiscard]] bool progress_line_has_title_prefix(std::string_view line) noexcept;

void apply_movement_toggle(RuntimeSettings& settings, const ClipTarget& target) noexcept;

inline constexpr std::uint32_t kScenePoseApplyMario = 1u;
inline constexpr std::uint32_t kScenePoseApplyCamera = 2u;
inline constexpr std::uint32_t kScenePoseApplyAll = kScenePoseApplyMario | kScenePoseApplyCamera;

void apply_scene_pose(const ClipScript& script, std::uint32_t apply_mask = kScenePoseApplyAll) noexcept;
void request_capture_scene_pose() noexcept;
[[nodiscard]] bool poll_capture_scene_pose(ClipScript& script) noexcept;
void request_release_preview_camera() noexcept;
[[nodiscard]] ClipTarget movement_clip_target(std::string_view setting_key, bool state_on,
                                              bool ModernizedMovementSettings::*movement_toggle) noexcept;

[[nodiscard]] galaxy::host::controls::NativeInputScriptOverlay sample_script(const ClipScript& clip, std::uint64_t frame) noexcept;

[[nodiscard]] bool downscale_rgb_to_rgba(const std::uint8_t* rgb, unsigned src_w, unsigned src_h, std::vector<std::uint8_t>& rgba,
                                         unsigned dst_w, unsigned dst_h) noexcept;
[[nodiscard]] bool read_ppm_rgb_file(const std::filesystem::path& ppm, unsigned& width, unsigned& height,
                                       std::vector<std::uint8_t>& rgb) noexcept;

// Staging under staging_root(): promote or discard without touching other published clips or unrelated manifest fields.
[[nodiscard]] bool publish_staged_clip(std::string_view setting_key, std::string_view state) noexcept;
void discard_staged_clip(std::string_view setting_key, std::string_view state) noexcept;
[[nodiscard]] bool mark_manifest_complete() noexcept;

// Deletes the JSON input script and any published or staged PNG folder for one variant. Paths must stay under the
// previews root; missing files are ignored.
[[nodiscard]] bool erase_published_variant(const ClipTarget& target) noexcept;

}  // namespace galaxy::ui::preview_recorder