// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "galaxy/ui/settings_model.h"
#include "galaxy/runtime_settings.h"
#include <vector>

namespace galaxy::ui {

std::vector<SettingsRow> audio_page(const RuntimeSettings& runtime, RuntimeSettings& draft);

}  // namespace galaxy::ui