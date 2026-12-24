// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "galaxy/ui/preview_recorder.h"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <string>

namespace galaxy::preview_input_rec {

inline std::atomic<bool> g_running{false};
[[nodiscard]] inline bool running() noexcept { return g_running.load(std::memory_order_relaxed); }

struct Options {
    galaxy::ui::preview_recorder::ClipTarget target;
    void (*ended)(bool saved) = nullptr;
};

[[nodiscard]] bool start(const Options& options);
[[nodiscard]] bool take_reset() noexcept;
void reset_done() noexcept;
void request_stop() noexcept;
void abort_run() noexcept;

[[nodiscard]] int scene_frame(std::string_view current_stage, char* stage, std::uint32_t capacity, std::int32_t* star);
void scene_started() noexcept;
void note_play(bool play) noexcept;
[[nodiscard]] std::int32_t save_request(int op, std::string_view name, void* buffer, std::uint32_t size,
                                        std::uint32_t* length) noexcept;

// While true, gameplay sticks/buttons/look reach the scene (settings overlay may stay visible).
[[nodiscard]] bool gameplay_input_active() noexcept;
// Overlay Close offers Save (true) during input capture, Skip (false) while loading/positioning.
[[nodiscard]] bool overlay_offers_save() noexcept;
// Position phase: the player may confirm to start clip + input capture (controller A / keyboard).
[[nodiscard]] bool overlay_can_begin_record() noexcept;
void request_begin_record() noexcept;
// L3+R3 (both stick clicks together) while gameplay reaches the scene during positioning or recording.
void poll_recorder_hotkeys(const std::uint32_t* pad_button_words, std::size_t pad_count) noexcept;
void note_player_input(float stick_x, float stick_y, std::uint32_t buttons, float look_x, float look_y, bool has_look) noexcept;
[[nodiscard]] bool live_status(std::string& line) noexcept;
// NebulaSettingsMenu question variant: 0 position, 1 recording, 2 saving pose.
[[nodiscard]] int overlay_status_number() noexcept;
// True while inputs are captured without the settings overlay or Star Pointer (same flag as preview clip capture).
[[nodiscard]] bool hides_scene_overlays() noexcept;

[[nodiscard]] std::string capture_ppm_path() noexcept;
void finish_capture(const std::filesystem::path& ppm_path) noexcept;
[[nodiscard]] bool holds_menus() noexcept;

}  // namespace galaxy::preview_input_rec

#if defined(NEBULA_PREVIEW_RECORDER_RUN_TESTING)
namespace galaxy::preview_rec::testing {
struct EndedProbe;
}
namespace galaxy::preview_input_rec::testing {
[[nodiscard]] bool probe_abort_unlocks_before_ended(::galaxy::preview_rec::testing::EndedProbe& out) noexcept;
}
#endif

#if defined(NEBULA_PREVIEW_INPUT_REC_TESTING)
namespace galaxy::preview_input_rec::testing {
enum class Phase : unsigned { Reset, Title, Travel, Arrive, Position, CapturePose, Record, Done };
[[nodiscard]] Phase current_phase() noexcept;
void testing_set_phase(Phase phase) noexcept;
void testing_set_captured_frames(unsigned count) noexcept;
void testing_add_script_keyframe() noexcept;
void testing_begin_clip_capture() noexcept;
[[nodiscard]] bool testing_try_save_recording() noexcept;
[[nodiscard]] bool testing_staging_has_files() noexcept;
[[nodiscard]] bool testing_begin_record_asked() noexcept;
[[nodiscard]] bool testing_stop_requested() noexcept;
}  // namespace galaxy::preview_input_rec::testing
#endif