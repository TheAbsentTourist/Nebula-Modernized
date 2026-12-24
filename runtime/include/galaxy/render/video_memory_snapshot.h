// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <cstdint>

namespace galaxy::render {

// Thread-safe last video memory reading from the render thread (UI and game threads read this).
struct VideoMemorySnapshot {
    std::uint64_t usage_bytes = 0u;
    std::uint64_t budget_bytes = 0u;
    bool available = false;
};

void publish_video_memory_snapshot(std::uint64_t usage_bytes, std::uint64_t budget_bytes, bool available) noexcept;
[[nodiscard]] VideoMemorySnapshot cached_video_memory_snapshot() noexcept;

}  // namespace galaxy::render