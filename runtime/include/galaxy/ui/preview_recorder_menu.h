// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "galaxy/render_api.h"

namespace galaxy::ui::preview_recorder_menu {

using StartFn = bool (*)();

void set_start(StartFn start) noexcept;
[[nodiscard]] bool request_start() noexcept;

void open();
void close() noexcept;
[[nodiscard]] bool up() noexcept;

[[nodiscard]] bool fill(render::NativeSettingsView& view);
[[nodiscard]] bool key(unsigned key, bool was_down, bool accept);

}  // namespace galaxy::ui::preview_recorder_menu