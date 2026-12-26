// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <filesystem>

namespace galaxy::first_boot_host {

void configure(const std::filesystem::path& data_folder, const std::filesystem::path& game_pak) noexcept;
// Each simulation frame during boot / title: drives the first-boot UI and preview recording gate.
void tick(bool shader_prep_active, bool previews_needed, bool deterministic, bool started_hidden, bool timed) noexcept;
[[nodiscard]] bool blocks_boot() noexcept;
[[nodiscard]] bool blocks_title_previews() noexcept;

}  // namespace galaxy::first_boot_host