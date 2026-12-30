// SPDX-FileCopyrightText: 2026 keepvaibin
// SPDX-License-Identifier: GPL-3.0-only
// Follow-assist and chase camera behavior ported from keepvaibin/NebulaFreeCam (GPL-3.0, nebula-free-cam/source/camera.c).

#include "Game/Camera/NebulaOrbitFollow.hpp"

#include <cmath>

namespace NebulaOrbit {
namespace {

constexpr f32 kDegToRad = kPi / 180.0f;

f32 easeTau(f32 dt, f32 tau) {
    if (tau <= 1.0e-5f) {
        return 1.0f;
    }
    return 1.0f - std::exp(-dt / tau);
}

f32 smoothRange(f32 lo, f32 hi, f32 x) {
    const f32 span = hi - lo;
    if (span <= 1.0e-8f) {
        return x >= hi ? 1.0f : 0.0f;
    }
    return smoothstep01((x - lo) / span);
}

Vec3f unitOnPlane(const Vec3f& v, const Vec3f& up) {
    Vec3f axis = up;
    if (axis.squared() < 1.0e-8f) {
        axis.set(0.0f, 1.0f, 0.0f);
    }
    Vec3f flat = v - axis * v.dot(axis);
    if (flat.squared() < 1.0e-8f) {
        return Vec3f{};
    }
    flat /= flat.length();
    return flat;
}

Vec3f followHeading(const FollowContext& ctx) {
    if (ctx.swim || ctx.fly) {
        return unitOnPlane(ctx.front, ctx.up);
    }
    if (!ctx.chase_scene && !ctx.stick_active) {
        return Vec3f{};
    }
    if (ctx.flat_speed < 3.0f) {
        return Vec3f{};
    }
    return unitOnPlane(ctx.move, ctx.up);
}

f32 angleAboutUp(const Vec3f& from, const Vec3f& to, const Vec3f& up) {
    const Vec3f a = unitOnPlane(from, up);
    const Vec3f b = unitOnPlane(to, up);
    if (a.squared() < 0.25f || b.squared() < 0.25f) {
        return 0.0f;
    }
    const f32 sin_v = up.dot(a.cross(b));
    const f32 cos_v = FloatUtil::clamp(a.dot(b), -1.0f, 1.0f);
    return Angle::atan2Radian(sin_v, cos_v);
}

f32 dirElevation(const Vec3f& dir, const Vec3f& up) {
    const Vec3f axis = up.squared() > 1.0e-8f ? up : Vec3f(0.0f, 1.0f, 0.0f);
    const f32 along = FloatUtil::clamp(dir.dot(axis), -1.0f, 1.0f);
    Vec3f flat = dir - axis * along;
    const f32 horiz = flat.length();
    return Angle::atan2Radian(-along, horiz < 1.0e-8f ? 1.0e-8f : horiz);
}

}  // namespace

FollowState followStateStart() {
    return FollowState{};
}

OrbitCam followAssistStep(const OrbitCam& cam, FollowState* state, const FollowContext& ctx, bool look_idle,
                          bool allow_ease) {
    if (state == nullptr) {
        return cam;
    }

    FollowAssist assist = ctx.assist;
    const bool chase = ctx.chase_mode && (ctx.fly || ctx.chase_scene || (ctx.swim && !ctx.ground));
    if (!chase && assist == FollowAssist::Off) {
        state->follow_ease = 0.0f;
        return cam;
    }

    if (look_idle) {
        state->quiet_time += kCamStepDt;
    } else {
        state->quiet_time = 0.0f;
    }

    const f32 wait = chase ? 0.45f : assist == FollowAssist::Classic ? 0.8f : 1.5f;
    const Vec3f way = followHeading(ctx);
    const bool go =
        allow_ease && state->quiet_time > wait && way.squared() > 0.25f && !ctx.captured;
    state->follow_ease =
        go ? fminf(state->follow_ease + kCamStepDt / 0.5f, 1.0f) : 0.0f;
    if (!go) {
        return cam;
    }

    const f32 off = angleAboutUp(cam.dir, way, cam.up);
    const f32 ease = smoothstep01(state->follow_ease);
    f32 rate = 0.0f;
    if (chase) {
        const f32 most = (ctx.chase_scene ? 200.0f : 110.0f) * kDegToRad;
        rate = FloatUtil::clamp(off * 2.6f, -most, most);
    } else {
        const f32 assist_most = (assist == FollowAssist::Classic ? 55.0f : 15.0f) * kDegToRad;
        const f32 most = assist_most * smoothRange(3.0f, 9.0f, ctx.flat_speed);
        rate = most * std::sin(off) * smoothRange(4.0f * kDegToRad, 25.0f * kDegToRad, std::fabs(off));
    }

    const f32 yaw = rate * ease * kCamStepDt;
    f32 pitch = 0.0f;
    if (chase && (ctx.swim || ctx.fly)) {
        Vec3f face = ctx.front;
        if (face.squared() < 1.0e-8f) {
            face = cam.dir;
        }
        face /= face.length();
        const f32 climb = std::asin(FloatUtil::clamp(face.dot(cam.up), -1.0f, 1.0f));
        const f32 want = 16.0f * kDegToRad - 0.65f * climb;
        const f32 current = dirElevation(cam.dir, cam.up);
        pitch = (want - current) * easeTau(kCamStepDt, 0.9f) * ease;
    }

    OrbitCam next = cam;
    next.dir = turnDir(cam.dir, cam.up, yaw, pitch);
    return stabilizeCamBasis(next);
}

}  // namespace NebulaOrbit