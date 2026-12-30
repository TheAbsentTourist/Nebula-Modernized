// SPDX-License-Identifier: GPL-3.0-only
// Orbit look response ported from keepvaibin/NebulaFreeCam (GPL-3.0): stick curve, eased stick turns, immediate mouse.
#pragma once

#include <nebula_geometry.hpp>

namespace NebulaOrbit {

// LUMA_INPUT_DEVICE_* values from luma_input.h (0 = unknown / none).
struct LookTurnState {
    f32 stick_yaw = 0.0f;
    f32 stick_pitch = 0.0f;
};

struct LookTurnDelta {
    f32 yaw = 0.0f;
    f32 pitch = 0.0f;
};

[[nodiscard]] bool lookDeviceUsesStickEasing(u32 device);
[[nodiscard]] f32 stickLookCurveMultiplier(f32 linear_magnitude, f32 look_scale);
[[nodiscard]] LookTurnDelta processOrbitLookInput(u32 device, f32 raw_yaw, f32 raw_pitch, f32 look_scale, f32 dt,
                                                LookTurnState* state);

}  // namespace NebulaOrbit