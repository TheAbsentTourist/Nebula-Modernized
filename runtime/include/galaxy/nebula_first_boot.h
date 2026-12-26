// SPDX-License-Identifier: GPL-3.0-only
// Nebula-Modernized first-boot setup: shader prep, HD texture handoff, cutscene upscaling, then setting previews.

#pragma once

#include <cstdint>
#include <filesystem>

namespace galaxy::first_boot {

// Strict order after shader preparation finishes.
enum class Stage : std::uint8_t {
    Complete = 0,       // nothing to show (already finished or skipped for this run)
    WaitShaderPrep,
    HdTextures,
    Cutscenes,
    SettingPreviews,
    Done,
};

// What is persisted in data/first_boot.ini (completion only; cutscene mode lives in runtime_settings.ini).
struct Persisted {
    bool flow_complete = false;
    bool hd_textures_done = false;
    bool cutscenes_done = false;
    bool previews_done = false;
};

struct Inputs {
    bool eligible = false;            // ordinary player start, not hidden/timed/deterministic
    bool shader_prep_active = false;  // pipeline or mod preparation still running
    bool previews_needed = false;     // manifest_needs_recording()
    Persisted persisted{};
};

[[nodiscard]] Stage initial_stage(const Inputs& in) noexcept;
// Advance when the active stage's work finished or was skipped (`stage_done`).
[[nodiscard]] Stage advance(Stage current, const Inputs& in, bool stage_done) noexcept;

[[nodiscard]] bool blocks_boot(Stage stage) noexcept;
[[nodiscard]] bool blocks_title_previews(Stage stage) noexcept;

[[nodiscard]] Persisted load_persisted(const std::filesystem::path& data_folder);
bool save_persisted(const std::filesystem::path& data_folder, const Persisted& state);

[[nodiscard]] bool persisted_file_exists(const std::filesystem::path& data_folder) noexcept;
// When `data/first_boot.ini` is missing, clears preview recordings, local cutscene upscale cache, non-shipped mods,
// and the mods/.cooked tree. Never touches saves. No-op when the persisted file already exists or folders are empty.
void cleanup_stale_first_boot_artifacts(const std::filesystem::path& data_folder, const std::filesystem::path& mods_folder) noexcept;

}  // namespace galaxy::first_boot