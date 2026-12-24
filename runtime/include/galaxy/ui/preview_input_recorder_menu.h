// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "galaxy/render_api.h"
#include "galaxy/ui/preview_recorder.h"

namespace galaxy::ui::preview_input_recorder_menu {

using StartFn = bool (*)(const galaxy::ui::preview_recorder::ClipTarget&);

void set_start(StartFn start) noexcept;
[[nodiscard]] bool request_start(const galaxy::ui::preview_recorder::ClipTarget& target) noexcept;
void open() noexcept;
void close() noexcept;
[[nodiscard]] bool up() noexcept;
bool fill(render::NativeSettingsView& view);
bool key(unsigned key, bool was_down, bool accept = false);
}  // namespace galaxy::ui::preview_input_recorder_menu