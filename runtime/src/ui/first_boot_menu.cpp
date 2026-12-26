// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/ui/first_boot_menu.h"

#include "galaxy/luma_system_platform.h"
#include "galaxy/mod_import.h"
#include "galaxy/native_settings_pad.h"
#include "galaxy/nebula_cutscene_upscale.h"
#include "galaxy/mods.h"
#include "galaxy/render/host_window.h"
#include "galaxy/virtual_keys.h"

#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace galaxy::ui::first_boot_menu {
namespace {

std::atomic<first_boot::Stage> s_stage{first_boot::Stage::Complete};
std::atomic<unsigned> s_selected{0u};
std::atomic<bool> s_importing{false};
std::atomic<bool> s_upscaling{false};
std::atomic<bool> s_cancel_upscale{false};
LocalUpscaleFn s_local_upscale = nullptr;
std::string s_status;
std::mutex s_status_mutex;


void set_status(std::string text) {
    const std::lock_guard<std::mutex> lock(s_status_mutex);
    s_status = std::move(text);
}

std::string status_copy() {
    const std::lock_guard<std::mutex> lock(s_status_mutex);
    return s_status;
}

void after_hd_step() { s_stage.store(first_boot::Stage::Cutscenes, std::memory_order_release); }

void after_cutscene_step() { s_stage.store(first_boot::Stage::SettingPreviews, std::memory_order_release); }

void import_paths(std::vector<std::filesystem::path> paths) {
    s_importing.store(true, std::memory_order_release);
    std::thread([paths = std::move(paths)] {
        const auto mods_root = mods::mods_folder();
        for (const std::filesystem::path& path : paths) {
            const mods::ImportResult result = mods::import_mod(path, mods_root);
            set_status(result.ok ? result.message : (result.message.empty() ? "Import failed" : result.message));
        }
        s_importing.store(false, std::memory_order_release);
        after_hd_step();
    }).detach();
}

void start_local_upscale() {
    if (s_upscaling.exchange(true)) return;
    if (s_local_upscale != nullptr) {
        s_local_upscale();
    } else {
        s_upscaling.store(false, std::memory_order_release);
        after_cutscene_step();
    }
}

void add_heading(render::NativeSettingsView& view, std::string label) {
    render::NativeSettingsViewRow row{};
    row.label = std::move(label);
    row.heading = true;
    view.rows.push_back(std::move(row));
}

void add_row(render::NativeSettingsView& view, std::string label, std::string button) {
    render::NativeSettingsViewRow row{};
    row.label = std::move(label);
    row.value = std::move(button);
    row.buttons = true;
    view.rows.push_back(std::move(row));
}

}  // namespace

void notify_local_progress(const std::string line) { set_status(line); }

void notify_local_done() noexcept {
    s_upscaling.store(false, std::memory_order_release);
    cutscene_upscale::set_mode(cutscene_upscale::Mode::Local);
    s_stage.store(first_boot::Stage::SettingPreviews, std::memory_order_release);
}

void set_local_upscale(const LocalUpscaleFn start) noexcept { s_local_upscale = start; }

void set_stage(const first_boot::Stage stage) noexcept {
    if (s_stage.load(std::memory_order_relaxed) != stage) {
        s_selected.store(0u, std::memory_order_relaxed);
    }
    s_stage.store(stage, std::memory_order_release);
}

first_boot::Stage stage() noexcept { return s_stage.load(std::memory_order_acquire); }

bool up() noexcept {
    const first_boot::Stage st = stage();
    return st == first_boot::Stage::HdTextures || st == first_boot::Stage::Cutscenes;
}

