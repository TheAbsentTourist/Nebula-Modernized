/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

#include "nebula_game_api.h"

#ifdef __cplusplus
extern "C" {
#endif

/* While the Settings list stays visible, the wide layout keeps the inspector pane (title, help, preview). The footer may
   still show a status line (pending changes, applied, restart notices, and so on). Modal screens and questions hide it. */
static inline constexpr int nebula_settings_status_shows_inspector(unsigned status) {
    switch (status) {
    case NEBULA_SETTINGS_STATUS_HELP:
    case NEBULA_SETTINGS_STATUS_CAPTURE_KEY:
    case NEBULA_SETTINGS_STATUS_CAPTURE_PAD:
    case NEBULA_SETTINGS_STATUS_MESSAGE:
    case NEBULA_SETTINGS_STATUS_SAVE_FAILED:
    case NEBULA_SETTINGS_STATUS_PENDING:
    case NEBULA_SETTINGS_STATUS_APPLIED:
    case NEBULA_SETTINGS_STATUS_PREPARING:
    case NEBULA_SETTINGS_STATUS_LANGUAGE_RESTART:
    case NEBULA_SETTINGS_STATUS_MODS_RESTART:
    case NEBULA_SETTINGS_STATUS_GPU_RESTART:
    case NEBULA_SETTINGS_STATUS_RENDERER_RESTART:
        return 1;
    default:
        return 0;
    }
}

#ifdef __cplusplus
}
#endif