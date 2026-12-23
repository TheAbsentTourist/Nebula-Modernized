#include "Game/Camera/NebulaOrbitMath.hpp"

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
    return Angle::atan2Radian(NebulaSqrt(maxOf(0.0f, 1.0f - c * c)), c);
}

Vec3f flipAxisNear180(const Vec3f& from_up, const Vec3f& view_dir) {
    Vec3f view = unitOrDefault(view_dir, Vec3f(0.0f, 0.0f, 1.0f));
    Vec3f axis = from_up.cross(view);
    if (axis.squared() < 1.0e-8f) {
        axis = from_up.cross(Vec3f(0.0f, 0.0f, 1.0f));
        Vec3f axis_n = axis;
        if (axis.squared() < 1.0e-8f || fabsf(unitOrDefault(axis_n, axis).dot(view)) > 0.98f) {
            axis = from_up.cross(Vec3f(1.0f, 0.0f, 0.0f));
        }
    }
    if (axis.squared() < 1.0e-8f) {
        axis = from_up.cross(Vec3f(0.0f, 0.0f, 1.0f));
    }
    return unitOrDefault(axis, Vec3f(0.0f, 1.0f, 0.0f));
}

struct SlerpUpStep {
    Vec3f up{};
    Vec3f axis{};
    f32 angle = 0.0f;
};

