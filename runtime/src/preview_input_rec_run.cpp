// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/preview_input_rec_run.h"

#include "galaxy/atomic_file.h"
#include "galaxy/benchmark_cover.h"
#include "galaxy/memory_saves.h"
#include "galaxy/preview_scene_pose.h"
#include "galaxy/preview_recorder_run.h"
#include "galaxy/render/render_config.h"
#include "galaxy/render/renderer_common.h"
#include "galaxy/render/texture_pack.h"
#include "galaxy/render_api.h"
#include "galaxy/runtime_settings.h"
#include "galaxy/ui/preview_recorder.h"
#include "galaxy/input_bindings.h"
#include "nebula_game_api.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <array>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#if defined(NEBULA_PREVIEW_RECORDER_RUN_TESTING)
#include <atomic>
#include <chrono>
#include <thread>
#endif

namespace galaxy::preview_input_rec {
namespace {

using galaxy::ui::preview_recorder::kCaptureHeight;
using galaxy::ui::preview_recorder::kCaptureStepInterval;
using galaxy::ui::preview_recorder::kCaptureWidth;

enum class Phase : unsigned { Reset, Title, Travel, Arrive, Position, CapturePose, Record, Done };

struct State {
    Options options;
    Phase phase = Phase::Travel;
    std::uint32_t phase_frames = 0u;
    galaxy::ui::preview_recorder::ClipScript script;
    std::uint32_t record_frame = 0u;
    std::uint32_t captured_frames = 0u;
    bool arrived = false;
    bool play = false;
    bool settings_held = false;
    bool begin_record_asked = false;
    bool clip_capture_active = false;
    render::RenderConfig chosen{};
    RuntimeSettings runtime{};
    MemorySaves saves;
    std::filesystem::path active_clip_dir;
    std::filesystem::path pending_ppm;
    unsigned pending_frame_index = 0u;
};

State g_state;
std::mutex g_mutex;
std::mutex g_capture_mutex;
std::atomic<bool> g_stop{false};
std::atomic<std::uint32_t> g_resets_asked{0u};
std::atomic<bool> g_ending{false};
std::atomic<bool> g_finishing{false};
std::string g_capture_path;
std::array<bool, 8> g_prev_chord_down{};

constexpr std::uint32_t kArriveFrames = 1200u;
constexpr std::uint32_t kPlayWaitFrames = 2400u;
constexpr std::uint32_t kPoseWaitFrames = 180u;
constexpr std::uint32_t kMaxRecordFrames = 1800u;
constexpr unsigned kGeneralSettingsTab = 4u;

void log_rec(const char* text) noexcept {
    std::fprintf(stderr, "[preview_input_rec] %s\n", text);
    std::fflush(stderr);
}

void log_rec_target(const char* verb, const galaxy::ui::preview_recorder::ClipTarget& target) noexcept {
    const std::string label = galaxy::ui::preview_recorder::clip_label(target);
    std::fprintf(stderr, "[preview_input_rec] %s %s\n", verb, label.c_str());
    std::fflush(stderr);
}

void hold_settings() {
    if (g_state.settings_held) {
        return;
    }
    g_state.settings_held = true;
    g_state.chosen = render::get_render_config_chosen();
    render::RenderConfig cfg = g_state.chosen;
    cfg.frame_generation = 0u;
    render::apply_benchmark_presenting(cfg);
    render::set_render_config(cfg);
    g_state.runtime = get_runtime_settings();
}

void restore_settings() {
    if (!g_state.settings_held) {
        return;
    }
    render::set_render_config(g_state.chosen);
    set_runtime_settings(g_state.runtime);
    g_state.settings_held = false;
}

void reset_state(State& state) noexcept {
    galaxy::preview_rec::g_hide_scene_overlays.store(false, std::memory_order_release);
    state.options = {};
    state.phase = Phase::Travel;
    state.phase_frames = 0u;
    state.script = {};
    state.record_frame = 0u;
    state.captured_frames = 0u;
    state.arrived = false;
    state.play = false;
    state.settings_held = false;
    state.begin_record_asked = false;
    state.clip_capture_active = false;
    state.chosen = {};
    state.runtime = {};
    state.saves.clear();
    state.active_clip_dir.clear();
    state.pending_ppm.clear();
    state.pending_frame_index = 0u;
    {
        const std::lock_guard<std::mutex> capture(g_capture_mutex);
        g_capture_path.clear();
    }
    g_prev_chord_down.fill(false);
}

void discard_active_staging_locked(State& state) noexcept {
    if (state.clip_capture_active) {
        galaxy::ui::preview_recorder::discard_staged_clip(state.script.target.setting_key, state.script.target.state);
    }
    state.clip_capture_active = false;
    state.active_clip_dir.clear();
    state.pending_ppm.clear();
    state.pending_frame_index = 0u;
    state.captured_frames = 0u;
    {
        const std::lock_guard<std::mutex> capture(g_capture_mutex);
        g_capture_path.clear();
    }
}

void finish_capture_locked(State& state, const std::filesystem::path& ppm_path) noexcept {
    if (!running() || state.phase != Phase::Record) {
        return;
    }
    if (ppm_path != state.pending_ppm) {
        return;
    }
    unsigned w = 0u;
    unsigned h = 0u;
    std::vector<std::uint8_t> rgb;
    if (!galaxy::ui::preview_recorder::read_ppm_rgb_file(ppm_path, w, h, rgb)) {
        std::error_code error;
        std::filesystem::remove(ppm_path, error);
        state.pending_ppm.clear();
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
        state.pending_ppm.clear();
        {
            const std::lock_guard<std::mutex> capture(g_capture_mutex);
            g_capture_path.clear();
        }
        return;
    }
    const std::filesystem::path png =
        galaxy::ui::preview_recorder::frame_png_path(state.active_clip_dir, state.pending_frame_index);
    if (galaxy::render::write_png(png, kCaptureWidth, kCaptureHeight, rgba.data())) {
        ++state.captured_frames;
    }
    std::error_code error;
    std::filesystem::remove(ppm_path, error);
    state.pending_ppm.clear();
    {
        const std::lock_guard<std::mutex> capture(g_capture_mutex);
        g_capture_path.clear();
    }
}

void drain_capture(std::unique_lock<std::mutex>& run_lock, State& state) {
    if (state.pending_ppm.empty()) {
        return;
    }
    const std::filesystem::path ppm = state.pending_ppm;
    run_lock.unlock();
    render::wait_picture_files();
    run_lock.lock();
    if (!g_running.load(std::memory_order_relaxed) || state.pending_ppm != ppm) {
        return;
    }
    std::error_code error;
    if (std::filesystem::is_regular_file(ppm, error)) {
        finish_capture_locked(state, ppm);
    }
}

void begin_clip_capture(State& state) {
    state.active_clip_dir =
        galaxy::ui::preview_recorder::clip_staging_dir(state.script.target.setting_key, state.script.target.state);
    if (state.active_clip_dir.empty()) {
        log_rec("clip capture unavailable: previews folder missing");
        state.clip_capture_active = false;
        return;
    }
    galaxy::ui::preview_recorder::discard_staged_clip(state.script.target.setting_key, state.script.target.state);
    std::error_code error;
    std::filesystem::create_directories(state.active_clip_dir, error);
    std::ofstream fps(state.active_clip_dir / "fps.txt");
    fps << galaxy::ui::preview_recorder::kCaptureFps;
    state.record_frame = 0u;
    state.captured_frames = 0u;
    state.pending_ppm.clear();
    state.pending_frame_index = 0u;
    state.clip_capture_active = true;
    {
        const std::lock_guard<std::mutex> capture(g_capture_mutex);
        g_capture_path.clear();
    }
}

bool save_script() noexcept {
    if (g_state.script.keys.empty()) {
        return false;
    }
    g_state.script.duration_frames = g_state.record_frame;
    const std::filesystem::path path =
        galaxy::ui::preview_recorder::script_path(g_state.script.target.setting_key, g_state.script.target.state);
    if (path.empty()) {
        return false;
    }
    const std::string json = galaxy::ui::preview_recorder::write_script_json(g_state.script);
    std::error_code error;
    std::filesystem::create_directories(path.parent_path(), error);
    return galaxy::io::write_file_atomically(path, json);
}

bool save_recording_locked(std::unique_lock<std::mutex>& run_lock, State& state) noexcept {
    if (state.phase == Phase::Record) {
        drain_capture(run_lock, state);
        {
            const std::lock_guard<std::mutex> capture(g_capture_mutex);
            g_capture_path.clear();
        }
    }
    const bool script_ok = save_script();
    bool clip_ok = false;
    if (state.clip_capture_active && state.captured_frames >= 2u) {
        clip_ok = galaxy::ui::preview_recorder::publish_staged_clip(state.script.target.setting_key, state.script.target.state);
        if (clip_ok) {
            (void)galaxy::ui::preview_recorder::mark_manifest_complete();
        }
    } else {
        discard_active_staging_locked(state);
    }
    state.clip_capture_active = false;
    const bool saved = script_ok && clip_ok;
    if (saved) {
        const std::string label = galaxy::ui::preview_recorder::clip_label(state.script.target);
        std::fprintf(stderr, "[preview_input_rec] saved %s (%u frames, %u png)\n", label.c_str(), state.record_frame,
                     state.captured_frames);
        std::fflush(stderr);
    }
    return saved;
}

void finish(std::unique_lock<std::mutex>& lock, const bool saved) {
    if (g_finishing.exchange(true, std::memory_order_acq_rel)) {
        return;
    }
    log_rec(saved ? "finished: saved" : "finished: cancelled");
    if (!saved) {
        discard_active_staging_locked(g_state);
    }
    galaxy::preview_rec::g_hide_scene_overlays.store(false, std::memory_order_release);
    restore_settings();
    galaxy::bench::g_cover_level.store(0u, std::memory_order_relaxed);
    galaxy::ui::preview_recorder::request_release_preview_camera();
    galaxy::preview_scene_pose::clear();
    g_ending.store(true, std::memory_order_release);
    g_resets_asked.fetch_add(1u, std::memory_order_release);
    void (*ended)(bool) = g_state.options.ended;
    g_running.store(false, std::memory_order_release);
    g_stop.store(false, std::memory_order_relaxed);
    g_finishing.store(false, std::memory_order_release);
    lock.unlock();
    if (ended != nullptr) {
        ended(saved);
    }
}

}  // namespace

bool start(const Options& options) {
    const std::lock_guard<std::mutex> lock(g_mutex);
    if (running()) {
        log_rec("start rejected: already running");
        return false;
    }
    if (galaxy::preview_rec::running()) {
        log_rec("start rejected: bulk preview recording running");
        return false;
    }
    reset_state(g_state);
    g_state.options = options;
    g_state.script.target = options.target;
    g_state.script.scene = galaxy::ui::preview_recorder::default_record_scene();
    hold_settings();
    RuntimeSettings settings = get_runtime_settings();
    galaxy::ui::preview_recorder::apply_movement_toggle(settings, g_state.script.target);
    set_runtime_settings(settings);
    g_state.phase = Phase::Reset;
    g_resets_asked.store(1u, std::memory_order_release);
    g_finishing.store(false, std::memory_order_release);
    g_running.store(true, std::memory_order_release);
    log_rec_target("started", options.target);
    return true;
}

bool take_reset() noexcept {
    std::uint32_t asked = g_resets_asked.load(std::memory_order_acquire);
    while (asked != 0u) {
        if (g_resets_asked.compare_exchange_weak(asked, asked - 1u, std::memory_order_acq_rel)) {
            return true;
        }
    }
    return false;
}

void reset_done() noexcept {
    try {
        std::string reopen_key;
        std::string reopen_state;
        bool schedule_reopen = false;
        {
            const std::lock_guard<std::mutex> lock(g_mutex);
            if (running() && g_state.phase == Phase::Reset) {
                g_state.phase = Phase::Title;
                g_state.phase_frames = 0u;
                return;
            }
            if (!g_ending.exchange(false, std::memory_order_acq_rel)) {
                return;
            }
            if (!g_state.script.target.setting_key.empty()) {
                reopen_key = g_state.script.target.setting_key;
                reopen_state = g_state.script.target.state;
                schedule_reopen = true;
            }
        }
        if (schedule_reopen) {
            galaxy::render::schedule_native_settings_reopen(kGeneralSettingsTab, reopen_key, reopen_state);
        }
    } catch (...) {
    }
}

void request_stop() noexcept { g_stop.store(true, std::memory_order_relaxed); }

void abort_run() noexcept {
    if (!running()) {
        return;
    }
    try {
        std::unique_lock<std::mutex> lock(g_mutex);
        if (!g_running.load(std::memory_order_relaxed) || g_finishing.load(std::memory_order_acquire)) {
            return;
        }
        finish(lock, false);
    } catch (...) {
    }
}

bool gameplay_input_active() noexcept {
    if (!running()) {
        return false;
    }
    const std::lock_guard<std::mutex> lock(g_mutex);
    return g_state.phase == Phase::Position || g_state.phase == Phase::CapturePose || g_state.phase == Phase::Record;
}

bool overlay_offers_save() noexcept {
    if (!running()) {
        return false;
    }
    const std::lock_guard<std::mutex> lock(g_mutex);
    return g_state.phase == Phase::Record;
}

bool overlay_can_begin_record() noexcept {
    if (!running()) {
        return false;
    }
    const std::lock_guard<std::mutex> lock(g_mutex);
    return g_state.phase == Phase::Position;
}

void request_begin_record() noexcept {
    const std::lock_guard<std::mutex> lock(g_mutex);
    if (g_state.phase == Phase::Position) {
        g_state.begin_record_asked = true;
        log_rec("record confirmed: capturing start pose");
    }
}

int scene_frame(const std::string_view current_stage, char* stage, const std::uint32_t capacity, std::int32_t* star) {
    if (!running()) {
        return NEBULA_GALAXY_TRAVEL_NONE;
    }
    std::unique_lock<std::mutex> lock(g_mutex);
    if (!g_running.load(std::memory_order_relaxed) || g_finishing.load(std::memory_order_acquire)) {
        return NEBULA_GALAXY_TRAVEL_NONE;
    }
    if (g_stop.load(std::memory_order_relaxed) && g_state.phase != Phase::Done) {
        const bool saved = save_recording_locked(lock, g_state);
        finish(lock, saved);
        return NEBULA_GALAXY_TRAVEL_NONE;
    }
    ++g_state.phase_frames;
    switch (g_state.phase) {
    case Phase::Reset:
        break;
    case Phase::Title:
        if (g_state.phase_frames >= 90u) {
            g_state.phase = Phase::Travel;
            g_state.phase_frames = 0u;
            log_rec("phase: travel to observatory");
        }
        break;
    case Phase::Travel: {
        const char* id = galaxy::ui::preview_recorder::kRecordStageId;
        const std::size_t len = std::strlen(id);
        if (capacity <= len) {
            return NEBULA_GALAXY_TRAVEL_NONE;
        }
        std::memcpy(stage, id, len + 1u);
        if (star != nullptr) {
            *star = static_cast<std::int32_t>(galaxy::ui::preview_recorder::kRecordGrandStars);
        }
        g_state.phase = Phase::Arrive;
        g_state.phase_frames = 0u;
        g_state.arrived = false;
        log_rec("phase: warp to observatory");
        return NEBULA_GALAXY_TRAVEL_GRAND_STARS;
    }
    case Phase::Arrive:
        if (g_state.arrived && g_state.play) {
            g_state.phase = Phase::Position;
            g_state.phase_frames = 0u;
            g_state.begin_record_asked = false;
            log_rec("phase: position in observatory");
        } else if (!g_state.arrived && current_stage == galaxy::ui::preview_recorder::kRecordStageId) {
            g_state.arrived = true;
        } else if (g_state.phase_frames >= kArriveFrames || g_state.phase_frames >= kPlayWaitFrames) {
            log_rec("arrive timed out before play");
            finish(lock, false);
        }
        break;
    case Phase::Position:
        if (g_state.begin_record_asked) {
            galaxy::ui::preview_recorder::request_capture_scene_pose();
            g_state.phase = Phase::CapturePose;
            g_state.phase_frames = 0u;
        }
        break;
    case Phase::CapturePose:
        if (galaxy::ui::preview_recorder::poll_capture_scene_pose(g_state.script)) {
            galaxy::ui::preview_recorder::apply_scene_pose(g_state.script);
            begin_clip_capture(g_state);
            galaxy::preview_rec::g_hide_scene_overlays.store(true, std::memory_order_release);
            g_state.phase = Phase::Record;
            g_state.phase_frames = 0u;
            g_state.record_frame = 0u;
            g_state.script.keys.clear();
            log_rec("phase: recording");
        } else if (g_state.phase_frames >= kPoseWaitFrames) {
            log_rec("pose capture timed out");
            finish(lock, false);
        }
        break;
    case Phase::Record: {
        drain_capture(lock, g_state);
        ++g_state.record_frame;
        const bool capture_tick = (g_state.record_frame % kCaptureStepInterval) == 0u;
        if (capture_tick && g_state.clip_capture_active && g_state.pending_ppm.empty()) {
            g_state.pending_frame_index = g_state.captured_frames + 1u;
            g_state.pending_ppm =
                g_state.active_clip_dir / (".capture_" + std::to_string(g_state.pending_frame_index) + ".ppm");
            {
                const std::lock_guard<std::mutex> capture(g_capture_mutex);
                g_capture_path = g_state.pending_ppm.string();
            }
        }
        if (g_state.record_frame >= kMaxRecordFrames) {
            g_state.phase = Phase::Done;
            const bool saved = save_recording_locked(lock, g_state);
            finish(lock, saved);
        }
        break;
    }
    case Phase::Done:
        break;
    }
    return NEBULA_GALAXY_TRAVEL_NONE;
}

void note_play(const bool play) noexcept {
    const std::lock_guard<std::mutex> lock(g_mutex);
    g_state.play = play;
}

void scene_started() noexcept {
    const std::lock_guard<std::mutex> lock(g_mutex);
    if (g_state.phase == Phase::Arrive) {
        g_state.arrived = true;
    }
}

std::int32_t save_request(const int op, const std::string_view name, void* buffer, const std::uint32_t size,
                          std::uint32_t* length) noexcept {
    const std::lock_guard<std::mutex> lock(g_mutex);
    return g_state.saves.request(op, name, buffer, size, length);
}

void note_player_input(const float stick_x, const float stick_y, const std::uint32_t buttons, const float look_x,
                       const float look_y, const bool has_look) noexcept {
    if (!running()) {
        return;
    }
    const std::lock_guard<std::mutex> lock(g_mutex);
    if (g_state.phase != Phase::Record) {
        return;
    }
    galaxy::ui::preview_recorder::InputKeyframe key{};
    key.frame = g_state.record_frame;
    key.stick_x = stick_x;
    key.stick_y = stick_y;
    key.buttons = buttons;
    key.has_look = has_look;
    key.look_x = look_x;
    key.look_y = look_y;
    g_state.script.keys.push_back(key);
}

bool hides_scene_overlays() noexcept {
    return galaxy::preview_rec::g_hide_scene_overlays.load(std::memory_order_relaxed);
}

bool holds_menus() noexcept {
    if (g_ending.load(std::memory_order_acquire)) {
        return true;
    }
    if (!running()) {
        return false;
    }
    const std::lock_guard<std::mutex> lock(g_mutex);
    return g_state.phase == Phase::Reset || g_state.phase == Phase::Title || g_state.phase == Phase::Travel ||
           g_state.phase == Phase::Arrive;
}

std::string capture_ppm_path() noexcept {
    const std::lock_guard<std::mutex> lock(g_capture_mutex);
    return std::exchange(g_capture_path, std::string{});
}

void finish_capture(const std::filesystem::path& ppm_path) noexcept {
    const std::lock_guard<std::mutex> lock(g_mutex);
    if (!running() || g_state.phase != Phase::Record) {
        return;
    }
    finish_capture_locked(g_state, ppm_path);
}

int overlay_status_number() noexcept {
    if (!running()) {
        return -1;
    }
    const std::lock_guard<std::mutex> lock(g_mutex);
    switch (g_state.phase) {
    case Phase::Position:
        return 0;
    case Phase::Record:
        return 1;
    case Phase::CapturePose:
        return 2;
    default:
        return 3;
    }
}

void poll_recorder_hotkeys(const std::uint32_t* pad_button_words, const std::size_t pad_count) noexcept {
    if (!running() || pad_button_words == nullptr) {
        return;
    }
    const std::lock_guard<std::mutex> lock(g_mutex);
    const Phase phase = g_state.phase;
    if (phase != Phase::Position && phase != Phase::Record) {
        return;
    }
    // L3 alone is the default camera reset (C) and R3 recenters the pointer, so the recorder takes both clicks together.
    const std::uint32_t chord = galaxy::input::pad::bit(galaxy::input::pad::kLeftStickBit) |
                                galaxy::input::pad::bit(galaxy::input::pad::kRightStickBit);
    const std::size_t tracked = pad_count < g_prev_chord_down.size() ? pad_count : g_prev_chord_down.size();
    bool pressed = false;
    for (std::size_t i = 0; i < tracked; ++i) {
        const bool now = (pad_button_words[i] & chord) == chord;
        if (now && !g_prev_chord_down[i]) {
            pressed = true;
        }
        g_prev_chord_down[i] = now;
    }
    for (std::size_t i = tracked; i < g_prev_chord_down.size(); ++i) {
        g_prev_chord_down[i] = false;
    }
    if (!pressed) {
        return;
    }
    if (phase == Phase::Position) {
        g_state.begin_record_asked = true;
        log_rec("record confirmed: L3+R3");
    } else {
        g_stop.store(true, std::memory_order_relaxed);
        log_rec("save requested: L3+R3");
    }
}

bool live_status(std::string& line) noexcept {
    if (!running()) {
        return false;
    }
    const std::lock_guard<std::mutex> lock(g_mutex);
    const std::string label = galaxy::ui::preview_recorder::clip_label(g_state.script.target);
    switch (g_state.phase) {
    case Phase::Position:
        line = label + " — position — L3+R3 / F9 record — Esc cancel";
        break;
    case Phase::CapturePose:
        line = "Saving pose…";
        break;
    case Phase::Record: {
        const unsigned seconds = g_state.record_frame / galaxy::ui::preview_recorder::kCaptureFps;
        const unsigned tenths = (g_state.record_frame % galaxy::ui::preview_recorder::kCaptureFps) * 10u /
                                  galaxy::ui::preview_recorder::kCaptureFps;
        line = "REC " + label + " " + std::to_string(seconds) + "." + std::to_string(tenths) + "s · L3+R3 / F9 save — Esc cancel";
        break;
    }
    default:
        line = label;
        break;
    }
    return true;
}

#if defined(NEBULA_PREVIEW_INPUT_REC_TESTING)
namespace testing {

galaxy::preview_input_rec::testing::Phase current_phase() noexcept {
    const std::lock_guard<std::mutex> lock(g_mutex);
    return static_cast<galaxy::preview_input_rec::testing::Phase>(static_cast<unsigned>(g_state.phase));
}

void testing_set_phase(const galaxy::preview_input_rec::testing::Phase phase) noexcept {
    const std::lock_guard<std::mutex> lock(g_mutex);
    g_state.phase = static_cast<decltype(g_state.phase)>(static_cast<unsigned>(phase));
}

void testing_set_captured_frames(const unsigned count) noexcept {
    const std::lock_guard<std::mutex> lock(g_mutex);
    g_state.captured_frames = count;
}

void testing_add_script_keyframe() noexcept {
    const std::lock_guard<std::mutex> lock(g_mutex);
    galaxy::ui::preview_recorder::InputKeyframe key{};
    key.frame = g_state.record_frame;
    g_state.script.keys.push_back(key);
}

void testing_begin_clip_capture() noexcept {
    const std::lock_guard<std::mutex> lock(g_mutex);
    begin_clip_capture(g_state);
}

bool testing_try_save_recording() noexcept {
    std::unique_lock<std::mutex> lock(g_mutex);
    return save_recording_locked(lock, g_state);
}

bool testing_begin_record_asked() noexcept {
    const std::lock_guard<std::mutex> lock(g_mutex);
    return g_state.begin_record_asked;
}

bool testing_stop_requested() noexcept { return g_stop.load(std::memory_order_relaxed); }

bool testing_staging_has_files() noexcept {
    const std::lock_guard<std::mutex> lock(g_mutex);
    if (g_state.active_clip_dir.empty()) {
        return false;
    }
    std::error_code error;
    if (!std::filesystem::is_directory(g_state.active_clip_dir, error)) {
        return false;
    }
    for (const auto& entry : std::filesystem::directory_iterator(g_state.active_clip_dir, error)) {
        if (error) {
            break;
        }
        std::error_code file_error;
        if (entry.is_regular_file(file_error)) {
            return true;
        }
    }
    return false;
}

}  // namespace testing
#endif

#if defined(NEBULA_PREVIEW_RECORDER_RUN_TESTING)
namespace testing {
namespace {

::galaxy::preview_rec::testing::EndedProbe* g_probe_out = nullptr;
std::atomic<unsigned> g_ended_call_count{0u};

void probe_preview_input_rec_ended(bool /*saved*/) noexcept {
    if (g_probe_out != nullptr) {
        g_probe_out->running_before_ended = running();
        g_probe_out->run_mutex_free_in_ended = g_mutex.try_lock();
        if (g_probe_out->run_mutex_free_in_ended) {
            g_mutex.unlock();
        }
        std::string line;
        g_probe_out->live_progress_in_ended = live_status(line);
    }
    g_ended_call_count.fetch_add(1u, std::memory_order_relaxed);
    abort_run();
}

}  // namespace

bool probe_abort_unlocks_before_ended(::galaxy::preview_rec::testing::EndedProbe& out) noexcept {
    out = {};
    if (running()) {
        return false;
    }
    g_probe_out = &out;
    g_ended_call_count.store(0u, std::memory_order_relaxed);
    Options options;
    options.target.setting_key = "movement.quick_turnaround";
    options.target.state = "on";
    options.ended = probe_preview_input_rec_ended;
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

}  // namespace galaxy::preview_input_rec