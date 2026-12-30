// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/preview_recorder_run.h"

#include "galaxy/atomic_file.h"
#include "galaxy/progress_eta_tracks.h"
#include "galaxy/preview_scene_pose.h"
#include "galaxy/render/galaxy_select.h"
#include "galaxy/benchmark_cover.h"
#include "galaxy/memory_saves.h"
#include "galaxy/platform_time.h"
#include "galaxy/render/galaxy_select.h"
#include "galaxy/render/host_window.h"
#include "galaxy/render/render_config.h"
#include "galaxy/render/renderer_common.h"
#include "galaxy/render/texture_pack.h"
#include "galaxy/render_api.h"
#include "galaxy/runtime_settings.h"
#include "nebula_game_api.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#if defined(NEBULA_PREVIEW_RECORDER_RUN_TESTING)
#include <atomic>
#include <chrono>
#include <thread>
#endif

namespace galaxy::preview_rec {
namespace {

using galaxy::ui::preview_recorder::ClipScript;
using galaxy::ui::preview_recorder::ManifestStatus;
using galaxy::ui::preview_recorder::kCaptureHeight;
using galaxy::ui::preview_recorder::kCaptureStepInterval;
using galaxy::ui::preview_recorder::kCaptureWidth;
using galaxy::ui::preview_recorder::kFramesPerClip;
using galaxy::ui::preview_recorder::kRecordStageId;
using galaxy::ui::preview_recorder::kRecordStageScenario;

constexpr std::uint32_t kTitleFrames = 90u;
constexpr std::uint32_t kWarmFrames = 45u;
constexpr std::uint32_t kApplySettleFrames = 30u;
constexpr std::uint32_t kArriveFrames = 1200u;
constexpr std::uint32_t kPlayWaitFrames = 2400u;
constexpr std::int64_t kCoverNs = 300'000'000;
constexpr std::int64_t kArriveTimeoutNs = 90'000'000'000;

enum class Phase : unsigned {
    Reset,
    Title,
    Travel,
    Arrive,
    ApplyStart,
    Warm,
    Record,
    NextClip,
    Done,
    Failed
};

struct Run {
    Options options;
    Phase phase = Phase::Reset;
    std::uint32_t phase_frames = 0u;
    std::vector<ClipScript> clips;
    std::size_t clip_index = 0u;
    std::uint32_t record_frame = 0u;
    std::uint32_t captured_frames = 0u;
    bool arrived = false;
    std::int64_t arrive_start_ns = 0;
    bool configured = false;
    bool settings_held = false;
    render::RenderConfig chosen{};
    RuntimeSettings runtime{};
    MemorySaves saves;
    std::uint32_t cover_to = 255u;
    std::int64_t cover_ns = 0;
    std::string failure;
    std::filesystem::path active_clip_dir;
    std::filesystem::path pending_ppm;
    unsigned pending_frame_index = 0u;
};

Run g_run;
std::mutex g_mutex;
std::mutex g_capture_mutex;
std::atomic<bool> g_here{false};
std::atomic<bool> g_play{false};
std::atomic<std::uint32_t> g_resets_asked{0u};
std::atomic<bool> g_ending{false};
std::atomic<bool> g_finishing{false};
std::atomic<std::uint32_t> g_progress_shown{0u};
std::string g_capture_path;

void log_phase(const char* text) noexcept {
    std::fprintf(stderr, "[preview_rec] %s\n", text);
    std::fflush(stderr);
}

std::int64_t steady_ns() noexcept {
    return static_cast<std::int64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
}

std::uint32_t cover_at(const Run& r, std::int64_t now) noexcept {
    if (r.cover_to >= 255u) return 255u;
    const std::int64_t elapsed = now - r.cover_ns;
    if (elapsed >= kCoverNs) return r.cover_to;
    const float t = static_cast<float>(elapsed) / static_cast<float>(kCoverNs);
    return static_cast<std::uint32_t>(255.0f + (static_cast<float>(r.cover_to) - 255.0f) * t);
}

std::string utc_now_iso8601() noexcept {
    const std::time_t now = std::time(nullptr);
    std::tm utc{};
#if defined(_WIN32)
    gmtime_s(&utc, &now);
#else
    gmtime_r(&now, &utc);
#endif
    char text[32]{};
    std::strftime(text, sizeof(text), "%Y-%m-%dT%H:%M:%SZ", &utc);
    return text;
}

void hold_settings() {
    if (g_run.settings_held) return;
    g_run.settings_held = true;
    g_run.chosen = render::get_render_config_chosen();
    render::RenderConfig cfg = g_run.chosen;
    cfg.frame_generation = 0u;
    render::apply_benchmark_presenting(cfg);
    render::set_render_config(cfg);
    g_run.runtime = get_runtime_settings();
}

void apply_clip_settings(const ClipScript& clip) {
    RuntimeSettings settings = g_run.runtime;
    galaxy::ui::preview_recorder::apply_movement_toggle(settings, clip.target);
    set_runtime_settings(settings);
}

bool write_manifest(ManifestStatus status) noexcept {
    const std::filesystem::path path = galaxy::ui::preview_recorder::manifest_path();
    if (path.empty()) return false;
    const std::string json = galaxy::ui::preview_recorder::write_manifest_json(status, utc_now_iso8601());
    return galaxy::io::write_file_atomically(path, json);
}

void remove_tree(const std::filesystem::path& dir) noexcept {
    std::error_code error;
    if (!dir.empty()) std::filesystem::remove_all(dir, error);
}

void cleanup_staging() noexcept { remove_tree(galaxy::ui::preview_recorder::staging_root()); }

bool promote_clip(const std::filesystem::path& staging, const std::filesystem::path& final_dir) noexcept {
    std::error_code error;
    if (staging.empty() || final_dir.empty()) return false;
    if (std::filesystem::exists(final_dir, error)) {
        std::filesystem::remove_all(final_dir, error);
        error.clear();
    }
    std::filesystem::create_directories(final_dir.parent_path(), error);
    std::filesystem::rename(staging, final_dir, error);
    return !error;
}

void reset_run(Run& r) noexcept {
    g_hide_scene_overlays.store(false, std::memory_order_release);
    r.options = {};
    r.phase = Phase::Reset;
    r.phase_frames = 0u;
    r.clips.clear();
    r.clip_index = 0u;
    r.record_frame = 0u;
    r.captured_frames = 0u;
    r.arrived = false;
    r.arrive_start_ns = 0;
    r.configured = false;
    r.settings_held = false;
    r.chosen = {};
    r.runtime = {};
    r.saves.clear();
    r.cover_to = 255u;
    r.cover_ns = 0;
    r.failure.clear();
    r.active_clip_dir.clear();
    r.pending_ppm.clear();
    r.pending_frame_index = 0u;
}

void finish_capture_locked(Run& r, const std::filesystem::path& ppm_path) noexcept {
    if (!running() || r.phase != Phase::Record) return;
    if (ppm_path != r.pending_ppm) return;
    unsigned w = 0u;
    unsigned h = 0u;
    std::vector<std::uint8_t> rgb;
    if (!galaxy::ui::preview_recorder::read_ppm_rgb_file(ppm_path, w, h, rgb)) {
        std::error_code error;
        std::filesystem::remove(ppm_path, error);
        r.pending_ppm.clear();
        {
            const std::lock_guard<std::mutex> capture(g_capture_mutex);
            g_capture_path.clear();
        }
        return;
    }
    std::vector<std::uint8_t> rgba;
    if (!galaxy::ui::preview_recorder::downscale_rgb_to_rgba(rgb.data(), w, h, rgba, kCaptureWidth, kCaptureHeight)) {
        std::error_code error;
        std::filesystem::remove(ppm_path, error);
        r.pending_ppm.clear();
        {
            const std::lock_guard<std::mutex> capture(g_capture_mutex);
            g_capture_path.clear();
        }
        return;
    }
    const std::filesystem::path png =
        galaxy::ui::preview_recorder::frame_png_path(r.active_clip_dir, r.pending_frame_index);
    if (galaxy::render::write_png(png, kCaptureWidth, kCaptureHeight, rgba.data())) {
        ++r.captured_frames;
    }
    std::error_code error;
    std::filesystem::remove(ppm_path, error);
    r.pending_ppm.clear();
    {
        const std::lock_guard<std::mutex> capture(g_capture_mutex);
        g_capture_path.clear();
    }
}

void drain_capture(Run& r) {
    if (r.pending_ppm.empty()) return;
    render::wait_picture_files();
    std::error_code error;
    if (std::filesystem::is_regular_file(r.pending_ppm, error)) {
        finish_capture_locked(r, r.pending_ppm);
    }
}

std::uint32_t clip_phase_progress_10000(const Run& r) noexcept {
    if (r.clips.empty()) {
        return 0u;
    }
    switch (r.phase) {
    case Phase::Done:
        return 10000u;
    case Phase::NextClip:
        return 10000u;
    case Phase::Record: {
        const ClipScript& clip = r.clips[std::min(r.clip_index, r.clips.size() - 1u)];
        const std::uint32_t duration = std::max(clip.duration_frames, 1u);
        return std::min(10000u, r.record_frame * 10000u / duration);
    }
    case Phase::Warm:
    case Phase::ApplyStart:
        return 6000u;
    case Phase::Arrive:
    case Phase::Travel:
        return 2500u;
    case Phase::Title:
        return 1000u;
    case Phase::Reset:
    case Phase::Failed:
        break;
    }
    return 0u;
}

std::uint32_t overall_progress_10000(const Run& r) noexcept {
    if (r.clips.empty()) {
        return 0u;
    }
    const std::size_t count = r.clips.size();
    const std::size_t index = std::min(r.clip_index, count - 1u);
    const std::uint64_t raw = index * 10000u + clip_phase_progress_10000(r);
    return static_cast<std::uint32_t>(std::min(raw / count, static_cast<std::uint64_t>(10000u)));
}

void begin_clip(Run& r) {
    const ClipScript& clip = r.clips[r.clip_index];
    apply_clip_settings(clip);
    galaxy::ui::preview_recorder::apply_scene_pose(clip);
    r.active_clip_dir = galaxy::ui::preview_recorder::clip_staging_dir(clip.target.setting_key, clip.target.state);
    remove_tree(r.active_clip_dir);
    std::error_code error;
    std::filesystem::create_directories(r.active_clip_dir, error);
    std::ofstream fps(r.active_clip_dir / "fps.txt");
    fps << galaxy::ui::preview_recorder::kCaptureFps;
    r.record_frame = 0u;
    r.captured_frames = 0u;
    r.pending_ppm.clear();
    {
        const std::lock_guard<std::mutex> capture(g_capture_mutex);
        g_capture_path.clear();
    }
    g_hide_scene_overlays.store(true, std::memory_order_release);
    galaxy::render::request_native_settings_close();
    r.phase = Phase::ApplyStart;
    r.phase_frames = 0u;
    log_phase("apply start pose");
}

struct FinishTail {
    void (*ended)(bool) = nullptr;
    bool complete = false;
    const char* log = nullptr;
};

FinishTail finish_run_prepare(bool complete) {
    FinishTail tail{};
    if (g_finishing.exchange(true, std::memory_order_acq_rel)) {
        return tail;
    }
    if (g_run.settings_held) {
        render::set_render_config(g_run.chosen);
        set_runtime_settings(g_run.runtime);
        g_run.settings_held = false;
    }
    if (complete) {
        write_manifest(ManifestStatus::Complete);
        cleanup_staging();
    } else if (stopping()) {
        write_manifest(ManifestStatus::Skipped);
        cleanup_staging();
    } else {
        write_manifest(ManifestStatus::Failed);
        cleanup_staging();
    }
    galaxy::bench::g_cover_level.store(0u, std::memory_order_relaxed);
    galaxy::preview_scene_pose::clear();
    tail.ended = g_run.options.ended;
    tail.complete = complete;
    tail.log = complete ? "done" : stopping() ? "skipped" : "failed";
    const bool here = g_run.options.here;
    g_hide_scene_overlays.store(false, std::memory_order_release);
    g_running.store(false, std::memory_order_release);
    const std::uint32_t final_progress =
        complete ? 10000u : std::max(g_progress_shown.load(std::memory_order_relaxed), overall_progress_10000(g_run));
    progress_eta_tracks::on_preview_recording_progress(final_progress, true);
    g_progress_shown.store(0u, std::memory_order_relaxed);
    {
        const std::lock_guard<std::mutex> capture(g_capture_mutex);
        g_capture_path.clear();
    }
    if (here) {
        g_ending.store(true, std::memory_order_release);
        g_resets_asked.fetch_add(1u, std::memory_order_release);
    } else {
        render::host_window::quit_request.store(true, std::memory_order_release);
    }
    g_finishing.store(false, std::memory_order_release);
    return tail;
}

void finish_run_invoke(const FinishTail& tail) {
    if (tail.ended != nullptr) {
        tail.ended(tail.complete);
    }
    if (tail.log != nullptr) {
        log_phase(tail.log);
    }
}

void finish_run(std::unique_lock<std::mutex>& lock, bool complete) {
    const FinishTail tail = finish_run_prepare(complete);
    if (tail.log == nullptr) {
        return;
    }
    lock.unlock();
    finish_run_invoke(tail);
}

}  // namespace

void abort_run() noexcept {
    if (!running()) {
        return;
    }
    try {
        std::unique_lock<std::mutex> lock(g_mutex);
        if (!g_running.load(std::memory_order_relaxed) ||
            g_finishing.load(std::memory_order_acquire)) {
            return;
        }
        g_stop_asked.store(true, std::memory_order_relaxed);
        finish_run(lock, false);
    } catch (...) {
    }
}

bool live_progress(LiveProgress& out) noexcept {
    if (!running()) return false;
    const std::lock_guard<std::mutex> lock(g_mutex);
    if (g_run.clips.empty()) return false;
    out.clip_index = std::min(g_run.clip_index, g_run.clips.size() - 1u);
    out.clip_count = g_run.clips.size();
    out.clip = g_run.clips[out.clip_index].target;
    out.line = galaxy::ui::preview_recorder::progress_line(out.clip_index, out.clip_count, out.clip);
    const std::uint32_t measured = overall_progress_10000(g_run);
    const std::uint32_t shown =
        std::max(g_progress_shown.load(std::memory_order_relaxed), std::max(measured, g_run.phase == Phase::Done ? 10000u : 0u));
    g_progress_shown.store(shown, std::memory_order_relaxed);
    out.progress_10000 = shown;
    progress_eta_tracks::on_preview_recording_progress(shown, g_run.phase == Phase::Done);
    return true;
}

bool start(const Options& options) {
    const std::lock_guard<std::mutex> lock(g_mutex);
    if (running()) {
        log_phase("start rejected: already running");
        return false;
    }
    if (galaxy::ui::preview_recorder::manifest_path().empty()) {
        log_phase("start rejected: previews folder unavailable");
        return false;
    }
    reset_run(g_run);
    g_run.options = options;
    g_run.clips = galaxy::ui::preview_recorder::load_clip_suite();
    if (g_run.clips.empty()) {
        log_phase("start rejected: no preview clips configured");
        return false;
    }
  g_run.cover_to = 255u;
    g_run.cover_ns = steady_ns();
    galaxy::bench::g_cover_level.store(255u, std::memory_order_relaxed);
    g_stop_asked.store(false, std::memory_order_relaxed);
    g_finishing.store(false, std::memory_order_relaxed);
    g_progress_shown.store(0u, std::memory_order_relaxed);
    progress_eta_tracks::reset_preview_recording();
    g_here.store(options.here, std::memory_order_relaxed);
    g_running.store(true, std::memory_order_release);
    if (options.here) {
        hold_settings();
        g_run.phase = Phase::Reset;
        g_resets_asked.store(1u, std::memory_order_release);
    } else {
        g_run.phase = Phase::Title;
    }
    g_run.saves.clear();
    cleanup_staging();
    std::fprintf(stderr, "[preview_rec] %zu clips (%s)\n", g_run.clips.size(), options.here ? "in game" : "from boot");
    std::fflush(stderr);
    return true;
}

bool take_reset() noexcept {
    std::uint32_t asked = g_resets_asked.load(std::memory_order_acquire);
    while (asked != 0u) {
        if (g_resets_asked.compare_exchange_weak(asked, asked - 1u, std::memory_order_acq_rel)) return true;
    }
    return false;
}

void reset_done() noexcept {
    try {
        const std::lock_guard<std::mutex> lock(g_mutex);
        if (!g_run.options.here) return;
        if (running() && g_run.phase == Phase::Reset) {
            g_run.phase = Phase::Title;
            g_run.phase_frames = 0u;
            return;
        }
        if (!g_ending.exchange(false, std::memory_order_acq_rel)) return;
    } catch (...) {
    }
}

int scene_frame(std::string_view current_stage, char* stage, std::uint32_t capacity, std::int32_t* star) {
    if (!running()) return NEBULA_GALAXY_TRAVEL_NONE;
    std::unique_lock<std::mutex> lock(g_mutex);
    if (!g_running.load(std::memory_order_relaxed) || g_finishing.load(std::memory_order_acquire)) {
        return NEBULA_GALAXY_TRAVEL_NONE;
    }
    Run& r = g_run;
    if (!r.configured) {
        r.configured = true;
        hold_settings();
        RuntimeSettings settings = r.runtime;
        settings.focus_loss = FocusLoss::KeepRunning;
        settings.show_fps = ShowFps::Off;
        set_runtime_settings(settings);
    }
    if (r.phase == Phase::Done || r.phase == Phase::Failed) return NEBULA_GALAXY_TRAVEL_NONE;
    if (stopping()) {
        finish_run(lock, false);
        return NEBULA_GALAXY_TRAVEL_NONE;
    }
    const std::int64_t now = steady_ns();
    ++r.phase_frames;
    galaxy::bench::g_cover_level.store(cover_at(r, now), std::memory_order_relaxed);

    switch (r.phase) {
    case Phase::Reset:
        break;
    case Phase::Title:
        if (r.phase_frames >= kTitleFrames) {
            r.phase = Phase::Travel;
            r.phase_frames = 0u;
        }
        break;
    case Phase::Travel: {
        const ClipScript& clip = r.clips.empty() ? ClipScript{} : r.clips[r.clip_index];
        const char* stage_id = clip.scene.stage_id.empty() ? kRecordStageId : clip.scene.stage_id.c_str();
        const std::size_t len = std::strlen(stage_id);
        if (capacity <= len) {
            r.failure = "stage buffer too small";
            r.phase = Phase::Failed;
            finish_run(lock, false);
            return NEBULA_GALAXY_TRAVEL_NONE;
        }
        std::memcpy(stage, stage_id, len + 1u);
        if (star != nullptr) {
            *star = clip.scene.grand_stars ? static_cast<std::int32_t>(clip.scene.grand_count)
                                           : static_cast<std::int32_t>(clip.scene.scenario);
        }
        r.phase = Phase::Arrive;
        r.phase_frames = 0u;
        r.arrived = false;
        r.arrive_start_ns = now;
        log_phase("travel");
        return clip.scene.grand_stars ? NEBULA_GALAXY_TRAVEL_GRAND_STARS : NEBULA_GALAXY_TRAVEL_STAGE;
    }
    case Phase::Arrive:
        if (r.arrived && g_play.load(std::memory_order_relaxed)) {
            r.cover_to = 0u;
            r.cover_ns = now;
            log_phase("arrive");
            begin_clip(r);
        } else if (!r.arrived) {
            const char* want = r.clips.empty() ? kRecordStageId : r.clips[r.clip_index].scene.stage_id.c_str();
            if (current_stage == want) {
                r.arrived = true;
            } else if (r.phase_frames >= kArriveFrames || now - r.arrive_start_ns >= kArriveTimeoutNs) {
                r.failure = "stage did not arrive";
                r.phase = Phase::Failed;
                finish_run(lock, false);
            }
        } else if (r.phase_frames >= kPlayWaitFrames) {
            r.failure = "play not reached";
            r.phase = Phase::Failed;
            finish_run(lock, false);
        }
        break;
    case Phase::ApplyStart:
        if (r.phase_frames >= kApplySettleFrames) {
            r.phase = Phase::Warm;
            r.phase_frames = 0u;
            log_phase("warm");
        }
        break;
    case Phase::Warm:
        if (r.phase_frames >= kWarmFrames) {
            r.phase = Phase::Record;
            r.phase_frames = 0u;
            r.record_frame = 0u;
            log_phase("record");
        }
        break;
    case Phase::Record: {
        drain_capture(r);
        ++r.record_frame;
        const bool capture_tick = (r.record_frame % kCaptureStepInterval) == 0u;
        if (capture_tick && r.captured_frames < kFramesPerClip && r.pending_ppm.empty()) {
            r.pending_frame_index = r.captured_frames + 1u;
            r.pending_ppm = r.active_clip_dir / (".capture_" + std::to_string(r.pending_frame_index) + ".ppm");
            {
                const std::lock_guard<std::mutex> capture(g_capture_mutex);
                g_capture_path = r.pending_ppm.string();
            }
        }
        if (r.record_frame >= r.clips[r.clip_index].duration_frames) {
            drain_capture(r);
            {
                const std::lock_guard<std::mutex> capture(g_capture_mutex);
                g_capture_path.clear();
            }
            r.phase = Phase::NextClip;
            r.phase_frames = 0u;
        }
        break;
    }
    case Phase::NextClip: {
        const std::filesystem::path final_dir =
            galaxy::ui::preview_recorder::clip_final_dir(r.clips[r.clip_index].target.setting_key, r.clips[r.clip_index].target.state);
        if (!promote_clip(r.active_clip_dir, final_dir)) {
            r.failure = "could not publish clip";
            r.phase = Phase::Failed;
            finish_run(lock, false);
            break;
        }
        ++r.clip_index;
        if (r.clip_index >= r.clips.size()) {
            r.phase = Phase::Done;
            finish_run(lock, true);
        } else {
            begin_clip(r);
        }
        break;
    }
    case Phase::Done:
    case Phase::Failed:
        break;
    }
    return NEBULA_GALAXY_TRAVEL_NONE;
}

void scene_started() noexcept {
    const std::lock_guard<std::mutex> lock(g_mutex);
    if (g_run.phase == Phase::Arrive) g_run.arrived = true;
}

void note_play(bool play) noexcept { g_play.store(play, std::memory_order_relaxed); }

std::int32_t save_request(int op, std::string_view name, void* buffer, std::uint32_t size, std::uint32_t* length) noexcept {
    const std::lock_guard<std::mutex> lock(g_mutex);
    return g_run.saves.request(op, name, buffer, size, length);
}

galaxy::host::controls::NativeInputScriptOverlay controls(const std::uint64_t /*frame*/) noexcept {
    if (!running()) return {};
    const std::lock_guard<std::mutex> lock(g_mutex);
    if (g_run.clip_index >= g_run.clips.size() || g_run.phase != Phase::Record) return {};
    const std::uint32_t local = g_run.record_frame;
    return galaxy::ui::preview_recorder::sample_script(g_run.clips[g_run.clip_index], local);
}

std::string capture_ppm_path() noexcept {
    const std::lock_guard<std::mutex> lock(g_capture_mutex);
    return std::exchange(g_capture_path, std::string{});
}

void finish_capture(const std::filesystem::path& ppm_path) noexcept {
    const std::lock_guard<std::mutex> lock(g_mutex);
    finish_capture_locked(g_run, ppm_path);
}

bool holds_menus() noexcept {
    if (!running()) return false;
    const std::lock_guard<std::mutex> lock(g_mutex);
    return g_run.phase == Phase::Reset || g_run.phase == Phase::Title || g_run.phase == Phase::Travel ||
           g_run.phase == Phase::Arrive;
}

void at_exit() noexcept {
    if (!running()) return;
    try {
        std::unique_lock<std::mutex> lock(g_mutex);
        if (!g_running.load(std::memory_order_relaxed) ||
            g_finishing.load(std::memory_order_acquire)) {
            return;
        }
        g_stop_asked.store(true, std::memory_order_relaxed);
        finish_run(lock, false);
    } catch (...) {
    }
}

#if defined(NEBULA_PREVIEW_RECORDER_RUN_TESTING)
namespace testing {
namespace {

EndedProbe* g_probe_out = nullptr;
std::atomic<unsigned> g_ended_call_count{0u};

void probe_preview_rec_ended(bool /*complete*/) noexcept {
    if (g_probe_out != nullptr) {
        g_probe_out->running_before_ended = running();
        g_probe_out->run_mutex_free_in_ended = g_mutex.try_lock();
        if (g_probe_out->run_mutex_free_in_ended) {
            g_mutex.unlock();
        }
        LiveProgress progress;
        g_probe_out->live_progress_in_ended = live_progress(progress);
    }
    g_ended_call_count.fetch_add(1u, std::memory_order_relaxed);
    abort_run();
}

}  // namespace

bool probe_abort_unlocks_before_ended(EndedProbe& out) noexcept {
    out = {};
    if (running()) {
        return false;
    }
    g_probe_out = &out;
    g_ended_call_count.store(0u, std::memory_order_relaxed);
    Options options;
    options.here = false;
    options.ended = probe_preview_rec_ended;
    if (!start(options)) {
        g_probe_out = nullptr;
        return false;
    }
    std::thread hold_run_mutex([&out]() {
        std::lock_guard<std::mutex> lock(g_mutex);
        out.hold_thread_locked = true;
        std::this_thread::sleep_for(std::chrono::milliseconds{30});
    });
    abort_run();
    hold_run_mutex.join();
    out.ended_call_count = g_ended_call_count.load(std::memory_order_acquire);
    g_probe_out = nullptr;
    return out.ended_call_count == 1u && !out.running_before_ended && out.run_mutex_free_in_ended &&
           !out.live_progress_in_ended;
}

}  // namespace testing
#endif

}  // namespace galaxy::preview_rec