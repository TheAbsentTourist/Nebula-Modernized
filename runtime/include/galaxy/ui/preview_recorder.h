// SPDX-License-Identifier: GPL-3.0-only
// Local setting preview recorder: manifest, clip plan, paths, and capture sizing (runtime/src/preview_recorder_run.cpp).
#pragma once

#include "galaxy/input/controls_engine.h"  // NativeInputScriptOverlay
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
inline constexpr unsigned kRecorderVersion = 1u;

inline constexpr unsigned kCaptureFps = 15u;
inline constexpr unsigned kGameStepsPerSecond = 60u;
inline constexpr unsigned kCaptureStepInterval = kGameStepsPerSecond / kCaptureFps;  // one picture every N game steps
inline constexpr unsigned kFramesPerClip = 24u;
inline constexpr unsigned kCaptureWidth = 426u;
inline constexpr unsigned kCaptureHeight = 240u;

// Flat challenge stage used in the built-in benchmark list; loads on a blank in-memory save.
inline constexpr const char* kRecordStageId = "FlipPanelExGalaxy";
inline constexpr std::uint32_t kRecordStageScenario = 1u;

enum class ManifestStatus : std::uint8_t { Missing, NeedsRecording, Complete, Skipped, Failed };

struct ManifestInfo {
    ManifestStatus status = ManifestStatus::Missing;
    unsigned schema_version = 0u;
    unsigned recorder_version = 0u;
};

struct ClipTarget {
    std::string setting_key;
    std::string state;  // sanitized preview state slug (on/off)
    bool toggle_value = false;
    std::size_t movement_field = SIZE_MAX;  // index in ModernizedMovementSettings bool layout, or SIZE_MAX
};

struct InputKeyframe {
    std::uint32_t frame = 0u;
    std::uint32_t buttons = 0u;  // NEBULA_EXT_BUTTON_* bits
    float stick_x = 0.0f;
    float stick_y = 0.0f;
};

struct ClipScript {
    ClipTarget target;
    std::vector<InputKeyframe> keys;
    std::uint32_t duration_frames = 0u;
};

[[nodiscard]] std::filesystem::path manifest_path();
[[nodiscard]] std::filesystem::path staging_root();
[[nodiscard]] ManifestInfo read_manifest_info(const std::filesystem::path& path = {}) noexcept;
[[nodiscard]] bool manifest_needs_recording(const std::filesystem::path& path = {}) noexcept;

[[nodiscard]] std::string manifest_status_name(ManifestStatus status) noexcept;
[[nodiscard]] std::string write_manifest_json(ManifestStatus status, std::string_view iso8601_utc) noexcept;

[[nodiscard]] std::vector<ClipScript> default_clip_suite() noexcept;

[[nodiscard]] std::filesystem::path clip_staging_dir(std::string_view setting_key, std::string_view state);
[[nodiscard]] std::filesystem::path clip_final_dir(std::string_view setting_key, std::string_view state);
[[nodiscard]] std::filesystem::path frame_png_path(const std::filesystem::path& clip_dir, unsigned index_1_based);

[[nodiscard]] std::string clip_label(const ClipTarget& target);
[[nodiscard]] std::string progress_line(std::size_t clip_index, std::size_t clip_count, const ClipTarget& target);

void apply_movement_toggle(RuntimeSettings& settings, const ClipTarget& target) noexcept;
[[nodiscard]] galaxy::host::controls::NativeInputScriptOverlay sample_script(const ClipScript& clip, std::uint64_t frame) noexcept;

[[nodiscard]] bool downscale_rgb_to_rgba(const std::uint8_t* rgb, unsigned src_w, unsigned src_h, std::vector<std::uint8_t>& rgba,
                                         unsigned dst_w, unsigned dst_h) noexcept;
[[nodiscard]] bool read_ppm_rgb_file(const std::filesystem::path& ppm, unsigned& width, unsigned& height,
                                       std::vector<std::uint8_t>& rgb) noexcept;

}  // namespace galaxy::ui::preview_recorder