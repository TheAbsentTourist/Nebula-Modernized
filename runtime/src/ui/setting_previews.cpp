// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/ui/setting_previews.h"

#include "galaxy/path_text.h"
#include "galaxy/platform_paths.h"
#include "galaxy/render/resolution_fit.h"

#include <algorithm>
#include <bit>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <string>

namespace galaxy::ui {
namespace {

constexpr unsigned kDisplayTab = 0u;
constexpr unsigned kGraphicsTab = 1u;
constexpr unsigned kControlsTab = 2u;
constexpr unsigned kAudioTab = 3u;
constexpr unsigned kGeneralTab = 4u;

// Matches ControlsRow in native_settings.cpp (order must stay aligned).
constexpr unsigned kControlsInputMode = 0u;
constexpr unsigned kControlsCoStar = 1u;
constexpr unsigned kControlsStickDeadzone = 6u;
constexpr unsigned kControlsOrbitEnabled = 24u;
constexpr unsigned kControlsSteamTrackpad = 29u;

bool image_ext(std::string_view ext) {
    return ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".webp";
}

unsigned read_fps_file(const std::filesystem::path& dir) {
    std::ifstream in(dir / "fps.txt");
    unsigned fps = 15u;
    if (!(in >> fps)) {
        return 15u;
    }
    return std::clamp(fps, 1u, 60u);
}

std::string graphics_upscaler_state(unsigned upscaler) {
    static constexpr const char* k[] = {"off", "fsr", "fsr3", "dlss", "xess", "sgsr2", "metalfx"};
    return k[std::min(upscaler, 6u)];
}

std::string graphics_aa_state(unsigned mode) {
    static constexpr const char* k[] = {"off", "smaa", "auto", "fxaa"};
    return k[std::min(mode, 3u)];
}

std::string graphics_lighting_state(const galaxy::render::RenderConfig& render) {
    if (render.enhanced_lighting) return "enhanced";
    if (render.per_pixel_lighting) return "per_pixel";
    return "per_vertex";
}

std::string graphics_ao_state(const galaxy::render::RenderConfig& render) {
    if (!render.ambient_occlusion) return "off";
    return render.ambient_occlusion_ssao ? "ssao" : "gtao";
}

std::string graphics_texture_packs_state(const galaxy::render::RenderConfig& render) {
    if (!render.texture_packs) return "off";
    return render.texture_pack_preload ? "preload" : "on";
}

std::string graphics_interpolation_state(const galaxy::render::RenderConfig& render) {
    if (render.frame_generation == 1u) return "dlss_frame_generation";
    if (render.frame_generation == 2u) return "fsr_frame_generation";
    return "native";
}

SettingPreviewTarget by_key(std::string_view key, std::string_view state) {
    SettingPreviewTarget out;
    out.key = std::string(key);
    out.state = sanitize_preview_state(state);
    return out;
}

}  // namespace

std::string sanitize_preview_key(const std::string_view setting_key) {
    std::string out;
    out.reserve(setting_key.size());
    bool skip_segment = false;
    for (std::size_t i = 0; i < setting_key.size(); ++i) {
        const char c = setting_key[i];
        if (c == '.' && i + 2 < setting_key.size() && setting_key[i + 1] == '*' && setting_key[i + 2] == '.') {
            skip_segment = true;
            ++i;  // skip '*'
            continue;
        }
        if (c == '.') {
            skip_segment = false;
        }
        if (skip_segment) {
            continue;
        }
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '_' ||
            c == '-') {
            out.push_back(c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c);
        }
    }
    if (out.find("..") != std::string::npos) {
        out.clear();
    }
    if (out.size() >= 2u && out[1] == ':') {
        out.clear();
    }
    if (out.find('\\') != std::string::npos || out.find('/') != std::string::npos) {
        out.clear();
    }
    return out;
}

std::string sanitize_preview_state(const std::string_view value) {
    if (value.find("..") != std::string_view::npos || value.find('/') != std::string_view::npos ||
        value.find('\\') != std::string_view::npos || value.find(':') != std::string_view::npos) {
        return {};
    }
    std::string out;
    out.reserve(value.size());
    for (const char c : value) {
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-') {
            out.push_back(c);
            continue;
        }
        if (c >= 'A' && c <= 'Z') {
            out.push_back(static_cast<char>(c - 'A' + 'a'));
            continue;
        }
        if (c == '%' || c == ' ') {
            continue;
        }
    }
    if (out == "." || out == ".." || out.find("..") != std::string::npos) {
        return {};
    }
    if (out.empty()) {
        out = "default";
    }
    return out;
}

