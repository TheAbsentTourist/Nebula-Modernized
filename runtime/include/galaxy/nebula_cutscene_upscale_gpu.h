// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace galaxy::cutscene_upscale::local_gpu {

struct UpscaleRgbRequest {
    const std::uint8_t* y_plane = nullptr;
    const std::uint8_t* u_plane = nullptr;
    const std::uint8_t* v_plane = nullptr;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::uint32_t out_width = 0;
    std::uint32_t out_height = 0;
    std::vector<std::uint8_t>* rgb_out = nullptr;  // width * height * 3
};

class Backend {
public:
    ~Backend() { close(); }
    [[nodiscard]] bool active() const noexcept { return active_; }
    [[nodiscard]] const std::string& adapter_name() const noexcept { return adapter_name_; }

    // Creates a device separate from the game's renderer. `force_cpu` skips adapter search.
    [[nodiscard]] bool open(bool force_cpu = false) noexcept;
    void close() noexcept;

    // 2x Lanczos-3 SDR8 RGB; false leaves `rgb_out` unchanged and callers should use the CPU path.
    // Thread-safe: concurrent calls serialize on the D3D11 immediate context.
    [[nodiscard]] bool upscale_rgb(const UpscaleRgbRequest& request) noexcept;

private:
    bool active_ = false;
    std::string adapter_name_;
#if defined(_WIN32)
    struct WinState;
    WinState* win_ = nullptr;
#endif
};

}  // namespace galaxy::cutscene_upscale::local_gpu