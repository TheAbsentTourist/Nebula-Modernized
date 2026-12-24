// SPDX-License-Identifier: GPL-3.0-only
// Minimal render/host stubs so preview recorder run deadlock probes link in unit tests.
#include "galaxy/render/host_window.h"
#include "galaxy/render/render_config.h"

namespace galaxy::render {

namespace {
RenderConfig g_test_render_config;
}  // namespace

RenderConfig get_render_config_chosen() { return g_test_render_config; }

void set_render_config(const RenderConfig& cfg) { g_test_render_config = cfg; }

void apply_benchmark_presenting(RenderConfig& cfg) noexcept { cfg.frame_generation = 0u; }

}  // namespace galaxy::render

namespace galaxy::render::host_window {
std::atomic<bool> quit_request{false};
}