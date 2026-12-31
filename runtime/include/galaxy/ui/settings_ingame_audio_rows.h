// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <string>
#include <string_view>
#include <vector>

// The in-game Audio page is an indexed list (native_settings_row_text tab 3), not audio_page().
// Rows: seven volumes, speakers, sound profile, reverb, headphones, audio defaults.
namespace galaxy::ui {

constexpr unsigned kInGameAudioTab = 3u;
constexpr unsigned kInGameAudioVolumeRows = 7u;
constexpr unsigned kInGameAudioResetRow = 11u;
constexpr unsigned kInGameAudioRowCount = kInGameAudioResetRow + 1u;

// CONTROLS and AUDIO are the indexed in-game pages. AUDIO is MASTER through AUDIO DEFAULTS, not controls_row_count().
inline unsigned ingame_indexed_row_count(unsigned tab, unsigned controls_count) {
    return tab == kInGameAudioTab ? kInGameAudioRowCount : controls_count;
}

inline bool ingame_audio_heading(unsigned) { return false; }

inline bool ingame_audio_is_volume_row(unsigned row) { return row < kInGameAudioVolumeRows; }

struct InGameAudioRow {
    std::string label;
    std::string value;
    bool buttons = false;
    bool heading = false;
};

inline const char* ingame_audio_label(unsigned row) {
    static constexpr const char* kLabels[] = {"MASTER",     "MUSIC",     "SFX",        "VOICE",
                                              "AMBIENCE",  "CUTSCENE",  "WIIMOTE SOUNDS", "SPEAKERS",
                                              "SOUND",     "REVERB",    "HEADPHONES", "AUDIO DEFAULTS"};
    return row < kInGameAudioRowCount ? kLabels[row] : "";
}

inline bool ingame_audio_is_button_row(unsigned row) { return row == kInGameAudioResetRow; }

// Published view rows for the in-game Audio page, as native_settings_view fills them after the "LABEL: VALUE" split.
inline std::vector<InGameAudioRow> ingame_audio_rows() {
    std::vector<InGameAudioRow> rows;
    rows.reserve(kInGameAudioRowCount);
    static constexpr const char* kValues[] = {"100%", "100%", "100%", "100%", "100%", "100%", "0%",
                                              "AUTO", "ENHANCED", "AUTO", "OFF", "RESET"};
    for (unsigned row = 0; row < kInGameAudioRowCount; ++row) {
        InGameAudioRow out;
        out.label = ingame_audio_label(row);
        out.value = kValues[row];
        out.buttons = ingame_audio_is_button_row(row);
        rows.push_back(std::move(out));
    }
    return rows;
}

}  // namespace galaxy::ui
