// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <cstdint>
#include <string_view>

namespace galaxy::ui::preview_recording_presence {

// True when a debug input-recording script exists for this setting variant (OFF/ON value).
[[nodiscard]] bool variant_exists(std::string_view setting_key, std::string_view state) noexcept;

// Drop cached answers for every setting (menu open after external edits, tests).
void invalidate_all() noexcept;

// Drop cached answers for one setting key (after erase or a new recording for that key).
void invalidate_setting(std::string_view setting_key) noexcept;

}  // namespace galaxy::ui::preview_recording_presence