// SPDX-License-Identifier: GPL-3.0-only
// Setting inspector previews: <data>/previews/<setting_key>/<state>/ (PNG/JPEG/WebP still or frame sequence; optional
// fps.txt; .mp4 recognized but not decoded here).
#pragma once

#include "galaxy/input_bindings.h"
#include "galaxy/render/render_config.h"
#include "galaxy/runtime_settings.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace galaxy::ui {

enum class PreviewMediaKind : std::uint8_t { None, Still, Sequence, Mp4 };

struct PreviewMedia {
    PreviewMediaKind kind = PreviewMediaKind::None;
    std::filesystem::path still;
    std::vector<std::filesystem::path> frames;
    unsigned fps = 15u;
};

struct SettingPreviewTarget {
    std::string key;
    std::string state;
    [[nodiscard]] bool valid() const noexcept { return !key.empty() && !state.empty(); }
};

[[nodiscard]] std::string sanitize_preview_key(std::string_view setting_key);
[[nodiscard]] std::string sanitize_preview_state(std::string_view value);

[[nodiscard]] std::filesystem::path preview_dir(std::string_view setting_key, std::string_view state);
[[nodiscard]] PreviewMedia find_preview_media(const std::filesystem::path& dir);

[[nodiscard]] std::string format_vram_usage_line(std::uint64_t usage_bytes, std::uint64_t budget_bytes);
[[nodiscard]] std::string format_vram_delta_suffix(std::int64_t delta_bytes);

[[nodiscard]] std::int64_t estimate_scene_vram_bytes(const galaxy::render::RenderConfig& render, unsigned output_width,
                                                     unsigned output_height, unsigned msaa_max_samples) noexcept;
[[nodiscard]] std::int64_t draft_scene_vram_delta(const galaxy::render::RenderConfig& base,
                                                  const galaxy::render::RenderConfig& draft, unsigned output_width,
                                                  unsigned output_height, unsigned msaa_max_samples) noexcept;

[[nodiscard]] bool natural_less_path(const std::filesystem::path& a, const std::filesystem::path& b) noexcept;

struct SettingsPagePreviewContext {
    unsigned tab = 0u;
    unsigned row = 0u;
    std::string_view label;
    std::string_view value;
    bool heading = false;
    const galaxy::render::RenderConfig* render = nullptr;
    const RuntimeSettings* runtime = nullptr;
    const galaxy::input::ControlsConfig* controls_config = nullptr;
    unsigned controls_row_kind = 0u;  // ControlsRow as unsigned when tab is Controls
    galaxy::input::ControlScheme controls_scheme = galaxy::input::ControlScheme::Xbox;
};

[[nodiscard]] SettingPreviewTarget setting_preview_target(const SettingsPagePreviewContext& ctx) noexcept;

}  // namespace galaxy::ui