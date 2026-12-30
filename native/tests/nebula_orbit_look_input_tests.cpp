// SPDX-License-Identifier: GPL-3.0-only
// Orbit look input (NebulaFreeCam stick curve and easing); keepvaibin/NebulaFreeCam nebula-free-cam/source/turn.c.
#include "Game/Camera/NebulaOrbitLookInput.hpp"
#include "Game/Camera/NebulaOrbitMath.hpp"

#include <luma_input.h>

#include <cmath>
#include <cstdio>

namespace {
int sFailures;

void expect(bool ok, const char* what) {
    if (!ok) {
        printf("FAIL %s\n", what);
        sFailures++;
    }
}

bool near(f32 a, f32 b, f32 tol) {
    return std::fabs(a - b) <= tol * (1.0f + std::fabs(b));
}
}  // namespace

int main() {
    using namespace NebulaOrbit;

    expect(lookDeviceUsesStickEasing(LUMA_INPUT_DEVICE_PAD), "pad uses stick easing");
    expect(lookDeviceUsesStickEasing(LUMA_INPUT_DEVICE_MOTION), "motion uses stick easing");
    expect(!lookDeviceUsesStickEasing(LUMA_INPUT_DEVICE_KEYBOARD_MOUSE), "mouse skips stick easing");

    {
        const f32 ref = 0.0877f;
        const f32 quarter_rate = (ref * 0.25f) * stickLookCurveMultiplier(ref * 0.25f, 0.4f);
        const f32 half_rate = (ref * 0.5f) * stickLookCurveMultiplier(ref * 0.5f, 0.4f);
        expect(quarter_rate < half_rate && quarter_rate > ref * 0.25f * 1.3f,
               "stick curve boosts low deflection toward push^1.5 feel");
    }

    {
        LookTurnState state{};
        const LookTurnDelta mouse = processOrbitLookInput(LUMA_INPUT_DEVICE_KEYBOARD_MOUSE, 0.05f, 0.02f, 0.4f,
                                                          kCamStepDt, &state);
        expect(near(mouse.yaw, 0.05f, 0.001f) && near(mouse.pitch, 0.02f, 0.001f), "mouse turn is immediate");
        LookTurnDelta zero = processOrbitLookInput(LUMA_INPUT_DEVICE_KEYBOARD_MOUSE, 0.0f, 0.0f, 0.4f, kCamStepDt, &state);
        expect(near(zero.yaw, 0.0f, 0.001f) && near(zero.pitch, 0.0f, 0.001f), "mouse zero clears");
    }

    {
        LookTurnState state{};
        const LookTurnDelta first =
            processOrbitLookInput(LUMA_INPUT_DEVICE_PAD, 0.04f, 0.0f, 0.4f, kCamStepDt, &state);
        expect(std::fabs(first.yaw) <= 0.04f && std::fabs(first.yaw) >= 0.0f, "stick first frame starts eased turn");
        for (int i = 0; i < 30; i++) {
            (void)processOrbitLookInput(LUMA_INPUT_DEVICE_PAD, 0.04f, 0.0f, 0.4f, kCamStepDt, &state);
        }
        const LookTurnDelta settled =
            processOrbitLookInput(LUMA_INPUT_DEVICE_PAD, 0.04f, 0.0f, 0.4f, kCamStepDt, &state);
        const f32 target = 0.04f * stickLookCurveMultiplier(0.04f, 0.4f);
        expect(near(settled.yaw, target, 0.006f), "stick reaches curved steady turn");
    }

    {
        const f32 lo = kPitchLow;
        const f32 hi = kPitchHigh;
        const f32 soft = kPitchSoft;
        const f32 mid = applySoftPitchDelta(0.0f, 0.2f, lo, hi, soft);
        expect(mid > 0.19f, "soft pitch applies freely away from limits");
        const f32 near_top = applySoftPitchDelta(hi - soft * 0.5f, 0.3f, lo, hi, soft);
        expect(near_top < hi + 0.001f && near_top > hi - soft, "soft pitch slows into the upper limit");
        expect(applySoftPitchDelta(hi, 0.1f, lo, hi, soft) <= hi + 0.0001f, "soft pitch does not pass hard hi");
    }

    {
        const f32 lo = kPitchLow;
        expect(runPitchSettleElev(lo - 0.3f, lo, 1.0f, 0.5f, kCamStepDt, true) > lo - 0.3f,
               "run pitch settle eases upward toward horizon band");
        expect(near(runPitchSettleElev(lo - 0.3f, lo, 0.0f, 0.5f, kCamStepDt, true), lo - 0.3f, 0.001f),
               "run pitch settle waits for quiet time");
    }

    if (sFailures != 0) {
        printf("nebula_orbit_look_input_tests: %d failure(s)\n", sFailures);
        return 1;
    }
    printf("nebula_orbit_look_input_tests: passed\n");
    return 0;
}