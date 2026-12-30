// SPDX-FileCopyrightText: 2026 keepvaibin and Nebula-Modernized contributors
// SPDX-License-Identifier: GPL-3.0-only
//
// Gravity frame stepping adapted from keepvaibin/NebulaFreeCam (camera.c frame_step, nfc_math.h v_carry),
// GPL-3.0-only — see THIRD-PARTY-NOTICES.md.

#include "Game/Camera/NebulaOrbitMath.hpp"

#include <algorithm>
#include <cmath>

namespace NebulaOrbit {
namespace {

void normalizeVec(Vec3f* pVec) {
    const f32 len = pVec->length();
    if (len > 1.0e-8f) {
        *pVec /= len;
    }
}

Vec3f unitOrDefault(const Vec3f& v, const Vec3f& fallback) {
    if (v.squared() < 1.0e-8f) {
        return fallback;
    }
    Vec3f out = v;
    normalizeVec(&out);
    return out;
}

f32 acosOf(f32 x) {
    const f32 c = FloatUtil::clamp(x, -1.0f, 1.0f);
    return Angle::atan2Radian(NebulaSqrt(std::max(0.0f, 1.0f - c * c)), c);
}

Vec3f projectOnPlane(const Vec3f& v, const Vec3f& normal_unit) {
    return v - normal_unit * v.dot(normal_unit);
}

Vec3f leastAlignedAxis(const Vec3f& axis_unit) {
    const f32 ax = fabsf(axis_unit.x);
    const f32 ay = fabsf(axis_unit.y);
    const f32 az = fabsf(axis_unit.z);
    if (ax <= ay && ax <= az) {
        return Vec3f(1.0f, 0.0f, 0.0f);
    }
    if (ay <= az) {
        return Vec3f(0.0f, 1.0f, 0.0f);
    }
    return Vec3f(0.0f, 0.0f, 1.0f);
}

Vec3f stablePerp(const Vec3f& axis_unit, const Vec3f& preferred) {
    Vec3f perp = projectOnPlane(preferred, axis_unit);
    if (perp.squared() < 1.0e-8f) {
        perp = axis_unit.cross(leastAlignedAxis(axis_unit));
    }
    return unitOrDefault(perp, preferred);
}

Vec3f keepHemisphere(const Vec3f& v, const Vec3f& prev) {
    if (prev.squared() > 1.0e-8f && v.dot(prev) < 0.0f) {
        Vec3f flipped = v;
        flipped.scale(-1.0f);
        return flipped;
    }
    return v;
}

Vec3f continuousTwistAxis(const Vec3f& from_up, const Vec3f& view_dir, const Vec3f& prev_axis) {
    Vec3f view = unitOrDefault(view_dir, Vec3f(0.0f, 0.0f, 1.0f));
    Vec3f axis = from_up.cross(view);
    if (axis.squared() < 1.0e-8f) {
        axis = prev_axis;
    }
    if (axis.squared() < 1.0e-8f) {
        axis = from_up.cross(leastAlignedAxis(from_up));
    }
    axis = unitOrDefault(axis, Vec3f(0.0f, 1.0f, 0.0f));
    return keepHemisphere(axis, prev_axis);
}

struct SlerpUpStep {
    Vec3f up{};
    Vec3f axis{};
    f32 angle = 0.0f;
};

SlerpUpStep slerpUpStep(const Vec3f& from_up, const Vec3f& to_up, f32 rate, f32 max_step, const Vec3f& view_dir,
                        const Vec3f& prev_axis) {
    Vec3f a = unitOrDefault(from_up, Vec3f(0.0f, 1.0f, 0.0f));
    Vec3f b = unitOrDefault(to_up, Vec3f(0.0f, 1.0f, 0.0f));
    const f32 d = FloatUtil::clamp(a.dot(b), -1.0f, 1.0f);
    Vec3f axis = a.cross(b);
    if (axis.squared() < 1.0e-8f || d < -0.999f) {
        axis = continuousTwistAxis(a, view_dir, prev_axis);
    }
    if (axis.squared() < 1.0e-8f) {
        return SlerpUpStep{b, Vec3f(0.0f, 1.0f, 0.0f), 0.0f};
    }
    // Non-degenerate a.cross(b) is already the right-handed shortest-arc axis.
    // Flipping it would rotate a away from b. Hemisphere is only for the 180°
    // branch above, where +axis and -axis reach the same target.
    axis = unitOrDefault(axis, Vec3f(0.0f, 1.0f, 0.0f));
    const f32 total = acosOf(d);
    f32 step = total * FloatUtil::clamp(rate, 0.0f, 1.0f);
    if (max_step > 0.0001f && step > max_step) {
        step = max_step;
    }
    const Vec3f next_up = unitOrDefault(rotateAround(a, axis, step), b);
    return SlerpUpStep{next_up, axis, step};
}

f32 smoothstep01(f32 t) {
    const f32 x = FloatUtil::clamp(t, 0.0f, 1.0f);
    return x * x * (3.0f - 2.0f * x);
}

f32 saturate01(f32 x) {
    return FloatUtil::clamp(x, 0.0f, 1.0f);
}

f32 easeExponential(f32 dt, f32 tau) {
    if (tau < 1.0e-6f) {
        return 1.0f;
    }
    return 1.0f - std::exp(-dt / tau);
}

Vec3f lerpVec3(const Vec3f& a, const Vec3f& b, f32 t) {
    const f32 u = FloatUtil::clamp(t, 0.0f, 1.0f);
    return a + (b - a) * u;
}

f32 signedElevation(const Vec3f& offset, const Vec3f& up) {
    const f32 span = offset.length();
    if (span < 0.0001f || up.squared() < 1.0e-8f) {
        return 0.0f;
    }
    const Vec3f off_n = unitOrDefault(offset, offset);
    const Vec3f up_n = unitOrDefault(up, up);
    const f32 s = FloatUtil::clamp(off_n.dot(up_n), -1.0f, 1.0f);
    Vec3f flat = offset - up_n * offset.dot(up_n);
    f32 horiz = flat.length();
    if (horiz < 0.0001f) {
        horiz = 0.0001f;
    }
    return Angle::atan2Radian(s * span, horiz);
}

Vec3f setElevation(const Vec3f& offset, const Vec3f& up, f32 want, const Vec3f& prev_flat) {
    const f32 span = offset.length();
    const Vec3f axis_up = unitOrDefault(up, up);
    Vec3f flat = offset - axis_up * offset.dot(axis_up);
    if (flat.squared() < 1.0e-8f) {
        flat = prev_flat.squared() > 1.0e-8f ? projectOnPlane(prev_flat, axis_up) : axis_up.cross(leastAlignedAxis(axis_up));
    }
    const Vec3f flat_dir = unitOrDefault(flat, flat);
    return (flat_dir * cosf(want) + axis_up * sinf(want)) * span;
}

f32 towardZero(f32 value, f32 step) {
    if (value > step) {
        return value - step;
    }
    if (value < -step) {
        return value + step;
    }
    return 0.0f;
}

bool severePull(f32 want, f32 clear) {
    if (want < 150.0f) {
        return true;
    }
    if (clear > 1.0f && (clear - want) > clear * 0.4f) {
        return true;
    }
    return false;
}

f32 angleBetween(const Vec3f& a, const Vec3f& b) {
    const Vec3f au = unitOrDefault(a, a);
    const Vec3f bu = unitOrDefault(b, b);
    return Angle::atan2Radian(au.cross(bu).length(), au.dot(bu));
}

f32 easeExp(f32 dt, f32 tau) {
    if (tau <= 1.0e-5f) {
        return 1.0f;
    }
    return 1.0f - std::exp(-dt / tau);
}

f32 gravityStepShare(f32 stepped_angle) {
    const f32 t = (stepped_angle - kGravityStepLo) / (kGravityStepHi - kGravityStepLo);
    return 1.0f - smoothstep01(t);
}

Vec3f flipSpareAxis(const Vec3f& forward, const Vec3f& up) {
  // Right relative to forward; head-over-heels at near-180 without roll (NebulaFreeCam).
    Vec3f fwd = unitOrDefault(projectOnPlane(forward, up), forward);
    if (fwd.squared() < 1.0e-8f) {
        fwd = unitOrDefault(forward, Vec3f(0.0f, 0.0f, 1.0f));
    }
    Vec3f spare = fwd.cross(up);
    spare.scale(-1.0f);
    return unitOrDefault(spare, continuousTwistAxis(up, fwd, Vec3f{}));
}

Vec3f rotateToward(const Vec3f& a_in, const Vec3f& b_in, f32 most, const Vec3f& spare) {
    const Vec3f a = unitOrDefault(a_in, a_in);
    const Vec3f b = unitOrDefault(b_in, b_in);
    const f32 angle = angleBetween(a, b);
    if (angle <= most) {
        return b;
    }
    Vec3f axis = a.cross(b);
    if (axis.squared() < 1.0e-8f) {
        axis = spare;
    }
    axis = unitOrDefault(axis, spare);
    return unitOrDefault(rotateAround(a, axis, most), a);
}

f32 smoothDamp(f32 current, f32 target, f32* vel, f32 smooth_time) {
    const f32 time = std::max(0.0001f, smooth_time);
    const f32 omega = 2.0f / time;
    const f32 dt = kCamStepDt;
    const f32 x = omega * dt;
    const f32 exp = 1.0f / (1.0f + x + 0.48f * x * x + 0.235f * x * x * x);
    const f32 change = current - target;
    const f32 temp = (*vel + omega * change) * dt;
    *vel = (*vel - omega * temp) * exp;
    return target + (change + temp) * exp;
}

Vec3f slerpDir(const Vec3f& from, const Vec3f& to, f32 t, const Vec3f& prev_axis) {
    const Vec3f a = unitOrDefault(from, from);
    const Vec3f b = unitOrDefault(to, to);
    const f32 d = FloatUtil::clamp(a.dot(b), -1.0f, 1.0f);
    if (d > 0.9995f) {
        return unitOrDefault(lerpVec3(a, b, t), b);
    }
    Vec3f axis = a.cross(b);
    if (axis.squared() < 1.0e-8f) {
        axis = continuousTwistAxis(a, prev_axis.squared() > 1.0e-8f ? prev_axis : Vec3f(0.0f, 1.0f, 0.0f), prev_axis);
    }
    const f32 angle = acosOf(d) * FloatUtil::clamp(t, 0.0f, 1.0f);
    return unitOrDefault(rotateAround(a, axis, angle), b);
}

// Rotate `v` by the same swing that takes from_dir to to_dir, holding a 180° axis.
Vec3f transportWithDir(const Vec3f& v, const Vec3f& from_dir, const Vec3f& to_dir, const Vec3f& prev_axis) {
    const Vec3f a = unitOrDefault(from_dir, from_dir);
    const Vec3f b = unitOrDefault(to_dir, to_dir);
    const f32 d = FloatUtil::clamp(a.dot(b), -1.0f, 1.0f);
    if (d > 0.9995f) {
        return v;
    }
    Vec3f axis = a.cross(b);
    if (axis.squared() < 1.0e-8f) {
        if (d > 0.0f) {
            return v;
        }
        axis = continuousTwistAxis(a, prev_axis.squared() > 1.0e-8f ? prev_axis : Vec3f(0.0f, 1.0f, 0.0f), prev_axis);
    }
    axis = unitOrDefault(axis, axis);
    return unitOrDefault(rotateAround(v, axis, acosOf(d)), v);
}

Pose orthonormalPose(const Pose& pose) {
    Pose out = pose;
    Vec3f look = pose.at - pose.eye;
    if (look.squared() < 1.0e-8f) {
        return out;
    }
    look = unitOrDefault(look, look);
    Vec3f up = projectOnPlane(pose.up, look);
    if (up.squared() < 1.0e-8f) {
        up = pose.up;
    }
    out.up = unitOrDefault(up, pose.up);
    return out;
}

}  // namespace

Pull pullStart() {
    return Pull{};
}

ViewBlend viewBlendIdle() {
    ViewBlend blend{};
    blend.from.up.set(0.0f, 1.0f, 0.0f);
    blend.from.fov = 45.0f;
    blend.up = blend.from.up;
    blend.right.set(1.0f, 0.0f, 0.0f);
    return blend;
}

ViewBlend viewBlendBegin(const Pose& from) {
    ViewBlend blend{};
    blend.active = true;
    blend.frame = 0;
    blend.from = orthonormalPose(from);
    if (blend.from.fov < 2.0f || blend.from.fov > 178.0f) {
        blend.from.fov = 45.0f;
    }
    blend.up = blend.from.up;
    Vec3f look = blend.from.at - blend.from.eye;
    if (look.squared() > 1.0e-8f) {
        look = unitOrDefault(look, look);
        blend.right = unitOrDefault(look.cross(blend.up), Vec3f(1.0f, 0.0f, 0.0f));
        blend.twist_axis = blend.right;
    } else {
        blend.right.set(1.0f, 0.0f, 0.0f);
    }
    return blend;
}

OrbitCam camStart() {
    OrbitCam cam{};
    cam.dir.set(0.0f, 0.0f, 1.0f);
    cam.dist = 400.0f;
    cam.up.set(0.0f, 1.0f, 0.0f);
    cam.pic_up.set(0.0f, 1.0f, 0.0f);
    cam.right.set(1.0f, 0.0f, 0.0f);
    return cam;
}

GravityTracker gravityTrackerStart() {
    GravityTracker tracker{};
    tracker.up.set(0.0f, 1.0f, 0.0f);
    tracker.last_target.set(0.0f, 1.0f, 0.0f);
    return tracker;
}

bool finiteVec(const Vec3f& v) {
    return v.x == v.x && v.y == v.y && v.z == v.z && (v.x - v.x) == 0.0f && (v.y - v.y) == 0.0f && (v.z - v.z) == 0.0f;
}

Vec3f localUp(const Vec3f& gravity) {
    Vec3f out;
    if (!gravityUpFromVector(gravity, &out)) {
        return Vec3f(0.0f, 1.0f, 0.0f);
    }
    return out;
}

bool gravityUpFromVector(const Vec3f& gravity, Vec3f* out) {
    if (out == nullptr || !finiteVec(gravity) || gravity.squared() < 1.0e-8f) {
        return false;
    }
    Vec3f up = gravity;
    normalizeVec(&up);
    up.scale(-1.0f);
    *out = up;
    return true;
}

Vec3f holdGravityUp(const Vec3f& previous, const Vec3f& raw) {
    if (finiteVec(raw) && raw.squared() > 1.0e-8f) {
        return unitOrDefault(raw, previous);
    }
    if (finiteVec(previous) && previous.squared() > 1.0e-8f) {
        return unitOrDefault(previous, Vec3f(0.0f, 1.0f, 0.0f));
    }
    return Vec3f(0.0f, 1.0f, 0.0f);
}

Vec3f selectContinuousUp(const Vec3f& previous, const Vec3f& primary, const Vec3f& alternate) {
    const bool primary_ok = finiteVec(primary) && primary.squared() > 1.0e-8f;
    if (primary_ok) {
        // Primary is Mario's continuity-filtered gravity (or the bee position sample).
        // Voting against a stale alternate locked the camera on the previous face after
        // a real cube/wall switch: once alternate matched `previous`, primary never won.
        // Oscillating lips are rejected by the spherical tracker, not by this selector.
        return unitOrDefault(primary, holdGravityUp(previous, previous));
    }
    if (finiteVec(alternate) && alternate.squared() > 1.0e-8f) {
        return unitOrDefault(alternate, holdGravityUp(previous, previous));
    }
    return holdGravityUp(previous, previous);
}

GravityTracker gravityTrackerStep(const GravityTracker& now, const Vec3f& raw_in, const Vec3f& ref_dir) {
    (void)ref_dir;
    GravityTracker next = now;
    const Vec3f previous = now.ready ? now.last_target : Vec3f(0.0f, 1.0f, 0.0f);
    next.up = holdGravityUp(previous, raw_in);
    next.ready = true;
    return next;
}

Vec3f rotateAround(const Vec3f& v, const Vec3f& axis, f32 angle) {
    if (axis.squared() < 1.0e-8f) {
        return v;
    }
    Vec3f k = axis;
    normalizeVec(&k);
    const f32 c = cosf(angle);
    const f32 s = sinf(angle);
    const Vec3f kxv = k.cross(v);
    const f32 kdv = k.dot(v);
    return v * c + kxv * s + k * (kdv * (1.0f - c));
}

Vec3f slerpUp(const Vec3f& from_up, const Vec3f& to_up, f32 rate, f32 max_step, const Vec3f& ref_dir) {
    return slerpUp(from_up, to_up, rate, max_step, ref_dir, Vec3f{});
}

Vec3f slerpUp(const Vec3f& from_up, const Vec3f& to_up, f32 rate, f32 max_step, const Vec3f& ref_dir, const Vec3f& prev_axis) {
    return slerpUpStep(from_up, to_up, rate, max_step, ref_dir, prev_axis).up;
}

Pose poseFromOrbit(const Vec3f& watch, const Vec3f& dir, f32 dist, const Vec3f& up) {
    const Vec3f eye = eyeFromDir(watch, dir, dist);
    Pose pose{};
    pose.eye = eye;
    pose.at = watch;
    pose.up = pictureUp(dir, up);
    pose.fov = 45.0f;
    return pose;
}

Pose poseFromOrbitCam(const OrbitCam& cam) {
    // Query only: align the stored basis to the current look. No twist step, so
    // repeated calls in one tick cannot walk pic_up away from cam.pic_up.
    OrbitCam stable = stabilizeCamBasis(cam);
    Pose pose{};
    pose.eye = eyeFromDir(stable.watch, stable.dir, stable.dist);
    pose.at = stable.watch;
    pose.up = stable.pic_up;
    pose.fov = 45.0f;
    return pose;
}

Pose poseFromGame(const Vec3f& watch, const Vec3f& eye, const Vec3f& up) {
    const DirAndDist pair = dirFromEye(watch, eye);
    Pose pose{};
    pose.eye = eye;
    pose.at = watch;
    pose.up = pictureUpStable(pair.dir, up, up, Vec3f{});
    pose.fov = 45.0f;
    return pose;
}

ViewBlendStep viewBlendStep(const ViewBlend& blend, const Pose& to_in) {
    ViewBlendStep result{};
    result.blend = blend;
    const Pose to = orthonormalPose(to_in);
    if (!blend.active) {
        result.pose = to;
        return result;
    }
    ViewBlend next = blend;
    if (blend.frame <= 0) {
        result.pose = orthonormalPose(blend.from);
        next.frame = 1;
        next.up = result.pose.up;
        Vec3f look = result.pose.at - result.pose.eye;
        if (look.squared() > 1.0e-8f) {
            look = unitOrDefault(look, look);
            next.right = unitOrDefault(look.cross(next.up), blend.right);
        }
        result.blend = next;
        return result;
    }
    next.frame = blend.frame + 1;
    const f32 u = smoothstep01(static_cast< f32 >(blend.frame) / static_cast< f32 >(kViewBlendTotal));
    const DirAndDist from_pair = dirFromEye(blend.from.at, blend.from.eye);
    const DirAndDist to_pair = dirFromEye(to.at, to.eye);
    const Vec3f at = lerpVec3(blend.from.at, to.at, u);
    const Vec3f prev_up = blend.up.squared() > 1.0e-8f ? blend.up : blend.from.up;
    const Vec3f prev_right = blend.right;
    const Vec3f dir = slerpDir(from_pair.dir, to_pair.dir, u, blend.twist_axis.squared() > 1.0e-8f ? blend.twist_axis : prev_up);
    const f32 dist = from_pair.dist + (to_pair.dist - from_pair.dist) * u;
    result.pose.at = at;
    result.pose.eye = eyeFromDir(at, dir, dist);
    // Roll the start picture up toward the target in the current look plane.
    // Gravity-projecting a 180° up slerp lets up run parallel to look and snaps.
    Vec3f look = dir;
    look.scale(-1.0f);
    Vec3f carried_up = projectOnPlane(transportWithDir(blend.from.up, from_pair.dir, dir, blend.twist_axis), look);
    if (carried_up.squared() < 1.0e-8f) {
        carried_up = projectOnPlane(prev_up, look);
    }
    carried_up = unitOrDefault(carried_up, prev_up.squared() > 1.0e-8f ? prev_up : blend.from.up);
    Vec3f target_up = projectOnPlane(to.up, look);
    if (target_up.squared() < 1.0e-8f) {
        target_up = carried_up;
    }
    target_up = unitOrDefault(target_up, carried_up);
    const f32 roll_cos = FloatUtil::clamp(carried_up.dot(target_up), -1.0f, 1.0f);
    const f32 roll_sin = look.dot(carried_up.cross(target_up));
    const f32 roll = Angle::atan2Radian(roll_sin, roll_cos) * u;
    result.pose.up = unitOrDefault(rotateAround(carried_up, look, roll), target_up);
    next.up = result.pose.up;
    next.right = unitOrDefault(look.cross(next.up), prev_right.squared() > 1.0e-8f ? prev_right : Vec3f(1.0f, 0.0f, 0.0f));
    next.twist_axis = unitOrDefault(blend.from.up.cross(to.up), blend.twist_axis);
    const f32 from_fov = blend.from.fov > 1.0f ? blend.from.fov : 45.0f;
    const f32 to_fov = to.fov > 1.0f ? to.fov : from_fov;
    result.pose.fov = from_fov + (to_fov - from_fov) * u;
    result.blend = next;
    if (next.frame > kViewBlendTotal) {
        result.blend.active = false;
        result.pose = to;
        result.pose.fov = to_fov;
        result.blend.up = to.up;
    }
    return result;
}

f32 idleDriftRate(s32 idle_frames) {
    if (idle_frames < kIdleGraceFrames) {
        return 0.0f;
    }
    const f32 t = static_cast< f32 >(idle_frames - kIdleGraceFrames) / static_cast< f32 >(kIdleRampFrames);
    return kIdleDriftCap * smoothstep01(t);
}

f32 adaptiveUpMaxStep(const Vec3f& from_up, const Vec3f& to_up) {
    const f32 total = acosOf(FloatUtil::clamp(unitOrDefault(from_up, from_up).dot(unitOrDefault(to_up, to_up)), -1.0f, 1.0f));
    if (total <= kUpFlipRampAngle) {
        return kUpSmoothMaxStep;
    }
    const f32 t = (total - kUpFlipRampAngle) / (kPi - kUpFlipRampAngle);
    return kUpSmoothMaxStep + (kUpFlipGentleStep - kUpSmoothMaxStep) * smoothstep01(t);
}

Vec3f smoothWatchPos(const Vec3f& smoothed, const Vec3f& raw, const Vec3f& up) {
    Vec3f vel{};
    return smoothWatchPosDamped(smoothed, raw, &vel, up);
}

Vec3f smoothWatchPosDamped(const Vec3f& smoothed, const Vec3f& raw, Vec3f* vel, const Vec3f& up) {
    const Vec3f delta = raw - smoothed;
    if (delta.squared() < 1.0e-8f) {
        if (vel != nullptr) {
            vel->zero();
        }
        return smoothed;
    }
    if (vel == nullptr) {
        const Vec3f axis_up = unitOrDefault(up, Vec3f(0.0f, 1.0f, 0.0f));
        const Vec3f vert = axis_up * delta.dot(axis_up);
        const Vec3f tangent = delta - vert;
        return smoothed + vert * kWatchVertSmooth + tangent * kWatchTangentSmooth;
    }
    Vec3f next = smoothed;
    f32 vx = vel->x;
    f32 vy = vel->y;
    f32 vz = vel->z;
    next.x = smoothDamp(smoothed.x, raw.x, &vx, kWatchSmoothTime);
    next.y = smoothDamp(smoothed.y, raw.y, &vy, kWatchSmoothTime);
    next.z = smoothDamp(smoothed.z, raw.z, &vz, kWatchSmoothTime);
    vel->set(vx, vy, vz);
    (void)up;
    return next;
}

Vec3f carryVec(const Vec3f& v, const Vec3f& from_dir, const Vec3f& to_dir, const Vec3f& flip_spare) {
    const Vec3f a = unitOrDefault(from_dir, from_dir);
    const Vec3f b = unitOrDefault(to_dir, to_dir);
    const Vec3f c = a.cross(b);
    const f32 d = FloatUtil::clamp(a.dot(b), -1.0f, 1.0f);
    if (d < -0.99999f) {
        return rotateAround(v, flip_spare, kPi);
    }
    return v * d + c.cross(v) + c * (c.dot(v) / (1.0f + d));
}

Vec3f stepGravityUp(const Vec3f& before, const Vec3f& target_in, const Vec3f& prev_target, const Vec3f& ref_dir) {
    const Vec3f target = unitOrDefault(target_in, before);
    const Vec3f prev = unitOrDefault(prev_target, target);
    const Vec3f spare = flipSpareAxis(ref_dir, before);
    const f32 stepped = angleBetween(prev, target);
    Vec3f up = before;
    const f32 share = gravityStepShare(stepped);
    if (stepped > 1.0e-6f && share > 0.0f) {
        Vec3f axis = prev.cross(target);
        if (axis.squared() < 1.0e-8f) {
            axis = spare;
        }
        axis = unitOrDefault(axis, spare);
        up = unitOrDefault(rotateAround(up, axis, stepped * share), up);
    }
    const f32 ease = easeExp(kCamStepDt, kGravityEaseTau);
    const f32 max_ease = kGravityMaxTurnRate * kCamStepDt;
    const f32 left = angleBetween(up, target);
    if (left > kGravityFlipAngle) {
        up = rotateAround(before, spare, std::min(left * ease, max_ease));
    } else {
        up = rotateToward(up, target, left * ease, spare);
    }
    up = rotateToward(before, up, max_ease, spare);
    return unitOrDefault(up, before);
}

OrbitCam smoothCamUp(const OrbitCam& cam, const Vec3f& target_up, const Vec3f& ref_dir) {
    return smoothCamUp(cam, target_up, ref_dir, nullptr);
}

OrbitCam smoothCamUp(const OrbitCam& cam, const Vec3f& target_up, const Vec3f& ref_dir, GravityTracker* tracker) {
    const Vec3f before = cam.up;
    const Vec3f target = unitOrDefault(target_up, before);
    const Vec3f prev_target =
        tracker != nullptr && tracker->ready ? unitOrDefault(tracker->last_target, target) : before;
    const Vec3f spare = flipSpareAxis(ref_dir.squared() > 1.0e-8f ? ref_dir : cam.dir, before);

    OrbitCam next = cam;
    next.up = stepGravityUp(before, target, prev_target, ref_dir.squared() > 1.0e-8f ? ref_dir : cam.dir);
    next.twist_axis = spare;
    next.dir = carryVec(cam.dir, before, next.up, spare);
    next.dir = unitOrDefault(projectOnPlane(next.dir, next.up), stablePerp(next.up, cam.dir));
    if (tracker != nullptr) {
        tracker->last_target = target;
        tracker->ready = true;
    }
    return stabilizeCamBasis(next);
}

Vec3f parallelTransportDir(const Vec3f& dir, const Vec3f& from_up, const Vec3f& to_up) {
    return parallelTransportDir(dir, from_up, to_up, Vec3f{});
}

Vec3f parallelTransportDir(const Vec3f& dir, const Vec3f& from_up, const Vec3f& to_up, const Vec3f& prev_axis) {
    Vec3f a = unitOrDefault(from_up, Vec3f(0.0f, 1.0f, 0.0f));
    Vec3f b = unitOrDefault(to_up, Vec3f(0.0f, 1.0f, 0.0f));
    const f32 d = FloatUtil::clamp(a.dot(b), -1.0f, 1.0f);
    Vec3f axis = a.cross(b);
    const f32 s = axis.length();
    if (s < 0.000001f) {
        if (d > 0.0f) {
            return dir;
        }
        axis = continuousTwistAxis(a, dir, prev_axis);
        if (axis.squared() < 1.0e-12f) {
            return dir;
        }
    } else if (d < -0.999f) {
        axis = continuousTwistAxis(a, dir, prev_axis);
    } else {
        axis = unitOrDefault(axis, axis);
    }
    const f32 angle = Angle::atan2Radian(s < 0.000001f ? 0.0f : s, d);
    const f32 turn = (s < 0.000001f && d < 0.0f) ? kPi : angle;
    return unitOrDefault(rotateAround(dir, axis, turn), dir);
}

DirAndDist dirFromEye(const Vec3f& watch, const Vec3f& eye) {
    const Vec3f off = eye - watch;
    const f32 span = off.length();
    if (span < 0.0001f) {
        return DirAndDist{Vec3f(0.0f, 0.0f, 1.0f), 400.0f};
    }
    return DirAndDist{unitOrDefault(off, off), span};
}

Vec3f eyeFromDir(const Vec3f& watch, const Vec3f& dir, f32 dist) {
    const Vec3f d = unitOrDefault(dir, Vec3f(0.0f, 0.0f, 1.0f));
    return watch + d * dist;
}

bool watchTeleported(const Vec3f& prev, const Vec3f& next) {
    return (next - prev).length() > kTeleportWatch;
}

OrbitCam snapCamToPose(const Vec3f& watch, const Vec3f& eye, const Vec3f& up) {
    const DirAndDist pair = dirFromEye(watch, eye);
    Vec3f offset = pair.dir * pair.dist;
    const Vec3f clamped = clampDirPitch(offset, up);
    OrbitCam cam{};
    cam.ready = true;
    cam.dir = clamped;
    cam.dist = pair.dist;
    cam.up = up;
    cam.watch = watch;
    cam.pic_up = pictureUp(clamped, up);
    Vec3f look = clamped;
    look.scale(-1.0f);
    cam.right = unitOrDefault(look.cross(cam.pic_up), Vec3f(1.0f, 0.0f, 0.0f));
    cam.twist_axis = cam.right;
    cam.basis_ready = true;
    return cam;
}

f32 applySoftPitchDelta(f32 elev, f32 delta, f32 lo, f32 hi, f32 soft) {
    if (delta > 0.0f) {
        const f32 room = hi - elev;
        if (room <= 0.0f) {
            return elev;
        }
        const f32 band = soft > 1.0e-6f ? soft : 1.0e-6f;
        return elev + std::min(delta * saturate01(room / band), room);
    }
    if (delta < 0.0f) {
        const f32 room = elev - lo;
        if (room <= 0.0f) {
            return elev;
        }
        const f32 band = soft > 1.0e-6f ? soft : 1.0e-6f;
        return elev + std::max(delta * saturate01(room / band), -room);
    }
    return elev;
}

f32 runPitchSettleElev(f32 elev, f32 lo, f32 quiet_seconds, f32 stick_power, f32 dt, bool enabled) {
    if (!enabled || quiet_seconds < kRunPitchSettleQuiet || stick_power < 0.3f || elev >= lo) {
        return elev;
    }
    const f32 k = easeExponential(dt, 0.45f);
    return elev + (lo - elev) * k;
}

Vec3f turnDir(const Vec3f& dir, const Vec3f& up, f32 yaw, f32 pitch) {
    Vec3f axis = up;
    if (axis.squared() < 1.0e-8f) {
        axis.set(0.0f, 1.0f, 0.0f);
    }
    axis = unitOrDefault(axis, axis);
    Vec3f off = unitOrDefault(dir, dir) * 400.0f;
    off = rotateAround(off, axis, yaw);
    const f32 elev = signedElevation(off, axis);
    const f32 next_elev = applySoftPitchDelta(elev, pitch, kPitchLow, kPitchHigh, kPitchSoft);
    off = setElevation(off, axis, next_elev, off);
    return unitOrDefault(off, off);
}

Vec3f clampDirPitch(const Vec3f& offset, const Vec3f& up) {
    const f32 span = offset.length();
    if (span < 0.0001f) {
        return Vec3f(0.0f, 0.0f, 1.0f);
    }
    const f32 elev = signedElevation(offset, up);
    const f32 want = FloatUtil::clamp(elev, kPitchLow, kPitchHigh);
    if (fabsf(want - elev) < 0.00001f) {
        return unitOrDefault(offset, offset);
    }
    return unitOrDefault(setElevation(offset, up, want, offset), offset);
}

Vec3f settleDirPitch(const Vec3f& dir, const Vec3f& up) {
    const Vec3f offset = unitOrDefault(dir, dir) * 400.0f;
    const f32 elev = signedElevation(offset, up);
    const f32 want = FloatUtil::clamp(elev, kPitchLow, kPitchHigh);
    if (fabsf(want - elev) < 0.00001f) {
        return unitOrDefault(dir, dir);
    }
    f32 next = elev;
    if (elev > kPitchHigh) {
        next = elev - kPitchSettleStep;
        if (next < kPitchHigh) {
            next = kPitchHigh;
        }
    } else if (elev < kPitchLow) {
        next = elev + kPitchSettleStep;
        if (next > kPitchLow) {
            next = kPitchLow;
        }
    }
    return unitOrDefault(setElevation(offset, up, next, offset), dir);
}

Vec3f pictureUp(const Vec3f& dir, const Vec3f& up) {
    return pictureUpStable(dir, up, up, Vec3f{});
}

Vec3f pictureUpStable(const Vec3f& dir, const Vec3f& gravity_up, const Vec3f& prev_up, const Vec3f& prev_right) {
    Vec3f g_up = gravity_up;
    if (g_up.squared() < 1.0e-8f) {
        g_up = prev_up.squared() > 1.0e-8f ? prev_up : Vec3f(0.0f, 1.0f, 0.0f);
    }
    g_up = unitOrDefault(g_up, g_up);
    Vec3f look = unitOrDefault(dir, dir);
    look.scale(-1.0f);
    Vec3f projected = projectOnPlane(g_up, look);
    if (projected.squared() < 1.0e-8f) {
        projected = projectOnPlane(prev_up, look);
    }
    if (projected.squared() < 1.0e-8f && prev_right.squared() > 1.0e-8f) {
        projected = prev_right.cross(look);
    }
    if (projected.squared() < 1.0e-8f) {
        projected = stablePerp(look, prev_up.squared() > 1.0e-8f ? prev_up : g_up);
    }
    Vec3f up = unitOrDefault(projected, g_up);
    // Align to the previous picture, do not twist-smooth here. Twist belongs to
    // the once-per-tick camera state; applying kBasisTwistRate in this query
    // made every stabilizeCamBasis call walk the horizon again.
    if (prev_up.squared() > 1.0e-8f) {
        const Vec3f carried = projectOnPlane(prev_up, look);
        if (carried.squared() > 1.0e-8f && projected.squared() < 1.0e-6f) {
            up = unitOrDefault(carried, up);
        }
    }
    // Keep the previous picture only while the reference up is still on that
    // side. A 180° gravity or blend inversion must be allowed to cross; locking
    // the hemisphere held +Y until the last blend frame and then snapped.
    if (prev_up.squared() > 1.0e-8f && g_up.dot(prev_up) >= 0.0f) {
        up = keepHemisphere(up, prev_up);
    }
    return up;
}

Vec3f displayPictureUp(const Vec3f& look_in, const Vec3f& pic, const Vec3f& prev_pic, const Vec3f& prev_right) {
    Vec3f look = look_in;
    if (look.squared() < 1.0e-8f) {
        look = Vec3f(0.0f, 0.0f, 1.0f);
    } else {
        look = unitOrDefault(look, look);
    }
    Vec3f projected = projectOnPlane(pic, look);
    if (projected.squared() > 1.0e-8f) {
        return unitOrDefault(projected, pic);
    }
    projected = projectOnPlane(prev_pic, look);
    if (projected.squared() > 1.0e-8f) {
        return unitOrDefault(projected, prev_pic);
    }
    if (prev_right.squared() > 1.0e-8f) {
        projected = prev_right.cross(look);
        if (projected.squared() > 1.0e-8f) {
            return unitOrDefault(projected, prev_pic.squared() > 1.0e-8f ? prev_pic : pic);
        }
    }
    return stablePerp(look, prev_pic.squared() > 1.0e-8f ? prev_pic : pic);
}

OrbitCam stabilizeCamBasis(const OrbitCam& cam) {
    OrbitCam next = cam;
    const Vec3f prev_up = cam.basis_ready ? cam.pic_up : cam.up;
    const Vec3f prev_right = cam.basis_ready ? cam.right : Vec3f{};
    // Idempotent orthonormal alignment. Safe to call from queries and from
    // several state updates in the same tick.
    next.pic_up = pictureUpStable(cam.dir, cam.up, prev_up, prev_right);
    Vec3f look = unitOrDefault(cam.dir, cam.dir);
    look.scale(-1.0f);
    Vec3f right = look.cross(next.pic_up);
    if (right.squared() < 1.0e-8f) {
        right = prev_right.squared() > 1.0e-8f ? prev_right : stablePerp(look, next.pic_up);
    }
    next.right = unitOrDefault(right, prev_right.squared() > 1.0e-8f ? prev_right : Vec3f(1.0f, 0.0f, 0.0f));
    // look.cross(pic_up) already fixes the right-handed frame. Flipping right to
    // match prev_right after a >180° yaw makes right.cross(look) invert pic_up.
    next.pic_up = unitOrDefault(next.right.cross(look), next.pic_up);
    next.basis_ready = true;
    return next;
}

Vec3f blendDir(const Vec3f& from, const Vec3f& to, f32 t) {
    return blendDir(from, to, t, Vec3f{});
}

Vec3f blendDir(const Vec3f& from, const Vec3f& to, f32 t, const Vec3f& prev_axis) {
    const Vec3f a = unitOrDefault(from, from);
    const Vec3f b = unitOrDefault(to, to);
    const f32 dot_ab = FloatUtil::clamp(a.dot(b), -1.0f, 1.0f);
    if (dot_ab > 0.9995f) {
        return b;
    }
    const f32 rate = FloatUtil::clamp(t, 0.0f, 1.0f);
    Vec3f axis = a.cross(b);
    if (axis.squared() < 1.0e-8f) {
        axis = continuousTwistAxis(a, from, prev_axis);
        return unitOrDefault(rotateAround(a, axis, kPi * rate), b);
    }
    axis = unitOrDefault(axis, axis);
    const f32 angle = acosOf(dot_ab) * rate;
    return unitOrDefault(rotateAround(a, axis, angle), b);
}

f32 stepDist(f32 now, f32 target, f32 rate) {
    return now + (target - now) * FloatUtil::clamp(rate, 0.0f, 1.0f);
}

OrbitCam updateFreeCam(const OrbitCam& cam, const Vec3f& watch, const Vec3f& game_eye, const Vec3f& up) {
    OrbitCam next = cam;
    const DirAndDist pair = dirFromEye(watch, game_eye);
    const f32 target_dist = pair.dist;
    if (!cam.ready) {
        return snapCamToPose(watch, game_eye, up);
    }
    if (watchTeleported(cam.watch, watch)) {
        return snapCamToPose(watch, game_eye, up);
    }
    Vec3f vel = cam.watch_vel;
    next.watch = smoothWatchPosDamped(cam.watch, watch, &vel, up);
    next.watch_vel = vel;
    next.dir = settleDirPitch(cam.dir, up);
    next.up = up;
    next.dist = stepDist(cam.dist, target_dist, kDistSmooth);
    next.ready = true;
    return stabilizeCamBasis(next);
}

OrbitCam updateLockedCam(const OrbitCam& cam, const Vec3f& watch, const Vec3f& game_eye, const Vec3f& up) {
    OrbitCam next = updateFreeCam(cam, watch, game_eye, up);
    const Vec3f target = dirFromEye(watch, game_eye).dir;
    next.dir = blendDir(next.dir, target, kLockBlendRate, cam.twist_axis);
    next.dir = settleDirPitch(next.dir, up);
    return stabilizeCamBasis(next);
}

OrbitCam cameraChange(const OrbitCam& cam, const Vec3f& watch, const Vec3f& up) {
    // Watch damping runs once in updateFreeCam later this tick. Smoothing here
    // as well applied SmoothDamp twice on camera-kind changes and hitched.
    (void)watch;
    (void)up;
    return cam;
}

OrbitCam resetStepDir(const OrbitCam& cam, const Vec3f& target_dir, f32 step) {
    OrbitCam next = cam;
    next.dir = blendDir(cam.dir, target_dir, step, cam.twist_axis);
    return stabilizeCamBasis(next);
}

bool resetDoneDir(const OrbitCam& cam, const Vec3f& target_dir) {
    return unitOrDefault(cam.dir, cam.dir).dot(unitOrDefault(target_dir, target_dir)) > 0.999f;
}

f32 cameraYaw(f32 look_yaw, bool invert_x) {
    if (invert_x) {
        return look_yaw;
    }
    return -look_yaw;
}

OrbitCam addLookDir(const OrbitCam& cam, const Vec3f& up, f32 yaw, f32 pitch, bool invert_y) {
    f32 dy = pitch;
    if (invert_y) {
        dy = -pitch;
    }
    OrbitCam next = cam;
    next.dir = turnDir(cam.dir, up, yaw, dy);
    next.up = up;
    return stabilizeCamBasis(next);
}

OrbitCam applyRunPitchSettle(const OrbitCam& cam, const Vec3f& up, f32 quiet_seconds, f32 stick_power, f32 dt,
                             bool enabled) {
    if (!enabled || !cam.ready) {
        return cam;
    }
    const Vec3f offset = unitOrDefault(cam.dir, cam.dir) * 400.0f;
    const f32 elev = signedElevation(offset, up);
    const f32 settled = runPitchSettleElev(elev, kPitchLow, quiet_seconds, stick_power, dt, enabled);
    if (fabsf(settled - elev) < 1.0e-6f) {
        return cam;
    }
    OrbitCam next = cam;
    next.dir = unitOrDefault(setElevation(offset, up, settled, offset), cam.dir);
    next.up = up;
    return stabilizeCamBasis(next);
}

OrbitCam idleDriftDir(const OrbitCam& cam, const Vec3f& target_dir, bool locked, bool idle, f32 rate) {
    if (!locked || !idle || rate < 0.000001f) {
        return cam;
    }
    OrbitCam next = cam;
    next.dir = blendDir(cam.dir, target_dir, FloatUtil::clamp(rate, 0.0f, 1.0f), cam.twist_axis);
    return stabilizeCamBasis(next);
}

f32 pullDistance(const Vec3f& at, const Vec3f& eye, const Vec3f& hit, f32 margin) {
    const Vec3f pulled = pullIn(at, eye, hit, margin);
    return (pulled - at).length();
}

f32 softenWallPull(const Vec3f& ray_dir, const Vec3f& hit_normal, f32 want, f32 clear) {
    if (clear < 1.0f || want + 1.0f >= clear) {
        return want;
    }
    const Vec3f ray = unitOrDefault(ray_dir, ray_dir);
    Vec3f normal = hit_normal;
    if (normal.squared() < 1.0e-8f) {
        return want;
    }
    normal = unitOrDefault(normal, normal);
    const f32 facing = fabsf(normal.dot(ray));
    if (facing < 0.55f && (clear - want) > clear * 0.22f) {
        const f32 floor = clear * 0.74f;
        if (want < floor) {
            return floor;
        }
    }
    return want;
}

Vec3f smoothGravityUp(const Vec3f& smoothed, const Vec3f& raw, const Vec3f& ref_dir) {
    return smoothGravityUp(smoothed, raw, ref_dir, nullptr);
}

Vec3f smoothGravityUp(const Vec3f& smoothed, const Vec3f& raw, const Vec3f& ref_dir, Vec3f* twist_axis) {
    const Vec3f before = unitOrDefault(smoothed, raw);
    const Vec3f target = unitOrDefault(raw, before);
    const Vec3f stepped = stepGravityUp(before, target, before, ref_dir);
    if (twist_axis != nullptr) {
        *twist_axis = flipSpareAxis(ref_dir, before);
    }
    return stepped;
}

Pull pullStep(const Pull& now, f32 want, f32 clear, bool blocked) {
    Pull next = now;
    f32 target = clear;
    if (blocked) {
        next.hit_frames = now.hit_frames + 1;
        const bool already = now.ready && now.dist + 8.0f < clear;
        const bool held = now.last_blocked && fabsf(want - now.last_want) < 12.0f;
        if (severePull(want, clear) || next.hit_frames >= kPullGrace || already || held) {
            target = want;
        }
    } else {
        next.hit_frames = 0;
        // Hold the pulled distance for the first unblocked tick so a one-frame graze cannot pump in and out.
        if (now.last_blocked && now.hit_frames > 0 && now.ready && now.dist + 4.0f < clear) {
            target = now.dist;
        }
    }
    next.last_want = want;
    next.last_blocked = blocked;
    if (!now.ready) {
        next.ready = true;
        next.dist = target;
        next.vel = 0.0f;
        return next;
    }
    f32 vel = now.vel;
    f32 dist = smoothDamp(now.dist, target, &vel, blocked ? kPullSmoothTime * 0.55f : kPullSmoothTime);
    if (!blocked && dist < now.dist) {
        dist = now.dist;
        vel = 0.0f;
    }
    if (blocked && dist > now.dist && target < now.dist) {
        dist = now.dist + (target - now.dist) * kPullInRate;
        vel = (dist - now.dist) / kCamStepDt;
    }
    if (!blocked) {
        f32 step = (target - now.dist) * kPullOutRate;
        if (step > kPullOutStep) {
            step = kPullOutStep;
        }
        const f32 eased = now.dist + step;
        if (eased < dist) {
            dist = eased;
            vel = (dist - now.dist) / kCamStepDt;
        }
    }
    next.dist = dist;
    next.vel = vel;
    if (next.dist > clear) {
        next.dist = clear;
        next.vel = 0.0f;
    }
    if (next.dist < 40.0f) {
        next.dist = 40.0f;
        next.vel = 0.0f;
    }
    return next;
}

Vec3f pullIn(const Vec3f& at, const Vec3f& eye, const Vec3f& hit, f32 margin) {
    const Vec3f to_eye = eye - at;
    const f32 span = to_eye.length();
    if (span < 0.0001f) {
        return eye;
    }
    const Vec3f to_hit = hit - at;
    const f32 hit_span = to_hit.length();
    if (hit_span < 0.0001f || hit_span >= span) {
        return eye;
    }
    f32 keep = hit_span - margin;
    if (keep < 40.0f) {
        keep = 40.0f;
    }
    if (keep >= span) {
        return eye;
    }
    return at + unitOrDefault(to_eye, to_eye) * keep;
}

Pose applyOrbit(const Vec3f& eye, const Vec3f& at, const Vec3f& up, f32 yaw, f32 pitch) {
    const DirAndDist pair = dirFromEye(at, eye);
    const Vec3f turned = turnDir(pair.dir, up, yaw, pitch);
    Pose pose{};
    pose.eye = eyeFromDir(at, turned, pair.dist);
    pose.at = at;
    pose.up = pictureUp(turned, up);
    pose.fov = 45.0f;
    return pose;
}

Offset addLook(const Offset& offset, f32 yaw, f32 pitch, bool invert_y) {
    f32 dy = pitch;
    if (invert_y) {
        dy = -pitch;
    }
    Offset out = offset;
    out.yaw += yaw;
    out.pitch += dy;
    return out;
}

Offset resetStep(const Offset& offset, f32 step) {
    Offset out = offset;
    out.yaw = towardZero(offset.yaw, step);
    out.pitch = towardZero(offset.pitch, step);
    return out;
}

bool resetDone(const Offset& offset) {
    return fabsf(offset.yaw) < 0.0001f && fabsf(offset.pitch) < 0.0001f;
}

Offset idleDrift(const Offset& offset, bool locked, bool idle, f32 rate) {
    if (!locked || !idle) {
        return offset;
    }
    const f32 keep = 1.0f - FloatUtil::clamp(rate, 0.0f, 1.0f);
    Offset out = offset;
    out.yaw = offset.yaw * keep;
    out.pitch = offset.pitch * keep;
    return out;
}

}  // namespace NebulaOrbit
