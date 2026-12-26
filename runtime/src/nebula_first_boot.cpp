// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/nebula_first_boot.h"

#include "galaxy/atomic_file.h"

namespace io = galaxy::io;
#include "galaxy/path_text.h"

#include <fstream>
#include <string>

namespace galaxy::first_boot {
namespace {

constexpr const char* kFileName = "first_boot.ini";

bool read_bool(std::string_view value) noexcept {
    return value == "1" || value == "true" || value == "yes" || value == "done";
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
    case Stage::SettingPreviews:
        return true;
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