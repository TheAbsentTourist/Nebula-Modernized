// SPDX-License-Identifier: GPL-3.0-only
// In-process local setting preview recording (blank save, galaxy travel, staged clips). Does not write player settings or saves.
#pragma once

#include "galaxy/ui/preview_recorder.h"

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <string>

namespace galaxy::preview_rec {

inline std::atomic<bool> g_running{false};
[[nodiscard]] inline bool running() noexcept { return g_running.load(std::memory_order_relaxed); }

// Set while staging a clip (apply/warm/record): suppress settings UI and pointer in captured frames.
inline std::atomic<bool> g_hide_scene_overlays{false};

inline std::atomic<bool> g_stop_asked{false};
inline void request_stop() noexcept {
    if (running()) g_stop_asked.store(true, std::memory_order_relaxed);
}
[[nodiscard]] inline bool stopping() noexcept { return g_stop_asked.load(std::memory_order_relaxed); }
void abort_run() noexcept;

struct LiveProgress {
    std::size_t clip_index = 0u;
    std::size_t clip_count = 0u;
    galaxy::ui::preview_recorder::ClipTarget clip;
    std::string line;
    std::uint32_t progress_10000 = 0u;
};

[[nodiscard]] bool live_progress(LiveProgress& out) noexcept;

struct Options {
    bool here = false;  // running game: reset to title and restore player saves when done
    void (*ended)(bool complete) = nullptr;
};

[[nodiscard]] bool start(const Options& options);
[[nodiscard]] bool take_reset() noexcept;
void reset_done() noexcept;

[[nodiscard]] int scene_frame(std::string_view current_stage, char* stage, std::uint32_t capacity, std::int32_t* star);
void scene_started() noexcept;
void note_play(bool play) noexcept;

[[nodiscard]] std::int32_t save_request(int op, std::string_view name, void* buffer, std::uint32_t size,
                                         std::uint32_t* length) noexcept;

[[nodiscard]] galaxy::host::controls::NativeInputScriptOverlay controls(std::uint64_t frame) noexcept;

// Render thread: path for the next backbuffer PPM capture, or empty (consumes the pending path).
[[nodiscard]] std::string capture_ppm_path() noexcept;
// Game thread after wait_picture_files: finish the capture at `ppm_path`.
void finish_capture(const std::filesystem::path& ppm_path) noexcept;

[[nodiscard]] bool holds_menus() noexcept;
// True while a clip is staged for capture: hide host/game settings overlays and the Star Pointer in frames.
[[nodiscard]] inline bool hides_scene_overlays() noexcept {
    return g_hide_scene_overlays.load(std::memory_order_relaxed);
}

void at_exit() noexcept;

#if defined(NEBULA_PREVIEW_RECORDER_RUN_TESTING)
namespace testing {
struct EndedProbe {
    bool running_before_ended = false;
    bool run_mutex_free_in_ended = false;
    bool live_progress_in_ended = true;
    unsigned ended_call_count = 0u;
    bool hold_thread_locked = false;
};
[[nodiscard]] bool probe_abort_unlocks_before_ended(EndedProbe& out) noexcept;
}  // namespace testing
#endif

}  // namespace galaxy::preview_rec