bool fill(render::NativeSettingsView& view) {
    const first_boot::Stage st = stage();
    if (st != first_boot::Stage::HdTextures && st != first_boot::Stage::Cutscenes) {
        return false;
    }
    view.open = true;
    view.locked = true;
    view.rows.clear();
    view.help.clear();
    view.selected = s_selected.load(std::memory_order_relaxed);
    if (st == first_boot::Stage::HdTextures) {
        if (s_importing.load(std::memory_order_acquire)) {
            view.status = render::NativeSettingsStatus::Preparing;
            view.status_text = status_copy();
            view.footer = render::NativeSettingsFooter::None;
            return true;
        }
        add_heading(view, "Install higher-resolution textures?");
        add_row(view, "Open download page", "OPEN");
        add_row(view, "Choose file or folder", "CHOOSE");
        add_row(view, "Skip", "SKIP");
        view.selected = s_selected.load(std::memory_order_relaxed) + 1u;
        view.footer = render::NativeSettingsFooter::Back;
        view.footer_word = "SKIP";
        return true;
    }
    if (s_upscaling.load(std::memory_order_acquire)) {
        view.status = render::NativeSettingsStatus::Preparing;
        view.status_text = status_copy();
        view.footer = render::NativeSettingsFooter::Back;
        view.footer_word = "CANCEL";
        return true;
    }
    add_heading(view, "Upscale cutscenes?");
    add_row(view, "Local upscale", "RUN");
    add_row(view, "Shader sharpen", "USE");
    add_row(view, "Off", "OFF");
    view.selected = s_selected.load(std::memory_order_relaxed) + 1u;
    view.footer = render::NativeSettingsFooter::Back;
    view.footer_word = "SKIP";
    return true;
}

bool key(const unsigned key, const bool was_down, const bool accept) {
    if (!up()) return false;
    const bool activate =
        accept || (!was_down &&
                   (key == galaxy::input::settings_pad::kKeyAccept || key == VK_RETURN || key == VK_SPACE));
    const bool back = !was_down && (key == VK_ESCAPE || key == VK_BACK || key == galaxy::input::settings_pad::kBack);
    const first_boot::Stage st = stage();
    if (st == first_boot::Stage::HdTextures) {
        if (s_importing.load(std::memory_order_acquire)) return true;
        if (back) {
            after_hd_step();
            return true;
        }
        if (key == VK_UP && !was_down && s_selected.load() > 0u) {
            s_selected.fetch_sub(1u);
            return true;
        }
        if (key == VK_DOWN && !was_down && s_selected.load() < 2u) {
            s_selected.fetch_add(1u);
            return true;
        }
        if (!activate) return true;
        switch (s_selected.load(std::memory_order_relaxed)) {
        case 0u:
            luma_system::open_link_fire_and_forget(kRecommendedHdTexturePackUrl);
            break;
        case 1u:
            render::host_window::pick_files(render::host_window::FilePick::ModArchives,
                                            [](galaxy::PickedFiles picked) { import_paths(std::move(picked.files)); });
            break;
        default:
            after_hd_step();
            break;
        }
        return true;
    }
    if (s_upscaling.load(std::memory_order_acquire)) {
        if (back) {
            s_cancel_upscale.store(true, std::memory_order_release);
        }
        return true;
    }
    if (back) {
        cutscene_upscale::set_mode(cutscene_upscale::Mode::Off);
        after_cutscene_step();
        return true;
    }
    if (key == VK_UP && !was_down && s_selected.load() > 0u) {
        s_selected.fetch_sub(1u);
        return true;
    }
    if (key == VK_DOWN && !was_down && s_selected.load() < 2u) {
        s_selected.fetch_add(1u);
        return true;
    }
    if (!activate) return true;
    switch (s_selected.load(std::memory_order_relaxed)) {
    case 0u:
        start_local_upscale();
        break;
    case 1u:
        cutscene_upscale::set_mode(cutscene_upscale::Mode::Shader);
        after_cutscene_step();
        break;
    default:
        cutscene_upscale::set_mode(cutscene_upscale::Mode::Off);
        after_cutscene_step();
        break;
    }
    return true;
}

}  // namespace galaxy::ui::first_boot_menu