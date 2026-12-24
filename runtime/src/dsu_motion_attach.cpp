// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/dsu_client.h"

#include <optional>

namespace galaxy::host {

std::optional<std::size_t> pick_dsu_motion_pad(std::span<const DsuMotionAttachCandidate> pads,
                                               std::uint64_t& sticky_target_key) noexcept {
    constexpr std::uint64_t kNoTarget = ~std::uint64_t{0};
    const auto takes_motion = [](const DsuMotionAttachCandidate& pad) {
        return pad.connected && !pad.has_native_imu;
    };
    for (const DsuMotionAttachCandidate& pad : pads) {
        if (takes_motion(pad) && pad.has_input) sticky_target_key = pad.pad_key;
    }
    std::optional<std::size_t> target;
    std::optional<std::size_t> fallback;
    for (std::size_t i = 0; i < pads.size(); ++i) {
        const DsuMotionAttachCandidate& pad = pads[i];
        if (!takes_motion(pad)) continue;
        if (sticky_target_key != kNoTarget && pad.pad_key == sticky_target_key) target = i;
        if (!fallback || (pad.is_xbox && !pads[*fallback].is_xbox)) fallback = i;
    }
    if (target) return target;
    return fallback;
}

}  // namespace galaxy::host