// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/ui/preview_input_recorder_menu.h"

#include "galaxy/native_settings_pad.h"
#include "galaxy/preview_input_rec_run.h"
#include "galaxy/preview_recorder_run.h"
#include "galaxy/virtual_keys.h"

#include <atomic>
#include <cstdio>

namespace galaxy::ui::preview_input_recorder_menu {
namespace {

std::atomic<bool> s_open{false};
StartFn s_start = nullptr;

}  // namespace

void set_start(const StartFn start) noexcept { s_start = start; }

bool request_start(const galaxy::ui::preview_recorder::ClipTarget& target) noexcept {
    if (StartFn start = s_start; start != nullptr) {
        const bool ok = start(target);
        if (!ok) {
            std::fprintf(stderr, "[preview_input_rec] menu start failed (host rejected)\n");
            std::fflush(stderr);
        }
        return ok;
    }
    std::fprintf(stderr, "[preview_input_rec] menu start failed: host hook not registered\n");
    std::fflush(stderr);
    return false;
}

void open() noexcept { s_open.store(true, std::memory_order_relaxed); }

void close() noexcept { s_open.store(false, std::memory_order_relaxed); }

bool up() noexcept { return s_open.load(std::memory_order_relaxed) && galaxy::preview_input_rec::running(); }

bool fill(render::NativeSettingsView& view) {
    if (!up() || galaxy::preview_rec::hides_scene_overlays()) return false;
    std::string line;
    if (!galaxy::preview_input_rec::live_status(line)) {
        return false;
    }
    view.scene_live = true;
    view.status = render::NativeSettingsStatus::InputRecording;
    view.status_number = galaxy::preview_input_rec::overlay_offers_save() ? 1 : 0;
    view.status_text = line;
    view.footer = render::NativeSettingsFooter::Back;
    return true;
}

bool key(const unsigned key, const bool was_down, const bool accept) {
    if (!up()) return false;
  const bool confirm = !was_down && (accept || key == galaxy::input::settings_pad::kKeyAccept || key == VK_RETURN ||
                                       key == VK_SPACE);
    if (confirm) {
        if (galaxy::preview_input_rec::overlay_offers_save()) {
            galaxy::preview_input_rec::request_stop();
        } else if (galaxy::preview_input_rec::overlay_can_begin_record()) {
            galaxy::preview_input_rec::request_begin_record();
        }
        return true;
    }
    if (!was_down && (key == VK_ESCAPE || key == VK_BACK)) {
        if (galaxy::preview_input_rec::overlay_offers_save()) {
            galaxy::preview_input_rec::request_stop();
        } else {
            galaxy::preview_input_rec::abort_run();
        }
        return true;
    }
    return true;
}

}  // namespace galaxy::ui::preview_input_recorder_menu