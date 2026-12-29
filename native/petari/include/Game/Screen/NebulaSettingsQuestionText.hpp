#pragma once

#include <nebula_game_api.h>

// Question rows in NebulaSettingsMenu.cpp whose mText / mTextOne stay null: fillTexts must take the body from the view
// (NebulaSettingsView::status_text or a dedicated filler) instead of getNumbered on mText.
inline bool nebulaSettingsQuestionBodyFromHostText(u32 status) {
    return status == NEBULA_SETTINGS_STATUS_INPUT_RECORDING;
}

// Statuses that use their own fillTexts branch (not the generic numbered-question path).
inline bool nebulaSettingsQuestionBodyHasDedicatedFill(u32 status) {
    return status == NEBULA_SETTINGS_STATUS_BENCHMARK_RESULTS || status == NEBULA_SETTINGS_STATUS_FIRST_BOOT ||
           status == NEBULA_SETTINGS_STATUS_BENCHMARK_ASK || status == NEBULA_SETTINGS_STATUS_LEAVE ||
           nebulaSettingsQuestionBodyFromHostText(status) || status == NEBULA_SETTINGS_STATUS_HDR_CALIBRATION ||
           status == NEBULA_SETTINGS_STATUS_LICENSE || status == NEBULA_SETTINGS_STATUS_MOD_ABOUT;
}