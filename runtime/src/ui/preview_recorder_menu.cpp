// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/ui/preview_recorder_menu.h"

#include "galaxy/native_settings_pad.h"
#include "galaxy/preview_recorder_run.h"
#include "galaxy/virtual_keys.h"

#include <atomic>
#include <cstdio>

namespace galaxy::ui::preview_recorder_menu {
namespace {

std::atomic<bool> s_open{false};
StartFn s_start = nullptr;

}  // namespace

void set_start(const StartFn start) noexcept { s_start = start; }

bool request_start() noexcept {
    if (StartFn start = s_start; start != nullptr) {
        const bool ok = start();
        if (!ok) {
            std::fprintf(stderr, "[preview_rec] menu start failed (host rejected)\n");
            std::fflush(stderr);
        }
        return ok;
    }
    std::fprintf(stderr, "[preview_rec] menu start failed: host hook not registered\n");
    std::fflush(stderr);
    return false;
}

void open() { s_open.store(true, std::memory_order_relaxed); }

void close() noexcept { s_open.store(false, std::memory_order_relaxed); }

bool up() noexcept { return s_open.load(std::memory_order_relaxed) && galaxy::preview_rec::running(); }

bool fill(render::NativeSettingsView& view) {
    if (!up() || galaxy::preview_rec::hides_scene_overlays()) return false;
    galaxy::preview_rec::LiveProgress progress;
    if (!galaxy::preview_rec::live_progress(progress)) {
        view.status = render::NativeSettingsStatus::PreviewRecording;
        view.scene_live = true;
        view.status_text = {};
        return true;
    }
    view.scene_live = true;
    view.status = render::NativeSettingsStatus::PreviewRecording;
    view.status_text = progress.line;
    view.footer = render::NativeSettingsFooter::Back;
    return true;
}

bool key(const unsigned key, const bool was_down, const bool /*accept*/) {
    if (!up()) return false;
    const bool skip =
        !was_down && (key == galaxy::input::settings_pad::kKeyAccept || key == VK_RETURN || key == VK_SPACE || key == VK_BACK ||
                      key == VK_ESCAPE);
    if (skip) {
        galaxy::preview_rec::abort_run();
        return true;
    }
    return true;
}

}  // namespace galaxy::ui::preview_recorder_menu