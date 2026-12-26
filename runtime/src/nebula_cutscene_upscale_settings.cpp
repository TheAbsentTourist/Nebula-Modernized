// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/nebula_cutscene_upscale.h"

#include "galaxy/runtime_settings.h"
#include "galaxy/ui/commit_token.h"

namespace galaxy::cutscene_upscale {
namespace {

Mode g_mode = Mode::Off;

}  // namespace

Mode mode() noexcept { return g_mode; }

void sync_from_runtime_settings() noexcept {
    g_mode = static_cast<Mode>(static_cast<std::uint8_t>(galaxy::get_runtime_settings().modernized_cutscene.upscale));
}

void set_mode(const Mode value) noexcept {
    g_mode = value;
    galaxy::RuntimeSettings settings = galaxy::get_runtime_settings();
    settings.modernized_cutscene.upscale = static_cast<galaxy::CutsceneUpscale>(static_cast<std::uint8_t>(value));
    galaxy::set_runtime_settings(settings, NEBULA_ENGINE_CALLER);
    (void)galaxy::save_runtime_settings_to_file();
}

}  // namespace galaxy::cutscene_upscale