std::filesystem::path preview_dir(const std::string_view setting_key, const std::string_view state) {
    const std::string key = sanitize_preview_key(setting_key);
    const std::string slug = sanitize_preview_state(state);
    if (key.empty() || slug.empty()) {
        return {};
    }
    return previews_folder() / key / slug;
}

bool natural_less_path(const std::filesystem::path& a, const std::filesystem::path& b) noexcept {
    const std::string sa = a.filename().string();
    const std::string sb = b.filename().string();
    std::size_t ia = 0u;
    std::size_t ib = 0u;
    while (ia < sa.size() && ib < sb.size()) {
        if (std::isdigit(static_cast<unsigned char>(sa[ia])) && std::isdigit(static_cast<unsigned char>(sb[ib]))) {
            std::size_t ja = ia;
            while (ja < sa.size() && std::isdigit(static_cast<unsigned char>(sa[ja]))) ++ja;
            std::size_t jb = ib;
            while (jb < sb.size() && std::isdigit(static_cast<unsigned char>(sb[jb]))) ++jb;
            const std::string na = sa.substr(ia, ja - ia);
            const std::string nb = sb.substr(ib, jb - ib);
            if (na.size() != nb.size()) {
                return na.size() < nb.size();
            }
            if (na != nb) {
                return na < nb;
            }
            ia = ja;
            ib = jb;
            continue;
        }
        if (sa[ia] != sb[ib]) {
            return sa[ia] < sb[ib];
        }
        ++ia;
        ++ib;
    }
    return sa.size() < sb.size();
}

PreviewMedia find_preview_media(const std::filesystem::path& dir) {
    PreviewMedia out;
    std::error_code error;
    if (dir.empty() || !std::filesystem::is_directory(dir, error)) {
        return out;
    }
    std::vector<std::filesystem::path> images;
    std::filesystem::path mp4;
    for (const auto& entry : std::filesystem::directory_iterator(dir, error)) {
        if (error) {
            break;
        }
        std::error_code file_error;
        if (!entry.is_regular_file(file_error)) {
            file_error.clear();
            continue;
        }
        const std::string ext = galaxy::path_text(entry.path().extension());
        std::string lower = ext;
        for (char& c : lower) {
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        }
        if (image_ext(lower)) {
            images.push_back(entry.path());
        } else if (lower == ".mp4" && mp4.empty()) {
            mp4 = entry.path();
        }
    }
    if (images.size() >= 2u) {
        std::sort(images.begin(), images.end(), natural_less_path);
        out.kind = PreviewMediaKind::Sequence;
        out.frames = std::move(images);
        out.fps = read_fps_file(dir);
        return out;
    }
    if (images.size() == 1u) {
        out.kind = PreviewMediaKind::Still;
        out.still = images.front();
        return out;
    }
    if (!mp4.empty()) {
        out.kind = PreviewMediaKind::Mp4;
        out.still = mp4;
    }
    return out;
}

std::string format_vram_usage_line(const std::uint64_t usage_bytes, const std::uint64_t budget_bytes) {
    const double usage_gb = static_cast<double>(usage_bytes) / (1024.0 * 1024.0 * 1024.0);
    const double budget_gb = static_cast<double>(budget_bytes) / (1024.0 * 1024.0 * 1024.0);
    char text[64]{};
    std::snprintf(text, sizeof(text), "VRAM %.1f / %.1f GB", usage_gb, budget_gb);
    return text;
}

std::string format_vram_delta_suffix(const std::int64_t delta_bytes) {
    if (delta_bytes == 0) {
        return {};
    }
    const double mb = static_cast<double>(delta_bytes) / (1024.0 * 1024.0);
    char text[32]{};
    std::snprintf(text, sizeof(text), " %+.0f MB", mb);
    return text;
}

std::int64_t estimate_scene_vram_bytes(const galaxy::render::RenderConfig& render, const unsigned output_width,
                                       const unsigned output_height, const unsigned msaa_max_samples) noexcept {
    const unsigned height = galaxy::render::normalized_internal_height(render.internal_height);
    const double pixels = galaxy::render::scene_pixels(height, output_width, output_height);
    const unsigned samples =
        std::min(std::bit_floor(std::max(render.msaa_samples, 1u)), std::max(msaa_max_samples, 1u));
    return static_cast<std::int64_t>(galaxy::render::scene_resident_bytes(pixels, samples, 4.0));
}

