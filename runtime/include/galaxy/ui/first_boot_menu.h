// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "galaxy/nebula_first_boot.h"
#include "galaxy/render_api.h"

namespace galaxy::ui::first_boot_menu {

inline constexpr const char* kRecommendedHdTexturePackUrl =
    "https://emulationking.com/nintendo/wii/games/supermariogalaxy/texturepacks/cdamjcandrazius/";

using LocalUpscaleFn = void (*)();
void set_local_upscale(LocalUpscaleFn start) noexcept;

void set_stage(first_boot::Stage stage) noexcept;
[[nodiscard]] first_boot::Stage stage() noexcept;

[[nodiscard]] bool up() noexcept;
[[nodiscard]] bool fill(render::NativeSettingsView& view);
[[nodiscard]] bool key(unsigned key, bool was_down, bool accept);

void notify_local_progress(std::string line);
void notify_local_done() noexcept;

}  // namespace galaxy::ui::first_boot_menu