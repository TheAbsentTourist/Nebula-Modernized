// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/render/video_memory_snapshot.h"

#include <atomic>

namespace galaxy::render {
namespace {

std::atomic<std::uint64_t> g_usage{0u};
std::atomic<std::uint64_t> g_budget{0u};
std::atomic<bool> g_available{false};

}  // namespace

void publish_video_memory_snapshot(const std::uint64_t usage_bytes, const std::uint64_t budget_bytes,
                                   const bool available) noexcept {
    g_usage.store(usage_bytes, std::memory_order_relaxed);
    g_budget.store(budget_bytes, std::memory_order_relaxed);
    g_available.store(available, std::memory_order_release);
}

VideoMemorySnapshot cached_video_memory_snapshot() noexcept {
    VideoMemorySnapshot out;
    out.usage_bytes = g_usage.load(std::memory_order_relaxed);
    out.budget_bytes = g_budget.load(std::memory_order_relaxed);
    out.available = g_available.load(std::memory_order_acquire);
    return out;
}

}  // namespace galaxy::render