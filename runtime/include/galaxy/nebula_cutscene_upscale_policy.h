// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <cstdint>

namespace galaxy::cutscene_upscale {

// DXGI / Vulkan adapter facts for local cutscene upscaling; no platform headers here so tests stay portable.
struct LocalUpscaleAdapterInfo {
    bool software = false;
    bool unified_memory = false;
    std::uint64_t dedicated_video_bytes = 0;
};

inline constexpr std::uint64_t kLocalUpscaleMinDedicatedVramBytes = 2ull * 1024ull * 1024ull * 1024ull;

[[nodiscard]] constexpr bool local_upscale_prefers_gpu(const LocalUpscaleAdapterInfo& info) noexcept {
    if (info.software) {
        return false;
    }
    if (info.unified_memory) {
        return false;
    }
    if (info.dedicated_video_bytes < kLocalUpscaleMinDedicatedVramBytes) {
        return false;
    }
    return true;
}

// Integrated parts: dedicated video at most 256 MiB and shared at least eight times that (renderer_d3d12.cpp).
[[nodiscard]] constexpr bool adapter_looks_unified_memory(std::uint64_t dedicated_bytes, std::uint64_t shared_bytes) noexcept {
    constexpr std::uint64_t kNegligibleDedicated = 256ull * 1024ull * 1024ull;
    return dedicated_bytes <= kNegligibleDedicated && shared_bytes >= dedicated_bytes * 8ull;
}

// Decode / encode frame workers (GPU Lanczos dispatch is serialized on the D3D11 immediate context).
[[nodiscard]] constexpr unsigned local_upscale_frame_worker_count(const unsigned hardware_threads) noexcept {
    unsigned count = hardware_threads;
    if (count > 2u) {
        count -= 1u;
    }
    return count < 1u ? 1u : count;
}

}  // namespace galaxy::cutscene_upscale