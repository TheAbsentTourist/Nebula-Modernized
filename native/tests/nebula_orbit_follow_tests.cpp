// SPDX-FileCopyrightText: 2026 keepvaibin
// SPDX-License-Identifier: GPL-3.0-only
// Unit tests for NebulaOrbit follow assist (ported from keepvaibin/NebulaFreeCam).

#include "Game/Camera/NebulaOrbitFollow.hpp"

#include <cmath>
#include <cstdio>

namespace {

using namespace NebulaOrbit;

int sFailures = 0;

void expect(bool ok, const char* what) {
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        ++sFailures;
    }
}

Vec3f v3(f32 x, f32 y, f32 z) {
    return Vec3f(x, y, z);
}

FollowContext footContext(f32 speed) {
    FollowContext ctx{};
    ctx.assist = FollowAssist::Classic;
    ctx.chase_mode = true;
    ctx.ground = true;
    ctx.up = v3(0.0f, 1.0f, 0.0f);
    ctx.move = v3(speed, 0.0f, 0.0f);
    ctx.flat_speed = speed;
    ctx.stick_active = true;
    return ctx;
}

}  // namespace

int main() {
    expect(cameraChaseKind("CAM_TYPE_SLIDER"), "slider is chase camera");
    expect(cameraChaseKind("CAM_TYPE_RACE_FOLLOW"), "race follow is chase camera");
    expect(!cameraChaseKind("CAM_TYPE_DEFAULT"), "default is not chase camera");

    OrbitCam cam = camStart();
    cam.up = v3(0.0f, 1.0f, 0.0f);
    cam.dir = v3(0.0f, 0.0f, 1.0f);
    cam.ready = true;

    FollowState state = followStateStart();
    const FollowContext ctx = footContext(6.0f);

    OrbitCam out = cam;
    for (s32 i = 0; i < 120; ++i) {
        out = followAssistStep(out, &state, ctx, true, true);
    }
    expect(state.follow_ease > 0.9f, "classic follow ramps in after quiet delay");
    expect(out.dir.z < cam.dir.z, "follow turns toward movement heading");

    state = followStateStart();
    OrbitCam held = cam;
    for (s32 i = 0; i < 40; ++i) {
        held = followAssistStep(held, &state, ctx, false, true);
    }
    expect(state.follow_ease == 0.0f, "active look resets follow ease");

    FollowContext off = ctx;
    off.assist = FollowAssist::Off;
    state = followStateStart();
    OrbitCam unchanged = followAssistStep(cam, &state, off, true, true);
    expect(unchanged.dir.dot(cam.dir) > 0.999f, "off assist leaves camera heading");

    if (sFailures != 0) {
        std::printf("nebula_orbit_follow_tests: %d failure(s)\n", sFailures);
        return 1;
    }
    std::printf("nebula_orbit_follow_tests: pass\n");
    return 0;
}