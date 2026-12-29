// SPDX-FileCopyrightText: 2026 keepvaibin
// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "galaxy/render_api.h"
#include "galaxy/ui/settings_model.h"
#include <nebula_game_api.h>
#include <cstdint>
#include <string>

namespace galaxy::render {
struct NativeSettingsViewRow;
}

namespace galaxy::ui {

// Host-side NEBULA_SETTINGS_ROW_* flags for one settings model row (svc_settings_view and native_settings_view).
inline std::uint32_t native_settings_row_host_flags(const SettingsRow& row, bool controls_binding_row = false) {
    if (row.heading) {
        return NEBULA_SETTINGS_ROW_HEADING;
    }
    std::uint32_t flags = 0u;
    if (static_cast<bool>(row.change)) {
        flags |= NEBULA_SETTINGS_ROW_CHANGES;
    }
    if ((row.names & 2u) != 0u) {
        flags |= NEBULA_SETTINGS_ROW_NAME;
    }
    if ((row.names & 1u) != 0u) {
        flags |= NEBULA_SETTINGS_ROW_LABEL_NAME;
    }
    const bool button_row = !row.buttons.empty();
    if (button_row) {
        flags |= NEBULA_SETTINGS_ROW_BUTTONS;
    }
    if (row.list == 1u) {
        flags |= NEBULA_SETTINGS_ROW_MOD_OFF;
    } else if (row.list == 2u) {
        flags |= NEBULA_SETTINGS_ROW_MOD_ON;
    }
    if (row.held) {
        flags |= NEBULA_SETTINGS_ROW_HELD;
    }
    if (row.slider_steps != 0u) {
        flags |= NEBULA_SETTINGS_ROW_SLIDER;
    }
    if (row.input || controls_binding_row) {
        flags |= NEBULA_SETTINGS_ROW_BINDING;
    }
    if (row.fault) {
        flags |= NEBULA_SETTINGS_ROW_SHARED;
    }
    if (row.off) {
        flags |= NEBULA_SETTINGS_ROW_OFF;
    }
    if (row.swatch) {
        flags |= NEBULA_SETTINGS_ROW_SWATCH;
    }
    return flags;
}

// Pipe-separated button words for NEBULA_SETTINGS_ROW_BUTTONS (button_row keeps model value in sync; rebuild if empty).
inline std::string native_settings_row_button_value(const SettingsRow& row) {
    if (row.buttons.empty()) {
        return row.value;
    }
    if (!row.value.empty()) {
        return row.value;
    }
    std::string value;
    for (const std::string& word : row.buttons) {
        value += (value.empty() ? "" : "|") + word;
    }
    return value;
}

// Fill one NativeSettingsViewRow from a settings page row (general, graphics, …).
inline void native_settings_view_row_from_settings_row(render::NativeSettingsViewRow& shown, const SettingsRow& row) {
    shown.label = row.label;
    shown.value = native_settings_row_button_value(row);
    shown.heading = row.heading;
    shown.changes = static_cast<bool>(row.change);
    shown.label_name = (row.names & 1u) != 0u;
    shown.name = (row.names & 2u) != 0u;
    shown.mod_list = row.list;
    shown.held = row.held;
    shown.shared = row.fault;
    shown.off = row.off;
    shown.swatch = row.swatch;
    shown.mii = row.mii;
    shown.thumb = row.thumb;
    shown.buttons = !row.buttons.empty();
    shown.inputs = row.input;
    if (row.waiting) {
        shown.value = "PRESS AN INPUT";
    }
}

// Host-side NEBULA_SETTINGS_ROW_* flags from a view row (svc_settings_view).
inline std::uint32_t native_settings_view_row_host_flags(const render::NativeSettingsViewRow& row) {
    if (row.heading) {
        return NEBULA_SETTINGS_ROW_HEADING;
    }
    std::uint32_t flags = 0u;
    if (row.changes) {
        flags |= NEBULA_SETTINGS_ROW_CHANGES;
    }
    if (row.name) {
        flags |= NEBULA_SETTINGS_ROW_NAME;
    }
    if (row.active) {
        flags |= NEBULA_SETTINGS_ROW_ACTIVE;
    }
    if (row.label_name) {
        flags |= NEBULA_SETTINGS_ROW_LABEL_NAME;
    }
    if (row.buttons) {
        flags |= NEBULA_SETTINGS_ROW_BUTTONS;
    }
    if (row.mod_list == 1u) {
        flags |= NEBULA_SETTINGS_ROW_MOD_OFF;
    } else if (row.mod_list == 2u) {
        flags |= NEBULA_SETTINGS_ROW_MOD_ON;
    }
    if (row.held) {
        flags |= NEBULA_SETTINGS_ROW_HELD;
    }
    if (row.slider_steps != 0u) {
        flags |= NEBULA_SETTINGS_ROW_SLIDER;
    }
    if (row.inputs) {
        flags |= NEBULA_SETTINGS_ROW_BINDING;
    }
    if (row.shared) {
        flags |= NEBULA_SETTINGS_ROW_SHARED;
    }
    if (row.changed) {
        flags |= NEBULA_SETTINGS_ROW_CHANGED;
    }
    if (row.off) {
        flags |= NEBULA_SETTINGS_ROW_OFF;
    }
    if (row.swatch) {
        flags |= NEBULA_SETTINGS_ROW_SWATCH;
    }
    return flags;
}

static_assert(NEBULA_SETTINGS_ROW_ACTIVE == 8u, "settings row active flag");
static_assert(NEBULA_SETTINGS_ROW_HEADING == 1u, "settings row heading flag");
static_assert(NEBULA_SETTINGS_ROW_CHANGES == 2u, "settings row changes flag");
static_assert(NEBULA_SETTINGS_ROW_NAME == 4u, "settings row value-name flag");
static_assert(NEBULA_SETTINGS_ROW_LABEL_NAME == 16u, "settings row label-name flag");
static_assert(NEBULA_SETTINGS_ROW_BUTTONS == 32u, "settings row buttons flag");
static_assert(NEBULA_SETTINGS_ROW_MOD_OFF == 64u, "settings row mod-off flag");
static_assert(NEBULA_SETTINGS_ROW_MOD_ON == 128u, "settings row mod-on flag");
static_assert(NEBULA_SETTINGS_ROW_HELD == 256u, "settings row held flag");
static_assert(NEBULA_SETTINGS_ROW_SLIDER == 512u, "settings row slider flag");
static_assert(NEBULA_SETTINGS_ROW_BINDING == 1024u, "settings row binding flag");
static_assert(NEBULA_SETTINGS_ROW_SHARED == 2048u, "settings row shared flag");
static_assert(NEBULA_SETTINGS_ROW_CHANGED == 4096u, "settings row changed flag");
static_assert(NEBULA_SETTINGS_ROW_OFF == 8192u, "settings row off flag");
static_assert(NEBULA_SETTINGS_ROW_SWATCH == 16384u, "settings row swatch flag");

static_assert(static_cast<unsigned>(render::NativeSettingsStatus::Help) == NEBULA_SETTINGS_STATUS_HELP,
              "settings status Help");
static_assert(static_cast<unsigned>(render::NativeSettingsStatus::PreviewRecording) == NEBULA_SETTINGS_STATUS_PREVIEW_RECORDING,
              "settings status PreviewRecording");
static_assert(static_cast<unsigned>(render::NativeSettingsStatus::InputRecording) == NEBULA_SETTINGS_STATUS_INPUT_RECORDING,
              "settings status InputRecording");
static_assert(static_cast<unsigned>(render::NativeSettingsStatus::FirstBoot) == NEBULA_SETTINGS_STATUS_FIRST_BOOT,
              "settings status FirstBoot");
static_assert(static_cast<unsigned>(render::NativeSettingsStatus::ModResetAsk) == NEBULA_SETTINGS_STATUS_MOD_RESET_ASK,
              "settings status ModResetAsk");
static_assert(static_cast<unsigned>(render::NativeSettingsStatus::ModColor) == NEBULA_SETTINGS_STATUS_MOD_COLOR,
              "settings status ModColor");

}  // namespace galaxy::ui