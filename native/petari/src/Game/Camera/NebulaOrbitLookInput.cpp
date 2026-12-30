// SPDX-License-Identifier: GPL-3.0-only
// Camera look feel from keepvaibin/NebulaFreeCam nebula-free-cam/source/turn.c (hand_turn / stick_curve).

#include "Game/Camera/NebulaOrbitLookInput.hpp"

#include <luma_input.h>

#include <cmath>

namespace NebulaOrbit {
namespace {

constexpr f32 kStickFullRadians = 0.0877f;  // NebulaFreeCam STICK_FULL at unit pointer speed
constexpr f32 kDefaultLookScale = 0.4f;
constexpr f32 kEaseAccelTau = 0.06f;
constexpr f32 kEaseDecelTau = 0.04f;

f32 saturate(f32 x) {
    return FloatUtil::clamp(x, 0.0f, 1.0f);
}

f32 easeFollow(f32 dt, f32 tau) {
    if (tau < 1.0e-6f) {
        return 1.0f;
    }
    return 1.0f - std::exp(-dt / tau);
}

// stick_curve(hands=0) in NebulaFreeCam turn.c.
f32 freeCamStickCurve(f32 part) {
    const f32 clamped = FloatUtil::clamp(part, 0.004f, 1.0f);
    return 1.0f / std::sqrt(std::sqrt(clamped));
}

f32 referenceStickMagnitude(f32 look_scale) {
    const f32 scale = look_scale > 1.0e-6f ? look_scale : kDefaultLookScale;
    return kStickFullRadians * (scale / kDefaultLookScale);
}

}  // namespace

bool lookDeviceUsesStickEasing(u32 device) {
    return device == LUMA_INPUT_DEVICE_PAD || device == LUMA_INPUT_DEVICE_MOTION;
}

f32 stickLookCurveMultiplier(f32 linear_magnitude, f32 look_scale) {
    if (linear_magnitude < 1.0e-8f) {
        return 0.0f;
    }
    const f32 ref = referenceStickMagnitude(look_scale);
    const f32 part = FloatUtil::clamp(linear_magnitude / ref, 0.004f, 1.0f);
    // Steady stick turn scales like most * stick_curve(most) in hand_turn.
    return freeCamStickCurve(part);
}

LookTurnDelta processOrbitLookInput(u32 device, f32 raw_yaw, f32 raw_pitch, f32 look_scale, f32 dt,
                                    LookTurnState* state) {
    LookTurnDelta out{};
    if (state == nullptr) {
        return out;
    }
    const f32 most = std::sqrt(raw_yaw * raw_yaw + raw_pitch * raw_pitch);
    if (most < 1.0e-8f) {
        const f32 now_len = state->stick_yaw * state->stick_yaw + state->stick_pitch * state->stick_pitch;
        if (now_len < 1.0e-12f) {
            state->stick_yaw = state->stick_pitch = 0.0f;
        } else {
            const f32 k = easeFollow(dt, kEaseDecelTau);
            state->stick_yaw *= (1.0f - k);
            state->stick_pitch *= (1.0f - k);
        }
        out.yaw = state->stick_yaw;
        out.pitch = state->stick_pitch;
        return out;
    }

    if (!lookDeviceUsesStickEasing(device)) {
        state->stick_yaw = state->stick_pitch = 0.0f;
        out.yaw = raw_yaw;
        out.pitch = raw_pitch;
        return out;
    }

    const f32 curve = stickLookCurveMultiplier(most, look_scale);
    const f32 want_yaw = raw_yaw * curve;
    const f32 want_pitch = raw_pitch * curve;
    const f32 want_len = want_yaw * want_yaw + want_pitch * want_pitch;
    const f32 now_len = state->stick_yaw * state->stick_yaw + state->stick_pitch * state->stick_pitch;
    const f32 k = easeFollow(dt, want_len >= now_len ? kEaseAccelTau : kEaseDecelTau);
    state->stick_yaw += (want_yaw - state->stick_yaw) * k;
    state->stick_pitch += (want_pitch - state->stick_pitch) * k;
    out.yaw = state->stick_yaw;
    out.pitch = state->stick_pitch;
    return out;
}

}  // namespace NebulaOrbit