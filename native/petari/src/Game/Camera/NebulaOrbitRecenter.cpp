// SPDX-License-Identifier: GPL-3.0-only
// Eased recenter adapted from keepvaibin/NebulaFreeCam (GPL-3.0), camera.c (start_ease / ease_step).

#include "Game/Camera/NebulaOrbitRecenter.hpp"

#include "Game/Camera/NebulaOrbitMath.hpp"
#include "Game/Camera/NebulaOrbitZoom.hpp"

#include <cmath>

namespace NebulaOrbit {

namespace {

f32 smooth01(f32 t) {
    if (t <= 0.0f) {
        return 0.0f;
    }
    if (t >= 1.0f) {
        return 1.0f;
    }
    return t * t * (3.0f - 2.0f * t);
}

Vec3f planeHeading(const Vec3f& heading, const Vec3f& up) {
    Vec3f flat = heading;
    if (up.squared() > 1.0e-8f) {
        flat = flat - up * flat.dot(up);
    }
    return unitOrDefault(flat, Vec3f(0.0f, 0.0f, 1.0f));
}

f32 signedAngleAbout(const Vec3f& from, const Vec3f& to, const Vec3f& up) {
    const Vec3f a = unitOrDefault(from, from);
    const Vec3f b = unitOrDefault(to, to);
    const f32 dot_ab = FloatUtil::clamp(a.dot(b), -1.0f, 1.0f);
    const f32 cross_sign = up.dot(a.cross(b));
    return Angle::atan2Radian(cross_sign, dot_ab);
}

f32 dirPitch(const Vec3f& dir, const Vec3f& up) {
    return -std::asin(FloatUtil::clamp(unitOrDefault(dir, dir).dot(unitOrDefault(up, up)), -1.0f, 1.0f));
}

}  // namespace

RecenterEase recenterEaseIdle() {
    return RecenterEase{};
}

RecenterEase recenterEaseBegin(const Vec3f& target_dir, f32 target_pitch, f32 length_seconds) {
    RecenterEase ease{};
    ease.active = true;
    ease.time = 0.0f;
    ease.length = length_seconds > 1.0e-4f ? length_seconds : kRecenterEaseSeconds;
    ease.target_dir = target_dir;
    ease.target_pitch = target_pitch;
    ease.yaw = target_dir.squared() > 1.0e-8f;
    return ease;
}

RecenterEaseStep recenterEaseStep(const RecenterEase& ease_in, const Vec3f& dir, const Vec3f& up) {
    RecenterEaseStep result{};
    result.dir = dir;
    result.ease = ease_in;
    if (!ease_in.active || ease_in.length <= 0.0f) {
        result.done = !ease_in.active;
        return result;
    }
    const f32 before = smooth01(ease_in.time / ease_in.length);
    RecenterEase ease = ease_in;
    ease.time += kCamStepDt;
    const f32 after = smooth01(ease.time / ease_in.length);
    const f32 part = after >= 1.0f ? 1.0f : (after - before) / (1.0f - before);
    Vec3f next = unitOrDefault(dir, dir);
    if (ease.yaw) {
        const Vec3f target = planeHeading(ease.target_dir, up);
        const f32 angle = signedAngleAbout(next, target, up) * part;
        next = unitOrDefault(rotateAround(next, up, angle), next);
    }
    const f32 pitch_now = dirPitch(next, up);
    const f32 pitch = pitch_now + (ease.target_pitch - pitch_now) * part;
    next = dirFromHeadingPitch(planeHeading(next, up), up, pitch);
    next = settleDirPitch(next, up);
    result.dir = next;
    result.ease = ease;
    result.done = after >= 1.0f;
    if (result.done) {
        result.ease.active = false;
        result.ease.length = 0.0f;
    }
    return result;
}

}  // namespace NebulaOrbit