SlerpUpStep slerpUpStep(const Vec3f& from_up, const Vec3f& to_up, f32 rate, f32 max_step, const Vec3f& view_dir) {
    Vec3f a = unitOrDefault(from_up, Vec3f(0.0f, 1.0f, 0.0f));
    Vec3f b = unitOrDefault(to_up, Vec3f(0.0f, 1.0f, 0.0f));
    const f32 d = FloatUtil::clamp(a.dot(b), -1.0f, 1.0f);
    Vec3f axis = a.cross(b);
    if (axis.squared() < 1.0e-8f || d < -0.999f) {
        axis = flipAxisNear180(a, view_dir);
    }
    if (axis.squared() < 1.0e-8f) {
        return SlerpUpStep{b, Vec3f(0.0f, 1.0f, 0.0f), 0.0f};
    }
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

Vec3f setElevation(const Vec3f& offset, const Vec3f& up, f32 want) {
    const f32 span = offset.length();
    const Vec3f axis_up = unitOrDefault(up, up);
    Vec3f flat = offset - axis_up * offset.dot(axis_up);
    if (flat.squared() < 1.0e-8f) {
        flat = axis_up.cross(Vec3f(0.0f, 0.0f, 1.0f));
        if (flat.squared() < 1.0e-8f) {
            flat = axis_up.cross(Vec3f(1.0f, 0.0f, 0.0f));
        }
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

}  // namespace

Pull pullStart() {
    return Pull{};
}

ViewBlend viewBlendIdle() {
    ViewBlend blend{};
    blend.from.up.set(0.0f, 1.0f, 0.0f);
    return blend;
}

ViewBlend viewBlendBegin(const Pose& from) {
    ViewBlend blend{};
    blend.active = true;
    blend.frame = 0;
    blend.from = from;
    return blend;
}

OrbitCam camStart() {
    OrbitCam cam{};
    cam.dir.set(0.0f, 0.0f, 1.0f);
    cam.dist = 400.0f;
    cam.up.set(0.0f, 1.0f, 0.0f);
    return cam;
}

Vec3f localUp(const Vec3f& gravity) {
    if (gravity.squared() < 1.0e-8f) {
        return Vec3f(0.0f, 1.0f, 0.0f);
    }
    Vec3f out = gravity;
    normalizeVec(&out);
    out.scale(-1.0f);
    return out;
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
    return slerpUpStep(from_up, to_up, rate, max_step, ref_dir).up;
}

Pose poseFromOrbit(const Vec3f& watch, const Vec3f& dir, f32 dist, const Vec3f& up) {
    const Vec3f eye = eyeFromDir(watch, dir, dist);
    Pose pose{};
    pose.eye = eye;
    pose.at = watch;
    pose.up = pictureUp(dir, up);
    return pose;
}

Pose poseFromGame(const Vec3f& watch, const Vec3f& eye, const Vec3f& up) {
    const DirAndDist pair = dirFromEye(watch, eye);
    Pose pose{};
    pose.eye = eye;
    pose.at = watch;
    pose.up = pictureUp(pair.dir, up);
    return pose;
}

ViewBlendStep viewBlendStep(const ViewBlend& blend, const Pose& to) {
    ViewBlendStep result{};
    result.blend = blend;
    if (!blend.active) {
        result.pose = to;
        return result;
    }
    ViewBlend next = blend;
    next.frame = blend.frame + 1;
    const f32 u = smoothstep01(static_cast< f32 >(next.frame) / static_cast< f32 >(kViewBlendTotal));
    Vec3f look_vec = to.eye - to.at;
    const Vec3f look_dir = unitOrDefault(look_vec, Vec3f(0.0f, 0.0f, 1.0f));
    const Vec3f up = slerpUp(blend.from.up, to.up, u, 0.0f, look_dir);
    result.pose.eye = lerpVec3(blend.from.eye, to.eye, u);
    result.pose.at = lerpVec3(blend.from.at, to.at, u);
    result.pose.up = up;
    result.blend = next;
    if (next.frame >= kViewBlendTotal) {
        result.blend.active = false;
        result.pose = to;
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
    const Vec3f delta = raw - smoothed;
    if (delta.squared() < 1.0e-8f) {
        return smoothed;
    }
    const Vec3f axis_up = unitOrDefault(up, Vec3f(0.0f, 1.0f, 0.0f));
    const Vec3f vert = axis_up * delta.dot(axis_up);
    const Vec3f tangent = delta - vert;
    return smoothed + vert * kWatchVertSmooth + tangent * kWatchTangentSmooth;
}

OrbitCam smoothCamUp(const OrbitCam& cam, const Vec3f& target_up, const Vec3f& ref_dir) {
    const Vec3f old_up = cam.up;
    const f32 max_step = adaptiveUpMaxStep(cam.up, target_up);
    const SlerpUpStep stepped = slerpUpStep(cam.up, target_up, kUpSmoothRate, max_step, ref_dir);
    OrbitCam next = cam;
    next.up = stepped.up;
    next.dir = parallelTransportDir(cam.dir, old_up, next.up);
    return next;
}

Vec3f parallelTransportDir(const Vec3f& dir, const Vec3f& from_up, const Vec3f& to_up) {
    Vec3f a = unitOrDefault(from_up, Vec3f(0.0f, 1.0f, 0.0f));
    Vec3f b = unitOrDefault(to_up, Vec3f(0.0f, 1.0f, 0.0f));
    const f32 d = FloatUtil::clamp(a.dot(b), -1.0f, 1.0f);
    Vec3f axis = a.cross(b);
    const f32 s = axis.length();
    if (s < 0.000001f) {
        if (d > 0.0f) {
            return dir;
        }
        axis = flipAxisNear180(a, dir);
        if (axis.squared() < 1.0e-12f) {
            return dir;
        }
    } else if (d < -0.999f) {
        axis = flipAxisNear180(a, dir);
    }
    const f32 angle = Angle::atan2Radian(s, d);
    return unitOrDefault(rotateAround(dir, axis, angle), dir);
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
    return cam;
}

Vec3f turnDir(const Vec3f& dir, const Vec3f& up, f32 yaw, f32 pitch) {
    Vec3f axis = up;
    if (axis.squared() < 1.0e-8f) {
        axis.set(0.0f, 1.0f, 0.0f);
    }
    axis = unitOrDefault(axis, axis);
    Vec3f off = unitOrDefault(dir, dir) * 400.0f;
    off = rotateAround(off, axis, yaw);
    Vec3f right = unitOrDefault(off, off).cross(axis);
    if (right.squared() < 1.0e-8f) {
        right = axis.cross(Vec3f(0.0f, 0.0f, 1.0f));
        if (right.squared() < 1.0e-8f) {
            right.set(1.0f, 0.0f, 0.0f);
        }
    }
    off = rotateAround(off, unitOrDefault(right, right), pitch);
    return clampDirPitch(off, axis);
}

Vec3f clampDirPitch(const Vec3f& offset, const Vec3f& up) {
    const f32 span = offset.length();
    if (span < 0.0001f) {
        return Vec3f(0.0f, 0.0f, 1.0f);
    }
    const f32 elev = signedElevation(offset, up);
    const f32 want = FloatUtil::clamp(elev, -kPitchLimit, kPitchLimit);
    if (fabsf(want - elev) < 0.00001f) {
        return unitOrDefault(offset, offset);
    }
    return unitOrDefault(setElevation(offset, up, want), offset);
}

Vec3f pictureUp(const Vec3f& dir, const Vec3f& up) {
    Vec3f gravity_up = up;
    if (gravity_up.squared() < 1.0e-8f) {
        gravity_up.set(0.0f, 1.0f, 0.0f);
    }
    gravity_up = unitOrDefault(gravity_up, gravity_up);
    Vec3f look = unitOrDefault(dir, dir);
    look.scale(-1.0f);
    Vec3f right = look.cross(gravity_up);
    if (right.squared() < 1.0e-8f) {
        right = gravity_up.cross(Vec3f(0.0f, 0.0f, 1.0f));
        if (right.squared() < 1.0e-8f) {
            right = gravity_up.cross(Vec3f(1.0f, 0.0f, 0.0f));
        }
    }
    right = unitOrDefault(right, right);
    return unitOrDefault(right.cross(look), gravity_up);
}

Vec3f blendDir(const Vec3f& from, const Vec3f& to, f32 t) {
    const Vec3f a = unitOrDefault(from, from);
    const Vec3f b = unitOrDefault(to, to);
    const f32 dot_ab = FloatUtil::clamp(a.dot(b), -1.0f, 1.0f);
    if (dot_ab > 0.9995f) {
        return b;
    }
    const f32 rate = FloatUtil::clamp(t, 0.0f, 1.0f);
    Vec3f axis = a.cross(b);
    if (axis.squared() < 1.0e-8f) {
        return b;
    }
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
    next.watch = smoothWatchPos(cam.watch, watch, up);
    next.dir = clampDirPitch(cam.dir * cam.dist, up);
    next.up = up;
    next.dist = stepDist(cam.dist, target_dist, kDistSmooth);
    next.ready = true;
    return next;
}

OrbitCam updateLockedCam(const OrbitCam& cam, const Vec3f& watch, const Vec3f& game_eye, const Vec3f& up) {
    OrbitCam next = updateFreeCam(cam, watch, game_eye, up);
    const Vec3f target = dirFromEye(watch, game_eye).dir;
    next.dir = blendDir(next.dir, target, kLockBlendRate);
    next.dir = clampDirPitch(next.dir * next.dist, up);
    return next;
}

OrbitCam cameraChange(const OrbitCam& cam, const Vec3f& watch, const Vec3f& up) {
    if (!cam.ready) {
        return cam;
    }
    if (watchTeleported(cam.watch, watch)) {
        return cam;
    }
    OrbitCam next = cam;
    next.watch = smoothWatchPos(cam.watch, watch, cam.up);
    return next;
}

OrbitCam resetStepDir(const OrbitCam& cam, const Vec3f& target_dir, f32 step) {
    OrbitCam next = cam;
    next.dir = blendDir(cam.dir, target_dir, step);
    return next;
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
    return next;
}

OrbitCam idleDriftDir(const OrbitCam& cam, const Vec3f& target_dir, bool locked, bool idle, f32 rate) {
    if (!locked || !idle || rate < 0.000001f) {
        return cam;
    }
    OrbitCam next = cam;
    next.dir = blendDir(cam.dir, target_dir, FloatUtil::clamp(rate, 0.0f, 1.0f));
    return next;
}

f32 pullDistance(const Vec3f& at, const Vec3f& eye, const Vec3f& hit, f32 margin) {
    const Vec3f pulled = pullIn(at, eye, hit, margin);
    return (pulled - at).length();
}

f32 softenWallPull(const Vec3f& at, const Vec3f& eye, const Vec3f& hit, f32 want, f32 clear) {
    if (clear < 1.0f || want + 1.0f >= clear) {
        return want;
    }
    const Vec3f to_hit = hit - at;
    const Vec3f to_eye = eye - at;
    const f32 hit_len = to_hit.length();
    const f32 eye_len = to_eye.length();
    if (hit_len < 1.0f || eye_len < 1.0f) {
        return want;
    }
    const f32 align = unitOrDefault(to_hit, to_hit).dot(unitOrDefault(to_eye, to_eye));
    if (align < 0.72f && (clear - want) > clear * 0.22f) {
        const f32 floor = clear * 0.74f;
        if (want < floor) {
            return floor;
        }
    }
    return want;
}

Vec3f smoothGravityUp(const Vec3f& smoothed, const Vec3f& raw, const Vec3f& ref_dir) {
    const Vec3f from = unitOrDefault(smoothed, raw);
    const Vec3f to = unitOrDefault(raw, from);
    f32 rate = kUpSmoothRate;
    const f32 align = FloatUtil::clamp(from.dot(to), -1.0f, 1.0f);
    if (align > 0.985f) {
        rate *= 0.22f;
    } else if (align > 0.94f) {
        rate *= 0.5f;
    }
    return slerpUp(from, to, rate, adaptiveUpMaxStep(from, to), ref_dir);
}

Pull pullStep(const Pull& now, f32 want, f32 clear, bool blocked) {
    Pull next = now;
    f32 target = clear;
    if (blocked) {
        next.hit_frames = now.hit_frames + 1;
        const bool already = now.ready && now.dist + 8.0f < clear;
        if (severePull(want, clear) || next.hit_frames >= kPullGrace || already) {
            target = want;
        }
    } else {
        next.hit_frames = 0;
    }
    if (!now.ready) {
        next.ready = true;
        next.dist = target;
        return next;
    }
    if (target < now.dist) {
        next.dist = now.dist + (target - now.dist) * kPullInRate;
    } else {
        f32 step = (target - now.dist) * kPullOutRate;
        if (step > kPullOutStep) {
            step = kPullOutStep;
        }
        next.dist = now.dist + step;
    }
    if (next.dist > clear) {
        next.dist = clear;
    }
    if (next.dist < 40.0f) {
        next.dist = 40.0f;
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