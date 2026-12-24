// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/ui/settings_audio_page.h"
#include "galaxy/speaker_law.h"
#include <cmath>

namespace galaxy::ui {
namespace {

SettingsRow volume_row(std::string label, float RuntimeAudioSettings::*field, RuntimeSettings& draft, const char* help) {
    SettingsRow row{std::move(label), percent_text(draft.audio.*field),
                    [&draft, field](RenderConfig&, int delta) {
                        if (delta == 0) return;
                        draft.audio.*field = step_gain(draft.audio.*field, delta);
                    },
                    help};
    row.slider_steps = 40u;
    row.slider_at = static_cast<std::uint16_t>(std::lround(draft.audio.*field * 20.0f));
    return row;
}

}  // namespace

std::vector<SettingsRow> audio_page(const RuntimeSettings& runtime, RuntimeSettings& draft) {
    std::vector<SettingsRow> rows;
    rows.push_back({"VOLUMES", {}, nullptr, {}, true});
    rows.push_back(volume_row("MASTER", &RuntimeAudioSettings::master, draft, "OVERALL LOUDNESS OF EVERY MIXED SOUND"));
    rows.push_back(volume_row("MUSIC", &RuntimeAudioSettings::music, draft, "BACKGROUND MUSIC IN LEVELS AND GALAXIES"));
    rows.push_back(volume_row("SFX", &RuntimeAudioSettings::sfx, draft, "JUMPS, COLLECTS, HITS AND OTHER GAME SOUNDS"));
    rows.push_back(volume_row("VOICE", &RuntimeAudioSettings::voice, draft, "DIALOGUE FROM LUMA, ROSALINA AND OTHER SPEAKERS"));
    rows.push_back(volume_row("AMBIENCE", &RuntimeAudioSettings::ambience, draft, "WIND, WATER AND OTHER ENVIRONMENTAL LOOPS"));
    rows.push_back(volume_row("CUTSCENE", &RuntimeAudioSettings::cutscene, draft, "PRE-RENDERED CUTSCENE AND BRIEFING AUDIO"));
    rows.push_back(volume_row("WIIMOTE SOUNDS", &RuntimeAudioSettings::wiimote_speaker, draft,
                               "SOUNDS PLAYED THROUGH A CONNECTED WIIMOTE SPEAKER"));
    rows.push_back({"OUTPUT", {}, nullptr, {}, true});
    const auto speakers_value = [](SpeakerChoice choice) {
        switch (choice) {
        case SpeakerChoice::Mono: return "MONO";
        case SpeakerChoice::Stereo: return "STEREO";
        case SpeakerChoice::Encoded: return "ENCODED STEREO";
        case SpeakerChoice::Layout31: return "3.1";
        case SpeakerChoice::Layout51: return "5.1";
        case SpeakerChoice::Layout71: return "7.1";
        default: return "AUTO";
        }
    };
    rows.push_back({"SPEAKERS", speakers_value(runtime.audio.speakers),
                    [&draft](RenderConfig&, int delta) {
                        if (delta == 0) return;
                        draft.audio.speakers =
                            galaxy::audio::next_offered_speakers(draft.audio.speakers, delta, galaxy::audio::device_speakers());
                    },
                    "OUTPUT LAYOUT MATCHED TO YOUR DEVICE; AUTO USES WHAT IT REPORTS"});
    rows.push_back({"ACTIONS", {}, nullptr, {}, true});
    rows.push_back(button_row("RESET AUDIO", {"RESET"},
                              [&draft](RenderConfig&, unsigned) { draft.audio = RuntimeAudioSettings{}; },
                              "RESTORES EVERY VOLUME AND SPEAKER CHOICE WHEN YOU APPLY"));
    return rows;
}

}  // namespace galaxy::ui