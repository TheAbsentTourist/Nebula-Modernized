// SPDX-License-Identifier: GPL-3.0-only
// Minimal render/host stubs so preview recorder run deadlock probes link in unit tests.
#include "galaxy/progress_eta_tracks.h"
#include "galaxy/render_api.h"
#include "galaxy/render/host_window.h"
#include "galaxy/render/render_config.h"
#include "galaxy/render/renderer_common.h"
#include "galaxy/render/texture_pack.h"

#include <atomic>
#include <fstream>
#include <string_view>

namespace galaxy::render {

namespace {
RenderConfig g_test_render_config;
std::atomic<bool> g_native_settings_overlay_visible{false};
}  // namespace

RenderConfig get_render_config_chosen() { return g_test_render_config; }

void set_render_config(const RenderConfig& cfg, ui::EngineCaller) { g_test_render_config = cfg; }

bool native_settings_overlay_visible() noexcept { return g_native_settings_overlay_visible.load(); }

void apply_benchmark_presenting(RenderConfig& cfg) noexcept { cfg.frame_generation = 0u; }

void wait_picture_files() {}

bool write_png(const std::filesystem::path& file, const std::uint32_t width, const std::uint32_t height,
               const std::uint8_t* rgba) {
    (void)width;
    (void)height;
    (void)rgba;
    if (file.empty()) {
        return false;
    }
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    return static_cast<bool>(out);
}

}  // namespace galaxy::render

namespace galaxy::progress_eta_tracks {

void reset_preview_recording() noexcept {}

void on_preview_recording_progress(const std::uint32_t progress_10000, const bool finished) noexcept {
    (void)progress_10000;
    (void)finished;
}

}  // namespace galaxy::progress_eta_tracks

namespace galaxy::render::host_window {
std::atomic<bool> quit_request{false};
}

namespace galaxy::render {
void request_native_settings_close() {}
void schedule_native_settings_reopen(unsigned, std::string_view, std::string_view) {}
void poll_native_settings_reopen() noexcept {}
}