std::int64_t draft_scene_vram_delta(const galaxy::render::RenderConfig& base, const galaxy::render::RenderConfig& draft,
                                    const unsigned output_width, const unsigned output_height,
                                    const unsigned msaa_max_samples) noexcept {
    if (base.internal_height == draft.internal_height && base.msaa_samples == draft.msaa_samples &&
        base.upscaler == draft.upscaler) {
        return 0;
    }
  if (base.upscaler != 0u || draft.upscaler != 0u) {
        return 0;
    }
    return estimate_scene_vram_bytes(draft, output_width, output_height, msaa_max_samples) -
           estimate_scene_vram_bytes(base, output_width, output_height, msaa_max_samples);
}

SettingPreviewTarget setting_preview_target(const SettingsPagePreviewContext& ctx) noexcept {
    if (ctx.heading || ctx.label.empty()) {
        return {};
    }
    const std::string_view label = ctx.label;
    const std::string_view value = ctx.value;
    if (ctx.tab == kGeneralTab && ctx.runtime != nullptr) {
        const auto& m = ctx.runtime->modernized_movement;
        if (label == "GROUND-POUND JUMP BOOST") {
            return by_key("movement.hip_drop_jump", m.hip_drop_jump ? "on" : "off");
        }
        if (label == "QUICK 180 TURNAROUND") {
            return by_key("movement.quick_turnaround", m.quick_turnaround ? "on" : "off");
        }
        if (label == "COYOTE TIME") {
            return by_key("movement.coyote_time", m.coyote_time ? "on" : "off");
        }
        if (label == "JUMP BUFFER") {
            return by_key("movement.jump_buffer", m.jump_buffer ? "on" : "off");
        }
        if (label == "FASTER GROUND POUND") {
            return by_key("movement.faster_hip_drop", m.faster_hip_drop ? "on" : "off");
        }
        if (label == "SNAPPIER MOVEMENT") {
            return by_key("movement.snappier_movement", m.snappier_movement ? "on" : "off");
        }
        if (label == "CIRCLE MOVEMENT TO SPIN") {
            return by_key("movement.spin_circle", m.spin_circle ? "on" : "off");
        }
        if (label == "STAR BIT PICKUP RADIUS") {
            return by_key("movement.star_bit_pickup_radius_percent", std::to_string(m.star_bit_pickup_radius_percent));
        }
    }
    if (ctx.tab == kGraphicsTab && ctx.render != nullptr) {
        const galaxy::render::RenderConfig& r = *ctx.render;
        if (label == "UPSCALING") {
            return by_key("upscaler", graphics_upscaler_state(r.upscaler));
        }
        if (label == "INTERNAL RESOLUTION") {
            const unsigned h = galaxy::render::normalized_internal_height(r.internal_height);
            return by_key("internal_height", h == 0u ? "match_display" : std::to_string(h) + "p");
        }
        if (label == "DYNAMIC RESOLUTION") {
            return by_key("dynamic_resolution", r.dynamic_resolution ? "on" : "off");
        }
        if (label == "SHARPENING") {
            return by_key("sharpness", std::to_string(std::min(r.sharpness, 100u)));
        }
        if (label == "ANTI-ALIASING") {
            return by_key("aa", graphics_aa_state(r.aa_mode));
        }
        if (label == "SMAA QUALITY") {
            static constexpr const char* k[] = {"low", "medium", "high", "ultra"};
            return by_key("smaa_quality", k[std::min(r.smaa_quality, 3u)]);
        }
        if (label == "MSAA") {
            return by_key("msaa_samples", value == "OFF" ? "1" : sanitize_preview_state(value));
        }
        if (label == "INTERPOLATION") {
            return by_key("frame_generation", graphics_interpolation_state(r));
        }
        if (label == "TEXTURE FILTERING") {
            return by_key("anisotropic_filtering", std::to_string(std::min(r.anisotropic_filtering, 16u)));
        }
        if (label == "CURVED SURFACES") {
            return by_key("curved_surfaces", r.curved_surfaces ? "on" : "off");
        }
        if (label == "LIGHTING") {
            return by_key("enhanced_lighting", graphics_lighting_state(r));
        }
        if (label == "AMBIENT OCCLUSION") {
            return by_key("ambient_occlusion", graphics_ao_state(r));
        }
        if (label == "BLOOM") {
            return by_key("bloom", std::to_string(std::min(r.bloom, 200u)));
        }
        if (label == "TEXTURE PACKS" && !value.empty()) {
            return by_key("texture_packs", graphics_texture_packs_state(r));
        }
        if (label == "DUMP TEXTURES") {
            return by_key("texture_dump", r.texture_dump ? "on" : "off");
        }
    }
    if (ctx.tab == kDisplayTab && ctx.render != nullptr) {
        const galaxy::render::RenderConfig& r = *ctx.render;
        if (label == "MONITOR") {
            return {};
        }
        if (label == "DISPLAY MODE") {
            static constexpr const char* k[] = {"windowed", "borderless", "fullscreen"};
            return by_key("display_mode", k[std::min(r.display_mode, 2u)]);
        }
        if (label == "RESOLUTION") {
            return by_key("window_width", std::to_string(r.window_width) + "x" + std::to_string(r.window_height));
        }
        if (label == "ASPECT RATIO") {
            static constexpr const char* k[] = {"auto", "4_3", "3_2", "16_10", "16_9", "21_9", "32_9", "48_9"};
            return by_key("aspect", k[std::min(r.aspect_mode, 7u)]);
        }
        if (label == "VSYNC") {
            return by_key("vsync_interval", r.vsync_interval == 0u ? "off" : "on");
        }
        if (label == "HDR") {
            return by_key("hdr", r.hdr ? "on" : "off");
        }
        if (label == "10-BIT OUTPUT") {
            return by_key("ten_bit_output", r.ten_bit_output ? "on" : "off");
        }
        if (label == "HUD RESOLUTION") {
            return by_key("hud_output_resolution", r.hud_output_resolution ? "on" : "off");
        }
    }
    if (ctx.tab == kControlsTab && ctx.runtime != nullptr) {
        if (ctx.controls_row_kind == kControlsInputMode) {
            switch (ctx.runtime->input_mode) {
            case RuntimeInputMode::Auto: return by_key("input_mode", "auto");
            case RuntimeInputMode::KeyboardMouse: return by_key("input_mode", "keyboard_mouse");
            case RuntimeInputMode::Controller: return by_key("input_mode", "controller");
            case RuntimeInputMode::RealWiimote: return by_key("input_mode", "real_wiimote");
            case RuntimeInputMode::Phone: return by_key("input_mode", "phone");
            case RuntimeInputMode::WiimoteMotion: return by_key("input_mode", "wiimote_motion");
            default: break;
            }
        }
        if (ctx.controls_row_kind == kControlsCoStar) {
            return by_key("co_star", ctx.runtime->co_star ? "on" : "off");
        }
        if (ctx.controls_row_kind == kControlsSteamTrackpad) {
            return by_key("steam.trackpad_touch_cursor", ctx.runtime->steam_controller.trackpad_touch_cursor ? "on" : "off");
        }
        if (ctx.controls_row_kind == kControlsOrbitEnabled) {
            return by_key("orbit.enabled", ctx.runtime->orbit_camera.enabled ? "on" : "off");
        }
        if (ctx.controls_row_kind == kControlsStickDeadzone && ctx.controls_config != nullptr) {
            const float deadzone = ctx.controls_config->tune(ctx.controls_scheme).stick_deadzone;
            const int pct = static_cast<int>(std::lround(deadzone * 100.0f));
            return by_key("tune.stick_deadzone", std::to_string(pct));
        }
    }
    if (ctx.tab == kAudioTab && ctx.runtime != nullptr) {
        const RuntimeAudioSettings& a = ctx.runtime->audio;
        if (label == "MASTER") return by_key("audio_master_gain", sanitize_preview_state(value));
        if (label == "MUSIC") return by_key("audio_music_gain", sanitize_preview_state(value));
        if (label == "SFX") return by_key("audio_sfx_gain", sanitize_preview_state(value));
        if (label == "VOICE") return by_key("audio_voice_gain", sanitize_preview_state(value));
        if (label == "AMBIENCE") return by_key("audio_ambience_gain", sanitize_preview_state(value));
        if (label == "CUTSCENE") return by_key("audio_cutscene_gain", sanitize_preview_state(value));
        if (label == "WIIMOTE SOUNDS") return by_key("audio_wiimote_speaker_gain", sanitize_preview_state(value));
        if (label == "SPEAKERS") {
            return by_key("audio_speakers", galaxy::speaker_choice_key(a.speakers));
        }
    }
    (void)value;
    return {};
}

}  // namespace galaxy::ui