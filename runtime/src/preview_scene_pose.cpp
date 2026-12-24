// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/preview_scene_pose.h"

#include <mutex>

namespace galaxy::preview_scene_pose {
namespace {

std::mutex g_mutex;
Pose g_apply{};
bool g_apply_pending = false;
bool g_read_pending = false;
Pose g_read_result{};
bool g_read_ready = false;
bool g_release_pending = false;

}  // namespace

void request_apply(const Pose& pose) noexcept {
    const std::lock_guard<std::mutex> lock(g_mutex);
    g_apply = pose;
    g_apply_pending = true;
}

bool take_apply(Pose& out) noexcept {
    const std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_apply_pending) {
        return false;
    }
    out = g_apply;
    g_apply_pending = false;
    return true;
}

void request_read() noexcept {
    const std::lock_guard<std::mutex> lock(g_mutex);
    g_read_pending = true;
    g_read_ready = false;
}

bool read_wanted() noexcept {
    const std::lock_guard<std::mutex> lock(g_mutex);
    return g_read_pending;
}

void submit_read(const Pose& pose) noexcept {
    const std::lock_guard<std::mutex> lock(g_mutex);
    g_read_result = pose;
    g_read_pending = false;
    g_read_ready = true;
}

bool take_read_result(Pose& out) noexcept {
    const std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_read_ready) {
        return false;
    }
    out = g_read_result;
    g_read_ready = false;
    return true;
}

void request_release_camera() noexcept {
    const std::lock_guard<std::mutex> lock(g_mutex);
    g_release_pending = true;
}

bool take_release_camera() noexcept {
    const std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_release_pending) {
        return false;
    }
    g_release_pending = false;
    return true;
}

void clear() noexcept {
    const std::lock_guard<std::mutex> lock(g_mutex);
    g_apply_pending = false;
    g_read_pending = false;
    g_read_ready = false;
    g_release_pending = true;
}

}  // namespace galaxy::preview_scene_pose