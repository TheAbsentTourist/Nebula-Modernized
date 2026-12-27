// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/nebula_first_boot.h"

#include "galaxy/atomic_file.h"
#include "galaxy/mod_import.h"
#include "galaxy/mods.h"
#include "galaxy/nebula_cutscene_upscale.h"
#include "galaxy/path_text.h"
#include "galaxy/runtime_settings.h"

namespace io = galaxy::io;

#include <cstdio>
#include <fstream>
#include <set>
#include <string>

namespace galaxy::first_boot {
namespace {

constexpr const char* kFileName = "first_boot.ini";

bool read_bool(std::string_view value) noexcept {
    return value == "1" || value == "true" || value == "yes" || value == "done";
}

bool path_removed(const std::filesystem::path& path) {
    if (path.empty()) return false;
    std::error_code error;
    if (!std::filesystem::exists(path, error)) return false;
    return std::filesystem::remove_all(path, error) != static_cast<std::uintmax_t>(-1);
}

bool remove_non_shipped_mods(const std::filesystem::path& mods_folder) {
    if (mods_folder.empty()) return false;
    bool removed = false;
    std::error_code error;
    removed = path_removed(mods_folder / ".cooked") || removed;
    const std::set<std::string> shipped = galaxy::mods::shipped_mod_ids();
    const std::filesystem::path packs = galaxy::mods::packs_folder(mods_folder);
    if (std::filesystem::is_directory(packs, error)) {
        for (std::filesystem::directory_iterator it(packs, error), end; !error && it != end; it.increment(error)) {
            std::error_code kind;
            if (!it->is_directory(kind)) continue;
            const std::string pack_id = galaxy::path_text(it->path().filename());
            if (pack_id.empty() || pack_id.front() == '.') continue;
            if (galaxy::mods::remove_pack(mods_folder, pack_id, nullptr)) removed = true;
        }
    }
    std::set<std::filesystem::path> keep;
    for (const galaxy::mods::ModInfo& mod : galaxy::mods::scan_mods()) {
        if (galaxy::mods::built_in(mod) || shipped.count(mod.id) != 0u) {
            keep.insert(std::filesystem::absolute(mod.path));
        }
    }
    for (std::filesystem::directory_iterator it(mods_folder, error), end; !error && it != end; it.increment(error)) {
        std::error_code kind;
        if (!it->is_directory(kind)) continue;
        const std::string name = galaxy::path_text(it->path().filename());
        if (name.empty() || name.front() == '.' || name == "packs") continue;
        if (keep.count(std::filesystem::absolute(it->path())) != 0u) continue;
        if (galaxy::mods::remove_mod(mods_folder, name, nullptr)) removed = true;
    }
    return removed;
}

}  // namespace

Stage initial_stage(const Inputs& in) noexcept {
    if (!in.eligible || in.persisted.flow_complete) {
        return Stage::Complete;
    }
    if (in.shader_prep_active) {
        return Stage::WaitShaderPrep;
    }
    if (!in.persisted.hd_textures_done) {
        return Stage::HdTextures;
    }
    if (!in.persisted.cutscenes_done) {
        return Stage::Cutscenes;
    }
    if (in.previews_needed && !in.persisted.previews_done) {
        return Stage::SettingPreviews;
    }
    return Stage::Done;
}

Stage advance(const Stage current, const Inputs& in, const bool stage_done) noexcept {
    if (!stage_done) {
        return current;
    }
    if (in.persisted.flow_complete || !in.eligible) {
        return Stage::Complete;
    }
    if (current == Stage::Done) {
        return Stage::Complete;
    }
    const Stage next = initial_stage(in);
    if (next == Stage::Complete && current != Stage::WaitShaderPrep) {
        return Stage::Done;
    }
    return next;
}

bool blocks_boot(const Stage stage) noexcept {
    switch (stage) {
    case Stage::WaitShaderPrep:
    case Stage::HdTextures:
    case Stage::Cutscenes:
        return true;
    case Stage::SettingPreviews:
        // Preview recording needs a title reset (NEBULA_HOME_MENU_RESET). The boot scene only polls that after this hold
        // ends; keeping it through HD textures and cutscenes is enough.
        return false;
    case Stage::Complete:
    case Stage::Done:
        break;
    }
    return false;
}

bool blocks_title_previews(const Stage stage) noexcept {
    return stage != Stage::Complete && stage != Stage::Done;
}

Persisted load_persisted(const std::filesystem::path& data_folder) {
    Persisted out{};
    if (data_folder.empty()) return out;
    std::ifstream in(data_folder / kFileName);
    if (!in) return out;
    std::string line;
    while (std::getline(in, line)) {
        const auto sep = line.find('=');
        if (sep == std::string::npos) continue;
        const std::string_view key(line.data(), sep);
        const std::string_view value(line.data() + sep + 1, line.size() - sep - 1);
        if (key == "complete") {
            out.flow_complete = read_bool(value);
        } else if (key == "hd_textures") {
            out.hd_textures_done = read_bool(value);
        } else if (key == "cutscenes") {
            out.cutscenes_done = read_bool(value);
        } else if (key == "previews") {
            out.previews_done = read_bool(value);
        }
    }
    return out;
}

bool persisted_file_exists(const std::filesystem::path& data_folder) noexcept {
    if (data_folder.empty()) return false;
    std::error_code error;
    return std::filesystem::is_regular_file(data_folder / kFileName, error);
}

void cleanup_stale_first_boot_artifacts(const std::filesystem::path& data_folder,
                                        const std::filesystem::path& mods_folder) noexcept {
    if (data_folder.empty() || persisted_file_exists(data_folder)) return;
    bool removed_any = false;
    removed_any = path_removed(data_folder / "previews") || removed_any;
    removed_any = path_removed(data_folder / "cutscene_upscale") || removed_any;
    if (galaxy::get_runtime_settings().modernized_cutscene.upscale != galaxy::CutsceneUpscale::Off) {
        galaxy::cutscene_upscale::set_mode(galaxy::cutscene_upscale::Mode::Off);
        removed_any = true;
    }
    removed_any = remove_non_shipped_mods(mods_folder) || removed_any;
    if (removed_any) {
        std::fprintf(stderr, "first-boot: cleared stale previews, cutscenes, and mods for a fresh setup\n");
    }
}

bool save_persisted(const std::filesystem::path& data_folder, const Persisted& state) {
    if (data_folder.empty()) return false;
    const std::filesystem::path file = data_folder / kFileName;
    std::string body;
    body += "complete=";
    body += state.flow_complete ? "1\n" : "0\n";
    body += "hd_textures=";
    body += state.hd_textures_done ? "1\n" : "0\n";
    body += "cutscenes=";
    body += state.cutscenes_done ? "1\n" : "0\n";
    body += "previews=";
    body += state.previews_done ? "1\n" : "0\n";
    return io::write_file_atomically(file, body);
}

}  // namespace galaxy::first_boot