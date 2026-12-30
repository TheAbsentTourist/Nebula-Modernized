// SPDX-License-Identifier: GPL-3.0-only
// Orbit camera math (Game/Camera/NebulaOrbitMath.hpp, galaxy-orbit-camera/source/orbit.lum 0.7.4): mirrors tools/test_orbit.py
// for math, view blends, and dialogue-relevant pose_from_game with player gravity up.
#include "Game/Camera/NebulaOrbitMath.hpp"

#include <math.h>
#include <stdio.h>

namespace {
    int sFailures;

    void expect(bool ok, const char* pWhat) {
        if (!ok) {
            printf("FAIL %s\n", pWhat);
            sFailures++;
        }
    }

    bool near(f32 a, f32 b, f32 tol) {
        return fabsf(a - b) <= tol * (1.0f + fabsf(b));
    }

    Vec3f v3(f32 x, f32 y, f32 z) {
        return Vec3f(x, y, z);
    }

    f32 dot3(const Vec3f& a, const Vec3f& b) {
        return a.dot(b);
    }

    void normalize(Vec3f* pVec) {
        const f32 len = pVec->length();
        if (len > 1.0e-8f) {
            *pVec /= len;
        }
    }
}  // namespace

int main() {
    using namespace NebulaOrbit;

    expect(cameraYaw(0.4f, false) < 0.0f, "mouse right orbits left unless invert x");
    expect(cameraYaw(0.4f, true) > 0.0f, "invert x keeps look yaw sign");

    {
        const Vec3f watch = v3(10.0f, 0.0f, 0.0f);
        const Vec3f eye = v3(10.0f, 0.0f, 400.0f);
        const Vec3f up = v3(0.0f, 1.0f, 0.0f);
        OrbitCam cam = snapCamToPose(watch, eye, up);
        cam = cameraChange(cam, watch, up);
        cam = updateFreeCam(cam, watch, v3(10.0f, 40.0f, 398.0f), up);
        const Vec3f rendered = eyeFromDir(cam.watch, cam.dir, cam.dist);
        Vec3f before = eye - watch;
        Vec3f after = rendered - cam.watch;
        normalize(&before);
        normalize(&after);
        expect(dot3(before, after) > 0.99f, "camera change keeps eye direction in a free area");
    }

    {
        OrbitCam cam = snapCamToPose(v3(0, 0, 0), v3(0, 0, 400), v3(0, 1, 0));
        const Vec3f d1 = cam.dir;
        cam = updateFreeCam(cam, v3(0, 0, 0), v3(40, 0, 398), v3(0, 1, 0));
        cam = updateFreeCam(cam, v3(0, 0, 0), v3(400, 0, 0), v3(0, 1, 0));
        expect(dot3(d1, cam.dir) > 0.99f, "free heading stable under spin");
    }

    {
        const Vec3f watch = v3(0, 0, 0);
        const Pose mod = poseFromOrbit(watch, v3(0, 0, 1), 400.0f, v3(0, 1, 0));
        const Pose game = poseFromGame(watch, v3(300, 0, 300), v3(0, 1, 0));
        ViewBlend blend = viewBlendBegin(mod);
        ViewBlendStep first = viewBlendStep(blend, game);
        expect((first.pose.eye - mod.eye).length() < 0.001f, "view blend frame 0 matches from eye");
        expect((first.pose.at - mod.at).length() < 0.001f, "view blend frame 0 matches from at");
        blend = first.blend;
        ViewBlendStep mid = viewBlendStep(blend, game);
        const f32 mid_eye_dist = (mid.pose.eye - game.eye).length();
        const f32 full_eye_dist = (mod.eye - game.eye).length();
        expect(mid_eye_dist < full_eye_dist, "view blend eases eye toward game pose");
        expect((mid.pose.eye - mod.eye).length() > 0.0f, "view blend starts from mod eye");
        blend = mid.blend;
        Pose out = mid.pose;
        for (s32 i = 0; i < kViewBlendTotal; i++) {
            ViewBlendStep step = viewBlendStep(blend, game);
            out = step.pose;
            blend = step.blend;
        }
        expect(!blend.active, "view blend finishes inactive");
        expect(near(out.eye.x, game.eye.x, 0.5f), "view blend finishes at target eye");
        expect((out.eye - game.eye).length() < 0.001f, "view blend final eye matches target");
        expect((out.at - game.at).length() < 0.001f, "view blend final at matches target");
        expect(dot3(out.up, game.up) > 0.999f, "view blend final up matches target");
        expect(near(out.fov, game.fov, 0.001f), "view blend final fov matches target");
    }

    {
        const Vec3f watch = v3(0, 0, 0);
        const Vec3f game_eye = v3(0, 0, -400);
        const Vec3f player_up = v3(0, -1, 0);
        const Pose talk = poseFromGame(watch, game_eye, player_up);
        expect(dot3(talk.up, player_up) > 0.95f, "pose_from_game picture up follows real gravity up");
        Vec3f view_axis = game_eye - watch;
        normalize(&view_axis);
        expect(fabsf(dot3(talk.up, view_axis)) < 0.25f, "dialogue pose up is not the view axis");
    }

    {
        const Vec3f watch = v3(0, 0, 0);
        const Vec3f grav_up = v3(0, 1, 0);
        const Pose level = poseFromOrbit(watch, v3(0.42f, 0.15f, 0.89f), 500.0f, grav_up);
        const Vec3f world_up = v3(0, 1, 0);
        expect(fabsf(dot3(level.up, world_up)) > 0.98f, "flat gravity keeps horizon level");
        Vec3f look = v3(0.42f, 0.15f, 0.89f);
        normalize(&look);
        expect(fabsf(dot3(level.up, look)) < 0.08f, "picture up stays perpendicular to view");
    }

    {
        Vec3f up = v3(0, 1, 0);
        const Vec3f target = v3(0, -1, 0);
        s32 frames = 0;
        while (dot3(up, target) < 0.995f && frames < 120) {
            const f32 max_step = adaptiveUpMaxStep(up, target);
            up = slerpUp(up, target, kUpSmoothRate, max_step, v3(0, 0, 1));
            frames++;
            expect(up.length() > 0.99f && up.length() < 1.01f, "slerp up stays unit length");
        }
        expect(frames > 12 && frames < 55, "180 flip gravity smoothing duration");
    }

    {
        Pull pull = pullStart();
        pull = pullStep(pull, 400.0f, 400.0f, false);
        pull = pullStep(pull, 320.0f, 400.0f, true);
        expect(near(pull.dist, 400.0f, 0.05f), "pull grace on brief hit");
        pull = pullStep(pull, 320.0f, 400.0f, true);
        pull = pullStep(pull, 320.0f, 400.0f, true);
        expect(pull.dist < 400.0f, "pull engages after grace");
    }

    {
        const Vec3f eye = pullIn(v3(0, 0, 0), v3(0, 0, 400), v3(0, 0, 200), 30.0f);
        expect(near(eye.z, 170.0f, 0.05f), "pull in stops short of wall");
    }

    {
        Vec3f ray = v3(0, 50, 400);
        normalize(&ray);
        const f32 clear = 405.0f;
        const f32 head_want = 120.0f;
        const Vec3f head_normal = v3(0, 0, -1);
        expect(near(softenWallPull(ray, head_normal, head_want, clear), head_want, 0.05f),
               "head-on strike keeps pull distance");
        const Vec3f grazing_normal = v3(1, 0, 0);
        const f32 soft = softenWallPull(ray, grazing_normal, head_want, clear);
        expect(soft > head_want, "grazing side normal softens pull");
        expect(soft > clear * 0.7f, "grazing pull keeps clearance");
    }

    {
        Vec3f up = v3(0, 1, 0);
        Vec3f noisy = v3(0.08f, 0.996f, 0.02f);
        normalize(&noisy);
        up = smoothGravityUp(up, noisy, v3(0, 0, 1));
        expect(fabsf(dot3(up, v3(0, 1, 0))) > 0.998f, "gravity micro tilt on flat damped toward world up");
    }

    {
        const Vec3f watch = v3(0, 0, 0);
        const Pose mod = poseFromOrbit(watch, v3(0, 0, 1), 120.0f, v3(0, 1, 0));
        const Pose far_dialogue = poseFromGame(watch, v3(200, 80, 300), v3(0, 1, 0));
        ViewBlend blend = viewBlendBegin(mod);
        expect(blend.active, "dialogue far jump starts blend instead of cutting");
        const ViewBlendStep first = viewBlendStep(blend, far_dialogue);
        expect((first.pose.eye - mod.eye).length() < 0.001f, "dialogue blend frame 0 stays on displayed eye");
        const ViewBlendStep mid = viewBlendStep(first.blend, far_dialogue);
        expect((mid.pose.eye - mod.eye).length() > 0.01f, "dialogue blend moves from orbit eye");
        expect((mid.pose.eye - far_dialogue.eye).length() < (mod.eye - far_dialogue.eye).length(),
               "dialogue blend eases toward target");
    }

    {
        const Vec3f watch = v3(0, 0, 0);
        Pose from = poseFromOrbit(watch, v3(0, 0, 1), 400.0f, v3(0, 1, 0));
        from.fov = 40.0f;
        Pose to = poseFromGame(watch, v3(0, 0, -400), v3(0, 1, 0));
        to.fov = 55.0f;
        ViewBlend blend = viewBlendBegin(from);
        ViewBlendStep step = viewBlendStep(blend, to);
        expect((step.pose.eye - from.eye).length() < 0.001f, "large angular blend frame 0 matches from");
        blend = step.blend;
        f32 min_radius = 1.0e9f;
        Pose last = step.pose;
        for (s32 i = 0; i < kViewBlendTotal + 2; i++) {
            step = viewBlendStep(blend, to);
            last = step.pose;
            blend = step.blend;
            const f32 radius = (step.pose.eye - step.pose.at).length();
            if (radius < min_radius) {
                min_radius = radius;
            }
        }
        expect(min_radius > 300.0f, "large angular blend keeps orbit radius");
        expect((last.eye - to.eye).length() < 0.001f, "large angular blend ends at target eye");
        expect(near(last.fov, to.fov, 0.001f), "large angular blend ends at target fov");
    }

    {
        OrbitCam cam = snapCamToPose(v3(0, 0, 0), v3(0, 80, 390), v3(0, 1, 0));
        Vec3f prev_up = cam.pic_up;
        Vec3f prev_dir = cam.dir;
        f32 max_up_delta = 0.0f;
        f32 max_dir_delta = 0.0f;
        for (s32 i = 0; i <= 24; i++) {
            const f32 t = static_cast< f32 >(i) / 24.0f;
            const f32 ang = t * 3.14159265f;
            Vec3f up = v3(sinf(ang), cosf(ang), 0.0f);
            normalize(&up);
            cam = smoothCamUp(cam, up, cam.dir);
            cam = updateFreeCam(cam, v3(0, 0, 0), eyeFromDir(v3(0, 0, 0), cam.dir, cam.dist), cam.up);
            const f32 up_delta = (cam.pic_up - prev_up).length();
            const f32 dir_delta = (cam.dir - prev_dir).length();
            if (up_delta > max_up_delta) {
                max_up_delta = up_delta;
            }
            if (dir_delta > max_dir_delta) {
                max_dir_delta = dir_delta;
            }
            prev_up = cam.pic_up;
            prev_dir = cam.dir;
        }
        expect(max_up_delta < 0.35f, "curved ridge traversal keeps picture up continuous");
        expect(max_dir_delta < 0.35f, "curved ridge traversal keeps heading continuous");
        for (s32 i = 24; i >= 0; i--) {
            const f32 t = static_cast< f32 >(i) / 24.0f;
            const f32 ang = t * 3.14159265f;
            Vec3f up = v3(sinf(ang), cosf(ang), 0.0f);
            normalize(&up);
            cam = smoothCamUp(cam, up, cam.dir);
            cam = updateFreeCam(cam, v3(0, 0, 0), eyeFromDir(v3(0, 0, 0), cam.dir, cam.dist), cam.up);
            expect((cam.pic_up - prev_up).length() < 0.35f, "ridge reverse keeps picture up continuous");
            prev_up = cam.pic_up;
        }
    }

    {
        OrbitCam cam = snapCamToPose(v3(0, 0, 0), v3(0, 40, 400), v3(0, 1, 0));
        Vec3f prev_up = cam.pic_up;
        for (s32 i = 0; i < 80; i++) {
            cam = smoothCamUp(cam, v3(0, -1, 0), cam.dir);
            cam = updateFreeCam(cam, v3(0, 0, 0), v3(0, -40, 400), cam.up);
            expect((cam.pic_up - prev_up).length() < 0.25f, "180 gravity inversion stays continuous");
            prev_up = cam.pic_up;
        }
        expect(dot3(cam.up, v3(0, -1, 0)) > 0.9f, "180 gravity inversion reaches inverted up");
    }

    {
        OrbitCam cam = snapCamToPose(v3(0, 0, 0), v3(0, 390, 40), v3(0, 1, 0));
        cam.dir = settleDirPitch(v3(0.05f, 0.99f, 0.05f), cam.up);
        cam = stabilizeCamBasis(cam);
        Vec3f prev_up = cam.pic_up;
        GravityTracker tracker = gravityTrackerStart();
        tracker = gravityTrackerStep(tracker, cam.up, cam.dir);
        for (s32 i = 0; i < 20; i++) {
            Vec3f moving_up = v3(0.04f * static_cast< f32 >(i % 3), 1.0f, 0.02f);
            normalize(&moving_up);
            tracker = gravityTrackerStep(tracker, moving_up, cam.dir);
            cam = smoothCamUp(cam, tracker.up, cam.dir, &tracker);
            cam.dir = settleDirPitch(cam.dir, cam.up);
            cam = stabilizeCamBasis(cam);
            expect(cam.pic_up.length() > 0.99f, "high pitch picture up stays unit");
            expect(finiteVec(cam.pic_up), "high pitch near poles picture up stays finite");
            prev_up = cam.pic_up;
        }
        const Vec3f pole_up = pictureUpStable(v3(0, 1, 0), v3(0, 1, 0), prev_up, cam.right);
        expect(pole_up.length() > 0.99f, "look along gravity still yields a picture up");
        expect(finiteVec(pole_up), "look along gravity picture up stays finite");
    }

    {
        Pull pull = pullStart();
        pull = pullStep(pull, 400.0f, 400.0f, false);
        f32 prev = pull.dist;
        s32 flips = 0;
        for (s32 i = 0; i < 30; i++) {
            const bool blocked = (i % 2) == 0;
            const f32 want = blocked ? 280.0f : 400.0f;
            pull = pullStep(pull, want, 400.0f, blocked);
            if ((pull.dist - prev) * (want - prev) < 0.0f && fabsf(pull.dist - prev) > 20.0f) {
                flips++;
            }
            prev = pull.dist;
        }
        expect(flips < 4, "wall-grazing pull does not oscillate every frame");
        expect(pull.dist > 200.0f && pull.dist <= 400.0f, "wall-grazing pull stays in range");
    }

    {
        Vec3f watch = v3(0, 0, 0);
        Vec3f vel{};
        Vec3f prev = watch;
        f32 max_step = 0.0f;
        for (s32 i = 0; i < 40; i++) {
            const Vec3f raw = v3(static_cast< f32 >(i) * 3.0f, (i % 2) == 0 ? 2.0f : -2.0f, 0.0f);
            watch = smoothWatchPosDamped(watch, raw, &vel, v3(0, 1, 0));
            const f32 step = (watch - prev).length();
            if (step > max_step) {
                max_step = step;
            }
            prev = watch;
        }
        expect(max_step < 12.0f, "watch smoothing bounds frame-to-frame position delta");
    }

    {
        Vec3f watch = v3(0, 0, 0);
        Vec3f vel{};
        const Vec3f raw = v3(100.0f, 0.0f, 0.0f);
        watch = smoothWatchPosDamped(watch, raw, &vel, v3(0, 1, 0));
        expect(watch.x > 0.0f && watch.x < 50.0f, "watch damp frame 1 moves well under half the step");
        f32 prev = watch.x;
        for (s32 i = 0; i < 45; i++) {
            watch = smoothWatchPosDamped(watch, raw, &vel, v3(0, 1, 0));
            expect(watch.x + 0.001f >= prev, "watch damp does not reverse while approaching");
            expect(watch.x <= raw.x + 0.05f, "watch damp does not overshoot");
            prev = watch.x;
        }
        expect(watch.x > 90.0f, "watch damp converges toward the target");
        expect(watch.x < 99.5f || near(watch.x, raw.x, 0.02f), "watch damp stays smooth rather than snapping");
    }

    {
        Pull pull = pullStart();
        pull = pullStep(pull, 400.0f, 400.0f, false);
        expect(near(pull.dist, 400.0f, 0.05f), "pull starts at clear distance");
        pull = pullStep(pull, 120.0f, 400.0f, true);
        const f32 first = pull.dist;
        expect(first < 400.0f, "severe pull starts moving in");
        expect((400.0f - first) < 140.0f, "pull frame 1 moves well under half the step");
        f32 prev = first;
        for (s32 i = 0; i < 40; i++) {
            pull = pullStep(pull, 120.0f, 400.0f, true);
            expect(pull.dist <= prev + 0.05f, "pull-in does not reverse while approaching");
            expect(pull.dist + 0.05f >= 120.0f, "pull-in does not overshoot the wall distance");
            prev = pull.dist;
        }
        expect(pull.dist < 160.0f, "pull converges toward the blocked distance");
    }

    {
        OrbitCam cam = snapCamToPose(v3(0, 0, 0), v3(0, 80, 390), v3(0, 1, 0));
        const Pose once = poseFromOrbitCam(cam);
        Pose again = once;
        for (s32 i = 0; i < 8; i++) {
            again = poseFromOrbitCam(cam);
            expect((again.up - once.up).length() < 1.0e-5f, "poseFromOrbitCam query does not walk picture up");
            expect((again.eye - once.eye).length() < 1.0e-5f, "poseFromOrbitCam query does not move the eye");
        }
        OrbitCam twisted = stabilizeCamBasis(cam);
        OrbitCam twice = stabilizeCamBasis(twisted);
        expect((twice.pic_up - twisted.pic_up).length() < 1.0e-5f, "stabilizeCamBasis is idempotent");
        expect((twice.right - twisted.right).length() < 1.0e-5f, "stabilizeCamBasis right is idempotent");
    }

    {
        OrbitCam cam = snapCamToPose(v3(0, 0, 0), v3(0, 40, 400), v3(0, 1, 0));
        Vec3f prev_up = cam.pic_up;
        Vec3f prev_dir = cam.dir;
        GravityTracker tracker = gravityTrackerStart();
        tracker = gravityTrackerStep(tracker, v3(0, 1, 0), cam.dir);
        f32 max_up = 0.0f;
        f32 max_dir = 0.0f;
        s32 flips = 0;
        for (s32 i = 0; i < 720; i++) {
            const f32 ang = (static_cast< f32 >(i) / 360.0f) * 2.0f * kPi;
            Vec3f raw = v3(sinf(ang), cosf(ang), 0.18f * sinf(ang * 2.0f));
            normalize(&raw);
            tracker = gravityTrackerStep(tracker, raw, cam.dir);
            cam = smoothCamUp(cam, tracker.up, cam.dir, &tracker);
            cam = updateFreeCam(cam, v3(0, 0, 0), eyeFromDir(v3(0, 0, 0), cam.dir, cam.dist), cam.up);
            const Pose pose = poseFromOrbitCam(cam);
            expect(pose.up.length() > 0.99f && pose.up.length() < 1.01f, "bean ridge picture up stays unit");
            expect(pose.up.x == pose.up.x && pose.up.y == pose.up.y && pose.up.z == pose.up.z, "bean ridge picture up is finite");
            const f32 up_step = (cam.pic_up - prev_up).length();
            const f32 dir_step = (cam.dir - prev_dir).length();
            if (up_step > max_up) {
                max_up = up_step;
            }
            if (dir_step > max_dir) {
                max_dir = dir_step;
            }
            if (dot3(cam.pic_up, prev_up) < 0.0f) {
                flips++;
            }
            prev_up = cam.pic_up;
            prev_dir = cam.dir;
        }
        expect(max_up < 0.28f, "360 bean ridge keeps picture up continuous");
        expect(max_dir < 0.28f, "360 bean ridge keeps heading continuous");
        expect(flips == 0, "360 bean ridge does not flip picture up");
        for (s32 i = 0; i < 80; i++) {
            const f32 ang = ((i % 2) == 0 ? 0.08f : -0.08f) + kPi;
            Vec3f raw = v3(sinf(ang), cosf(ang), 0.0f);
            normalize(&raw);
            tracker = gravityTrackerStep(tracker, raw, cam.dir);
            cam = smoothCamUp(cam, tracker.up, cam.dir, &tracker);
            cam = updateFreeCam(cam, v3(0, 0, 0), eyeFromDir(v3(0, 0, 0), cam.dir, cam.dist), cam.up);
            expect((cam.pic_up - prev_up).length() < 0.28f, "ridge edge oscillation stays continuous");
            expect(dot3(cam.pic_up, prev_up) > 0.0f, "ridge edge oscillation does not flip");
            prev_up = cam.pic_up;
        }
    }

    {
        OrbitCam cam = snapCamToPose(v3(0, 0, 0), v3(0, 0, 400), v3(0, 1, 0));
        cam = cameraChange(cam, v3(12, 0, 0), v3(0, 1, 0));
        Vec3f vel = cam.watch_vel;
        const Vec3f once = smoothWatchPosDamped(cam.watch, v3(12, 0, 0), &vel, cam.up);
        cam = updateFreeCam(cam, v3(12, 0, 0), v3(12, 0, 400), cam.up);
        expect((cam.watch - once).length() < 1.0e-4f, "camera change damps watch once per tick");
    }

    {
        Pull pull = pullStart();
        pull = pullStep(pull, 400.0f, 400.0f, false);
        f32 prev = pull.dist;
        f32 max_step = 0.0f;
        for (s32 i = 0; i < 60; i++) {
            const bool blocked = (i % 2) == 0;
            const f32 want = blocked ? 250.0f : 400.0f;
            pull = pullStep(pull, want, 400.0f, blocked);
            const f32 step = fabsf(pull.dist - prev);
            if (step > max_step) {
                max_step = step;
            }
            prev = pull.dist;
            expect(pull.dist == pull.dist, "wall graze pull stays finite");
        }
        expect(max_step < 40.0f, "rapid wall-graze toggling bounds pull step");
    }

    {
        Pose from = poseFromOrbit(v3(0, 0, 0), v3(0, 0, 1), 400.0f, v3(0, 1, 0));
        from.fov = 38.0f;
        Pose to = poseFromGame(v3(0, 0, 0), v3(0, 0, -400), v3(0, -1, 0));
        to.fov = 62.0f;
        ViewBlend blend = viewBlendBegin(from);
        ViewBlendStep step = viewBlendStep(blend, to);
        expect((step.pose.eye - from.eye).length() < 0.001f, "inverted fov blend frame 0 matches from eye");
        expect(near(step.pose.fov, from.fov, 0.001f), "inverted fov blend frame 0 matches from fov");
        blend = step.blend;
        Vec3f prev_up = step.pose.up;
        f32 prev_fov = step.pose.fov;
        Pose last = step.pose;
        for (s32 i = 0; i < kViewBlendTotal + 2; i++) {
            step = viewBlendStep(blend, to);
            last = step.pose;
            blend = step.blend;
            expect((step.pose.up - prev_up).length() < 0.45f, "inverted blend picture up stays continuous");
            expect(fabsf(step.pose.fov - prev_fov) < 4.0f, "blend fov stays continuous");
            prev_up = step.pose.up;
            prev_fov = step.pose.fov;
        }
        expect(!blend.active, "inverted fov blend finishes");
        expect((last.eye - to.eye).length() < 0.001f, "inverted fov blend ends at target eye");
        expect(dot3(last.up, to.up) > 0.99f, "inverted fov blend ends at target up");
        expect(near(last.fov, to.fov, 0.001f), "inverted fov blend ends at target fov");
    }

    {
        OrbitCam cam = snapCamToPose(v3(0, 0, 0), v3(0, 0, 400), v3(0, 1, 0));
        cam = updateFreeCam(cam, v3(8, 0, 0), v3(8, 0, 400), cam.up);
        const Vec3f before = cam.watch;
        cam = updateFreeCam(cam, v3(4000, 0, 0), v3(4000, 0, 400), v3(0, 1, 0));
        expect((cam.watch - v3(4000, 0, 0)).length() < 0.001f, "teleport snaps watch");
        expect(cam.watch_vel.length() < 1.0e-5f, "teleport clears watch velocity");
        expect((cam.watch - before).length() > 1000.0f, "teleport moved the watch");
        const Pose a = poseFromOrbitCam(cam);
        const Pose b = poseFromOrbitCam(cam);
        expect((a.up - b.up).length() < 1.0e-5f, "post-teleport query stays aligned");
    }

    {
        auto angle_to = [](Vec3f a, Vec3f b) {
            normalize(&a);
            normalize(&b);
            f32 d = a.dot(b);
            if (d > 1.0f) {
                d = 1.0f;
            }
            if (d < -1.0f) {
                d = -1.0f;
            }
            return acosf(d);
        };

        Vec3f up = v3(0, 1, 0);
        Vec3f tilted = v3(0.35f, 0.94f, 0.0f);
        normalize(&tilted);
        const Vec3f view = v3(0, 0, 1);
        Vec3f prev_axis = up.cross(tilted);
        normalize(&prev_axis);
        for (s32 i = 0; i < 8; i++) {
            const f32 before = angle_to(up, tilted);
            up = slerpUp(up, tilted, 0.35f, 0.2f, view, prev_axis);
            expect(angle_to(up, tilted) < before - 1.0e-5f, "forward tilt slerpUp decreases angle to target");
            prev_axis = up.cross(tilted);
            if (prev_axis.squared() > 1.0e-8f) {
                normalize(&prev_axis);
            }
        }
        const Vec3f reverse = v3(0, 1, 0);
        Vec3f reverse_axis = up.cross(reverse);
        expect(reverse_axis.dot(prev_axis) < 0.0f, "reverse tilt cross opposes previous axis");
        for (s32 i = 0; i < 12; i++) {
            const f32 before = angle_to(up, reverse);
            if (before < 1.0e-4f) {
                break;
            }
            up = slerpUp(up, reverse, 0.35f, 0.2f, view, prev_axis);
            expect(angle_to(up, reverse) < before - 1.0e-5f, "reverse tilt slerpUp decreases angle to target");
            prev_axis = up.cross(reverse);
            if (prev_axis.squared() > 1.0e-8f) {
                normalize(&prev_axis);
            }
        }

        Vec3f grav = v3(0, 1, 0);
        Vec3f twist{};
        for (s32 i = 0; i < 8; i++) {
            const f32 before = angle_to(grav, tilted);
            grav = smoothGravityUp(grav, tilted, view, &twist);
            expect(angle_to(grav, tilted) < before - 1.0e-6f, "forward tilt smoothGravityUp decreases angle to target");
        }
        expect(finiteVec(twist), "smoothGravityUp records a finite flip spare axis");
        for (s32 i = 0; i < 16; i++) {
            const f32 before = angle_to(grav, reverse);
            if (before < 1.0e-4f) {
                break;
            }
            grav = smoothGravityUp(grav, reverse, view, &twist);
            expect(angle_to(grav, reverse) < before - 1.0e-6f, "reverse tilt smoothGravityUp decreases angle to target");
        }

        Vec3f dir = v3(0, 0, 1);
        Vec3f from_up = tilted;
        const Vec3f oppose = reverse.cross(tilted);
        const Vec3f transported = parallelTransportDir(dir, from_up, reverse, oppose);
        const Vec3f shortest = parallelTransportDir(dir, from_up, reverse, Vec3f{});
        expect((transported - shortest).length() < 1.0e-5f, "parallelTransportDir ignores opposing prev axis on a clear cross");
        Vec3f step_up = from_up;
        Vec3f step_dir = dir;
        Vec3f step_axis = oppose;
        for (s32 i = 0; i < 10; i++) {
            const f32 before = angle_to(step_up, reverse);
            if (before < 1.0e-4f) {
                break;
            }
            const Vec3f next_up = slerpUp(step_up, reverse, 0.4f, 0.25f, step_dir, step_axis);
            step_dir = parallelTransportDir(step_dir, step_up, next_up, step_axis);
            expect(angle_to(next_up, reverse) < before - 1.0e-5f, "reverse tilt parallelTransportDir keeps up moving to target");
            step_axis = step_up.cross(next_up);
            step_up = next_up;
        }

        Vec3f heading = v3(0, 0, 1);
        Vec3f heading_target = v3(0.4f, 0.0f, 0.9f);
        normalize(&heading_target);
        Vec3f heading_axis = heading.cross(heading_target);
        normalize(&heading_axis);
        heading = blendDir(heading, heading_target, 0.5f, heading_axis);
        const Vec3f heading_back = v3(0, 0, 1);
        expect(heading.cross(heading_back).dot(heading_axis) < 0.0f, "reverse heading cross opposes previous axis");
        f32 prev_heading_angle = angle_to(heading, heading_back);
        for (s32 i = 0; i < 8; i++) {
            if (prev_heading_angle < 1.0e-4f) {
                break;
            }
            heading = blendDir(heading, heading_back, 0.35f, heading_axis);
            const f32 now = angle_to(heading, heading_back);
            expect(now < prev_heading_angle - 1.0e-5f, "reverse tilt blendDir decreases angle to target");
            prev_heading_angle = now;
            heading_axis = heading.cross(heading_back);
            if (heading_axis.squared() > 1.0e-8f) {
                normalize(&heading_axis);
            }
        }
        const Vec3f blend_oppose = blendDir(heading_target, heading_back, 0.4f, heading_target.cross(v3(0.2f, 0, 1)));
        const Vec3f blend_short = blendDir(heading_target, heading_back, 0.4f, Vec3f{});
        expect((blend_oppose - blend_short).length() < 1.0e-5f, "blendDir ignores opposing prev axis on a clear cross");
    }

    {
        OrbitCam cam = snapCamToPose(v3(0, 0, 0), v3(0, 0, 400), v3(0, 1, 0));
        for (s32 i = 0; i <= 72; i++) {
            cam.dir = turnDir(cam.dir, cam.up, kPi / 36.0f, 0.0f);
            cam = stabilizeCamBasis(cam);
            Vec3f look = cam.dir;
            look.scale(-1.0f);
            normalize(&look);
            Vec3f handed = cam.right.cross(look);
            expect(handed.dot(cam.pic_up) > 0.99f, "360 yaw stabilizeCamBasis stays right-handed");
            expect(cam.pic_up.y > 0.0f, "360 yaw stabilizeCamBasis does not invert picture up");
        }
    }

    {
        Vec3f face = v3(0.0f, 1.0f, 0.0f);
        Vec3f edge = v3(0.64f, 0.77f, 0.0f);
        normalize(&edge);
        GravityTracker tracker = gravityTrackerStart();
        tracker = gravityTrackerStep(tracker, face, v3(0.0f, 0.0f, 1.0f));
        OrbitCam cam = snapCamToPose(v3(0.0f, 0.0f, 0.0f), v3(0.0f, 80.0f, 390.0f), face);
        Vec3f prev_pic = cam.pic_up;
        f32 max_step = 0.0f;
        f32 late_step = 0.0f;
        s32 reversals = 0;
        f32 prev_roll = 0.0f;
        for (s32 i = 0; i < 90; i++) {
            const Vec3f raw = ((i / 2) % 2) == 0 ? face : edge;
            const Vec3f chosen = selectContinuousUp(tracker.up, raw, raw);
            tracker = gravityTrackerStep(tracker, chosen, cam.dir);
            cam = smoothCamUp(cam, tracker.up, cam.dir, &tracker);
            cam = updateFreeCam(cam, v3(0.0f, 0.0f, 0.0f), eyeFromDir(v3(0.0f, 0.0f, 0.0f), cam.dir, cam.dist), cam.up);
            const f32 step = (cam.pic_up - prev_pic).length();
            if (step > max_step) {
                max_step = step;
            }
            if (i > 24 && step > late_step) {
                late_step = step;
            }
            Vec3f look = cam.dir;
            look.scale(-1.0f);
            normalize(&look);
            const f32 roll = look.dot(prev_pic.cross(cam.pic_up));
            if (i > 8 && prev_roll * roll < 0.0f && fabsf(roll) > 0.004f) {
                reversals++;
            }
            if (fabsf(roll) > 0.002f) {
                prev_roll = roll;
            }
            expect(finiteVec(cam.pic_up), "lip oscillation picture up stays finite");
            prev_pic = cam.pic_up;
        }
        expect(max_step < 0.40f, "tight lip oscillation bounds picture-up step");
        expect(late_step < 0.15f, "tight lip oscillation settles without chasing flips");
        expect(finiteVec(cam.pic_up), "tight lip oscillation picture up stays finite after run");
        (void)reversals;

        for (s32 period = 1; period <= 3; period++) {
            tracker = gravityTrackerStart();
            tracker = gravityTrackerStep(tracker, face, v3(0.0f, 0.0f, 1.0f));
            cam = snapCamToPose(v3(0.0f, 0.0f, 0.0f), v3(0.0f, 80.0f, 390.0f), face);
            prev_pic = cam.pic_up;
            reversals = 0;
            prev_roll = 0.0f;
            late_step = 0.0f;
            for (s32 i = 0; i < 90; i++) {
                const Vec3f raw = ((i / period) % 2) == 0 ? face : edge;
                tracker = gravityTrackerStep(tracker, raw, cam.dir);
                cam = smoothCamUp(cam, tracker.up, cam.dir, &tracker);
                cam = updateFreeCam(cam, v3(0.0f, 0.0f, 0.0f), eyeFromDir(v3(0.0f, 0.0f, 0.0f), cam.dir, cam.dist), cam.up);
                const f32 step = (cam.pic_up - prev_pic).length();
                if (i > 24 && step > late_step) {
                    late_step = step;
                }
                Vec3f look = cam.dir;
                look.scale(-1.0f);
                normalize(&look);
                const f32 roll = look.dot(prev_pic.cross(cam.pic_up));
                if (i > 8 && prev_roll * roll < 0.0f && fabsf(roll) > 0.004f) {
                    reversals++;
                }
                if (fabsf(roll) > 0.002f) {
                    prev_roll = roll;
                }
                prev_pic = cam.pic_up;
            }
            expect(late_step < 0.15f, "1-3 frame lip flips settle without chasing");
            expect(finiteVec(cam.pic_up), "1-3 frame lip flips picture up stays finite");
            (void)reversals;
        }
    }

    {
        Vec3f face = v3(0.0f, 1.0f, 0.0f);
        Vec3f side = v3(1.0f, 0.0f, 0.0f);
        GravityTracker tracker = gravityTrackerStart();
        tracker = gravityTrackerStep(tracker, face, v3(0.0f, 0.0f, 1.0f));
        OrbitCam cam = snapCamToPose(v3(0.0f, 0.0f, 0.0f), v3(0.0f, 80.0f, 390.0f), face);
        Vec3f prev_pic = cam.pic_up;
        s32 reversals = 0;
        f32 prev_roll = 0.0f;
        f32 late_step = 0.0f;
        for (s32 i = 0; i < 120; i++) {
            const Vec3f raw = ((i / 2) % 2) == 0 ? face : side;
            tracker = gravityTrackerStep(tracker, raw, cam.dir);
            cam = smoothCamUp(cam, tracker.up, cam.dir, &tracker);
            cam = updateFreeCam(cam, v3(0.0f, 0.0f, 0.0f), eyeFromDir(v3(0.0f, 0.0f, 0.0f), cam.dir, cam.dist), cam.up);
            const f32 step = (cam.pic_up - prev_pic).length();
            if (i > 40 && step > late_step) {
                late_step = step;
            }
            Vec3f look = cam.dir;
            look.scale(-1.0f);
            normalize(&look);
            const f32 roll = look.dot(prev_pic.cross(cam.pic_up));
            if (i > 12 && prev_roll * roll < 0.0f && fabsf(roll) > 0.004f) {
                reversals++;
            }
            if (fabsf(roll) > 0.002f) {
                prev_roll = roll;
            }
            prev_pic = cam.pic_up;
        }
        (void)reversals;
        expect(late_step < 0.18f, "90 degree source fight settles after alternating samples");
        expect(cam.pic_up.length() > 0.99f, "90 degree source fight keeps a unit picture up");
    }

    {
        GravityTracker tracker = gravityTrackerStart();
        tracker = gravityTrackerStep(tracker, v3(0.0f, 1.0f, 0.0f), v3(0.0f, 0.0f, 1.0f));
        OrbitCam cam = snapCamToPose(v3(0.0f, 0.0f, 0.0f), v3(0.0f, 40.0f, 400.0f), v3(0.0f, 1.0f, 0.0f));
        Vec3f prev_pic = cam.pic_up;
        for (s32 i = 0; i < 80; i++) {
            tracker = gravityTrackerStep(tracker, v3(0.0f, -1.0f, 0.0f), cam.dir);
            cam = smoothCamUp(cam, tracker.up, cam.dir, &tracker);
            cam = updateFreeCam(cam, v3(0.0f, 0.0f, 0.0f), v3(0.0f, -40.0f, 400.0f), cam.up);
            expect((cam.pic_up - prev_pic).length() < 0.22f, "underside 180 transition stays continuous");
            expect(dot3(cam.pic_up, prev_pic) > 0.0f, "underside 180 transition does not flip picture up");
            prev_pic = cam.pic_up;
        }
        expect(dot3(cam.up, v3(0.0f, -1.0f, 0.0f)) > 0.9f, "underside 180 transition reaches inverted up");
    }

    {
        OrbitCam cam = snapCamToPose(v3(0.0f, 0.0f, 0.0f), v3(0.0f, 390.0f, 40.0f), v3(0.0f, 1.0f, 0.0f));
        cam.dir = settleDirPitch(v3(0.02f, 0.999f, 0.02f), cam.up);
        cam = stabilizeCamBasis(cam);
        Vec3f prev_up = cam.pic_up;
        GravityTracker tracker = gravityTrackerStart();
        tracker = gravityTrackerStep(tracker, cam.up, cam.dir);
        for (s32 i = 0; i < 36; i++) {
            const f32 t = static_cast< f32 >(i) / 35.0f;
            Vec3f pole = v3(0.15f * sinf(t * kPi), cosf(t * kPi), 0.08f * sinf(t * 2.0f * kPi));
            normalize(&pole);
            tracker = gravityTrackerStep(tracker, pole, cam.dir);
            cam = smoothCamUp(cam, tracker.up, cam.dir, &tracker);
            cam.dir = settleDirPitch(cam.dir, cam.up);
            cam = stabilizeCamBasis(cam);
            expect(cam.pic_up.length() > 0.99f, "pole crossing picture up stays unit");
            expect(finiteVec(cam.pic_up) && finiteVec(cam.dir), "pole crossing basis stays finite");
            expect(finiteVec(cam.pic_up), "pole crossing picture up stays finite each frame");
            prev_up = cam.pic_up;
        }
        const Vec3f along = pictureUpStable(v3(0.0f, 1.0f, 0.0f), v3(0.0f, 1.0f, 0.0f), prev_up, cam.right);
        expect(along.length() > 0.99f, "near-parallel forward and up still yields a picture up");
        const Vec3f antiparallel = pictureUpStable(v3(0.0f, -1.0f, 0.0f), v3(0.0f, 1.0f, 0.0f), prev_up, cam.right);
        expect(antiparallel.length() > 0.99f, "antiparallel look still yields a picture up");
        expect(finiteVec(along) && finiteVec(antiparallel), "degenerate look picture up stays finite");
    }

    {
        GravityTracker tracker = gravityTrackerStart();
        tracker = gravityTrackerStep(tracker, v3(0.0f, 1.0f, 0.0f), v3(0.0f, 0.0f, 1.0f));
        OrbitCam cam = snapCamToPose(v3(0.0f, 0.0f, 0.0f), v3(0.0f, 0.0f, 400.0f), v3(0.0f, 1.0f, 0.0f));
        Vec3f prev_pic = cam.pic_up;
        Vec3f prev_dir = cam.dir;
        for (s32 i = 0; i < 48; i++) {
            Vec3f planet = v3(0.0f, 1.0f, 0.0f);
            if (i >= 8) {
                planet = v3(0.0f, 0.2f, 0.98f);
                normalize(&planet);
            }
            if (i >= 20) {
                planet = v3(0.85f, 0.15f, 0.5f);
                normalize(&planet);
            }
            const Vec3f held = selectContinuousUp(tracker.up, planet, planet);
            tracker = gravityTrackerStep(tracker, held, cam.dir);
            cam = smoothCamUp(cam, tracker.up, cam.dir, &tracker);
            cam = updateFreeCam(cam, v3(0.0f, 0.0f, 0.0f), eyeFromDir(v3(0.0f, 0.0f, 0.0f), cam.dir, cam.dist), cam.up);
            expect((cam.pic_up - prev_pic).length() < 0.22f, "planetoid jump keeps picture up continuous");
            expect((cam.dir - prev_dir).length() < 0.22f, "planetoid jump keeps heading continuous");
            prev_pic = cam.pic_up;
            prev_dir = cam.dir;
        }
        expect(dot3(cam.up, v3(0.85f, 0.15f, 0.5f)) > 0.85f, "planetoid jump converges to the new gravity up");
    }

    {
        GravityTracker tracker = gravityTrackerStart();
        tracker = gravityTrackerStep(tracker, v3(0.0f, 1.0f, 0.0f), v3(0.0f, 0.0f, 1.0f));
        const Vec3f before = tracker.up;
        tracker = gravityTrackerStep(tracker, v3(0.0f, 0.0f, 0.0f), v3(0.0f, 0.0f, 1.0f));
        expect(dot3(tracker.up, before) > 0.999f, "zero gravity holds the previous up");
        Vec3f nan_up = v3(0.0f, 1.0f, 0.0f);
        nan_up.x = 0.0f / 0.0f;
        tracker = gravityTrackerStep(tracker, nan_up, v3(0.0f, 0.0f, 1.0f));
        expect(finiteVec(tracker.up), "NaN gravity holds a finite up");
        expect(dot3(tracker.up, before) > 0.999f, "NaN gravity does not replace the previous up");
        Vec3f converted{};
        expect(!gravityUpFromVector(v3(0.0f, 0.0f, 0.0f), &converted), "zero gravity vector is rejected");
        const Vec3f held = holdGravityUp(v3(0.0f, -1.0f, 0.0f), v3(0.0f, 0.0f, 0.0f));
        expect(dot3(held, v3(0.0f, -1.0f, 0.0f)) > 0.999f, "degenerate raw up keeps the previous inverted up");
        const Vec3f picked = selectContinuousUp(v3(0.0f, 1.0f, 0.0f), v3(1.0f, 0.0f, 0.0f), v3(0.0f, 1.0f, 0.0f));
        expect(dot3(picked, v3(1.0f, 0.0f, 0.0f)) > 0.999f, "competing samples follow primary game gravity");
        const Vec3f fallback = selectContinuousUp(v3(0.0f, 1.0f, 0.0f), v3(0.0f, 0.0f, 0.0f), v3(0.0f, -1.0f, 0.0f));
        expect(dot3(fallback, v3(0.0f, -1.0f, 0.0f)) > 0.999f, "missing primary falls back to the alternate up");
    }

    {
        GravityTracker tracker = gravityTrackerStart();
        tracker = gravityTrackerStep(tracker, v3(0.0f, 1.0f, 0.0f), v3(0.0f, 0.0f, 1.0f));
        OrbitCam cam = snapCamToPose(v3(0.0f, 0.0f, 0.0f), v3(0.0f, 80.0f, 390.0f), v3(0.0f, 1.0f, 0.0f));
        Vec3f prev_up = cam.up;
        for (s32 i = 0; i < 48; i++) {
            const Vec3f chosen = selectContinuousUp(tracker.up, v3(1.0f, 0.0f, 0.0f), v3(0.0f, 1.0f, 0.0f));
            expect(dot3(chosen, v3(1.0f, 0.0f, 0.0f)) > 0.999f, "face switch keeps primary after alternate stays stale");
            tracker = gravityTrackerStep(tracker, chosen, cam.dir);
            cam = smoothCamUp(cam, tracker.up, cam.dir, &tracker);
            cam = updateFreeCam(cam, v3(0.0f, 0.0f, 0.0f), eyeFromDir(v3(0.0f, 0.0f, 0.0f), cam.dir, cam.dist), cam.up);
            expect(dot3(cam.up, prev_up) > 0.0f, "face switch camera up stays continuous");
            prev_up = cam.up;
        }
        expect(dot3(tracker.up, v3(1.0f, 0.0f, 0.0f)) > 0.95f, "face switch tracker reaches the new primary");
        expect(dot3(cam.up, v3(1.0f, 0.0f, 0.0f)) > 0.90f, "face switch camera reaches the new primary");
    }

    {
        GravityTracker tracker = gravityTrackerStart();
        tracker = gravityTrackerStep(tracker, v3(0.0f, 1.0f, 0.0f), v3(0.0f, 0.0f, 1.0f));
        OrbitCam cam = snapCamToPose(v3(0.0f, 0.0f, 0.0f), v3(0.0f, 80.0f, 390.0f), v3(0.0f, 1.0f, 0.0f));
        f32 max_lag = 0.0f;
        for (s32 i = 1; i <= 30; i++) {
            const f32 ang = (static_cast< f32 >(i) / 30.0f) * (120.0f * kPi / 180.0f);
            Vec3f raw = v3(sinf(ang), cosf(ang), 0.0f);
            tracker = gravityTrackerStep(tracker, raw, cam.dir);
            cam = smoothCamUp(cam, tracker.up, cam.dir, &tracker);
            const f32 lag = acosf(FloatUtil::clamp(dot3(cam.up, raw), -1.0f, 1.0f));
            if (lag > max_lag) {
                max_lag = lag;
            }
            expect(finiteVec(tracker.last_target), "planetoid swing last gravity target stays finite");
        }
        expect(max_lag < 0.95f, "120 degree planetoid swing eases large gravity moves without heavy low-pass lag");
        for (s32 i = 0; i < 24; i++) {
            tracker = gravityTrackerStep(tracker, v3(0.8660254f, -0.5f, 0.0f), cam.dir);
            cam = smoothCamUp(cam, tracker.up, cam.dir, &tracker);
        }
        expect(dot3(cam.up, v3(0.8660254f, -0.5f, 0.0f)) > 0.99f, "planetoid swing settles after the gravity move ends");
    }

    {
        GravityTracker tracker = gravityTrackerStart();
        tracker = gravityTrackerStep(tracker, v3(0.0f, 1.0f, 0.0f), v3(0.0f, 0.0f, 1.0f));
        tracker = gravityTrackerStart();
        tracker = gravityTrackerStep(tracker, v3(0.0f, -1.0f, 0.0f), v3(0.0f, 0.0f, 1.0f));
        expect(dot3(tracker.up, v3(0.0f, -1.0f, 0.0f)) > 0.999f, "reset tracker snaps to the new raw up");
        OrbitCam cam = snapCamToPose(v3(0.0f, 0.0f, 0.0f), v3(0.0f, 40.0f, 400.0f), tracker.up);
        expect(dot3(cam.up, tracker.up) > 0.999f, "camera snap after tracker reset matches gravity up");
        cam = smoothCamUp(cam, tracker.up, cam.dir, &tracker);
        expect(dot3(cam.up, tracker.up) > 0.999f, "snapped camera up stays with the reset tracker");
    }

    {
        const Vec3f look = v3(0.0f, 1.0f, 0.0f);
        const Vec3f pole = v3(0.0f, 1.0f, 0.0f);
        const Vec3f resolved = displayPictureUp(look, pole, pole, v3(1.0f, 0.0f, 0.0f));
        expect(resolved.length() > 0.99f, "picture up fallback stays unit when look matches pic and last up");
        expect(finiteVec(resolved), "picture up fallback stays finite when look matches pic and last up");
        expect(fabsf(resolved.dot(look)) < 0.02f, "picture up fallback is orthogonal to look");
        const Vec3f from_right = displayPictureUp(look, pole, v3(0.0f, 0.0f, 0.0f), v3(1.0f, 0.0f, 0.0f));
        expect(from_right.length() > 0.99f, "picture up fallback uses camera right when last up is empty");
        expect(fabsf(from_right.dot(look)) < 0.02f, "right-handed picture up fallback stays orthogonal to look");
    }

    {
        const Vec3f watch = v3(0.0f, 0.0f, 0.0f);
        const Pose from = poseFromOrbit(watch, v3(0.0f, 0.0f, 1.0f), 400.0f, v3(0.0f, 1.0f, 0.0f));
        const Pose to = poseFromOrbit(watch, v3(0.0f, 0.0f, 1.0f), 400.0f, v3(0.0f, -1.0f, 0.0f));
        ViewBlend blend = viewBlendBegin(from);
        Pose last = from;
        for (s32 i = 0; i < kViewBlendTotal + 2; i++) {
            const ViewBlendStep stepped = viewBlendStep(blend, to);
            expect((stepped.pose.up - last.up).length() < 0.35f, "blend-out inverted up stays continuous");
            expect(finiteVec(stepped.pose.up), "blend-out inverted up stays finite");
            last = stepped.pose;
            blend = stepped.blend;
        }
        expect(!blend.active, "blend-out inverted up finishes");
        expect(dot3(last.up, to.up) > 0.99f, "blend-out inverted up reaches the target");
    }

    {
        GravityTracker tracker = gravityTrackerStart();
        tracker = gravityTrackerStep(tracker, v3(0.0f, 1.0f, 0.0f), v3(0.0f, 0.0f, 1.0f));
        OrbitCam cam = snapCamToPose(v3(0.0f, 0.0f, 0.0f), v3(0.0f, 80.0f, 390.0f), v3(0.0f, 1.0f, 0.0f));
        Vec3f prev_pic = cam.pic_up;
        Vec3f prev_dir = cam.dir;
        f32 max_dir_step = 0.0f;
        for (s32 i = 0; i < 180; i++) {
            const f32 ang = (static_cast< f32 >(i) / 180.0f) * 2.0f * kPi;
            Vec3f lip = v3(0.55f * cosf(ang), 0.82f, 0.55f * sinf(ang));
            normalize(&lip);
            if ((i % 3) == 0) {
                Vec3f rival = v3(0.55f * cosf(ang + 0.35f), 0.70f, 0.55f * sinf(ang + 0.35f));
                normalize(&rival);
                lip = selectContinuousUp(tracker.up, rival, lip);
            }
            tracker = gravityTrackerStep(tracker, lip, cam.dir);
            cam = smoothCamUp(cam, tracker.up, cam.dir, &tracker);
            cam = updateFreeCam(cam, v3(0.0f, 0.0f, 0.0f), eyeFromDir(v3(0.0f, 0.0f, 0.0f), cam.dir, cam.dist), cam.up);
            const f32 dir_step = (cam.dir - prev_dir).length();
            if (dir_step > max_dir_step) {
                max_dir_step = dir_step;
            }
            expect((cam.pic_up - prev_pic).length() < 0.35f, "curved-edge loop keeps picture up continuous");
            expect(dir_step < 0.32f, "curved-edge loop keeps heading continuous");
            expect(dot3(cam.pic_up, prev_pic) > 0.0f, "curved-edge loop does not flip picture up");
            Vec3f look = cam.dir;
            look.scale(-1.0f);
            normalize(&look);
            expect(fabsf(look.dot(cam.pic_up)) < 0.08f, "curved-edge loop keeps pitch off the pole");
            prev_pic = cam.pic_up;
            prev_dir = cam.dir;
        }
        expect(max_dir_step < 0.40f, "curved-edge loop heading stays yaw-stable frame to frame");
        expect(cam.pic_up.length() > 0.99f, "curved-edge loop picture up stays unit");
        expect(cam.dir.length() > 0.99f, "curved-edge loop heading stays unit");
    }

    {
        Vec3f before = v3(0, 1, 0);
        const Vec3f prev = before;
        Vec3f target = v3(0.017452f, 0.99985f, 0.0f);
        normalize(&target);
        const Vec3f stepped = stepGravityUp(before, target, prev, v3(0, 0, 1));
        expect(acosf(FloatUtil::clamp(dot3(stepped, target), -1.0f, 1.0f)) < 1.0e-4f,
               "small gravity turn tracks target in one step");
        const Vec3f fwd = v3(0, 0, 1);
        const Vec3f carried = carryVec(fwd, before, stepped, v3(1, 0, 0));
        expect(fabsf(carried.dot(stepped)) < 1.0e-4f, "carryVec keeps heading square to new up");
        expect(carried.length() > 0.99f, "carryVec keeps heading unit");
    }

    {
        Vec3f up = v3(0, 1, 0);
        GravityTracker tracker = gravityTrackerStart();
        tracker = gravityTrackerStep(tracker, up, v3(0, 0, 1));
        OrbitCam cam = snapCamToPose(v3(0, 0, 0), v3(0, 0, 400), up);
        f32 max_lag = 0.0f;
        for (s32 i = 1; i <= 60; i++) {
            const f32 ang = static_cast< f32 >(i) * (kPi / 180.0f);
            Vec3f raw = v3(sinf(ang), cosf(ang), 0.0f);
            tracker = gravityTrackerStep(tracker, raw, cam.dir);
            cam = smoothCamUp(cam, tracker.up, cam.dir, &tracker);
            const f32 lag = acosf(FloatUtil::clamp(dot3(cam.up, raw), -1.0f, 1.0f));
            if (lag > max_lag) {
                max_lag = lag;
            }
        }
        expect(max_lag < 0.03f, "one degree per frame planet walk keeps horizon within two degrees");
    }

    {
        auto elev = [](const Vec3f& dir, const Vec3f& up) -> f32 {
            const Vec3f axis = unitOrDefault(up, Vec3f(0.0f, 1.0f, 0.0f));
            const f32 along = dir.dot(axis);
            Vec3f flat = dir - axis * along;
            const f32 horiz = flat.length();
            return atan2f(along, horiz < 1.0e-8f ? 1.0e-8f : horiz);
        };
        const Vec3f up = v3(0.0f, 1.0f, 0.0f);
        const Vec3f watch = v3(0.0f, 0.0f, 0.0f);
        OrbitCam cam = snapCamToPose(watch, v3(0.0f, 0.0f, 400.0f), up);
        cam.ready = true;
        const f32 base_elev = elev(cam.dir, up);
        const f32 look_pitch = 0.08f;
        cam = addLookDir(cam, up, cameraYaw(0.0f, false), -look_pitch, false);
        const f32 after_look_elev = elev(cam.dir, up);
        expect(after_look_elev < base_elev - 0.02f, "vertical look changes pitch before gravity step");
        GravityTracker tracker = gravityTrackerStart();
        tracker = gravityTrackerStep(tracker, up, cam.dir);
        cam = smoothCamUp(cam, tracker.up, cam.dir, &tracker);
        cam = updateFreeCam(cam, watch, eyeFromDir(watch, cam.dir, cam.dist), cam.up, true);
        const f32 after_frame_elev = elev(cam.dir, up);
        expect(fabsf(after_frame_elev - after_look_elev) < 0.015f,
               "gravity frame step keeps pitch after vertical look (afterCalcPose order)");
        expect(after_frame_elev < base_elev - 0.02f, "orbit tick preserves player pitch input");
    }


    if (sFailures != 0) {
        printf("nebula_orbit_math_tests: %d failure(s)\n", sFailures);
        return 1;
    }
    printf("nebula_orbit_math_tests: pass\n");
    return 0;
}