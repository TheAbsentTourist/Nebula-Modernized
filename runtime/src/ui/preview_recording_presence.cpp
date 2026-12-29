// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/ui/preview_recording_presence.h"

#include "galaxy/ui/preview_recorder.h"
#include "galaxy/ui/setting_previews.h"

#include <filesystem>
#include <mutex>
#include <string>
#include <unordered_map>

namespace galaxy::ui::preview_recording_presence {
namespace {

std::mutex g_mutex;
std::unordered_map<std::string, std::uint8_t> g_cached;

enum : std::uint8_t {
    kOffBit = 1u << 0u,
    kOnBit = 1u << 1u,
    kOffKnown = 1u << 2u,
    kOnKnown = 1u << 3u,
};

bool probe_disk(std::string_view setting_key, std::string_view state) noexcept {
    using preview_recorder::clip_final_dir;
    using preview_recorder::script_path;
    const std::filesystem::path script = script_path(setting_key, state);
    if (!script.empty()) {
        std::error_code error;
        if (std::filesystem::is_regular_file(script, error)) {
            return true;
        }
    }
    const std::filesystem::path dir = clip_final_dir(setting_key, state);
    if (dir.empty()) {
        return false;
    }
    return find_preview_media(dir).kind != PreviewMediaKind::None;
}

bool variant_exists_locked(std::string_view setting_key, std::string_view state) noexcept {
    const std::string slug = sanitize_preview_state(state);
    if (slug.empty()) {
        return false;
    }
    const std::string key = sanitize_preview_key(setting_key);
    if (key.empty()) {
        return false;
    }
    const std::uint8_t want = slug == "on" ? kOnBit : slug == "off" ? kOffBit : 0u;
    const std::uint8_t known = slug == "on" ? kOnKnown : slug == "off" ? kOffKnown : 0u;
    if (want == 0u) {
        return false;
    }
    std::uint8_t& entry = g_cached[key];
    if ((entry & known) != 0u) {
        return (entry & want) != 0u;
    }
    const bool exists = probe_disk(key, slug);
    entry = static_cast<std::uint8_t>((entry & ~(want | known)) | known | (exists ? want : 0u));
    return exists;
}

}  // namespace

bool variant_exists(const std::string_view setting_key, const std::string_view state) noexcept {
    const std::lock_guard<std::mutex> lock(g_mutex);
    return variant_exists_locked(setting_key, state);
}

void invalidate_all() noexcept {
    const std::lock_guard<std::mutex> lock(g_mutex);
    g_cached.clear();
}

void invalidate_setting(const std::string_view setting_key) noexcept {
    const std::string key = sanitize_preview_key(setting_key);
    if (key.empty()) {
        return;
    }
    const std::lock_guard<std::mutex> lock(g_mutex);
    g_cached.erase(key);
}

}  // namespace galaxy::ui::preview_recording_presence