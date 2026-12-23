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
        expect(frames > 38 && frames < 72, "180 flip gravity smoothing duration");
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
        const Vec3f ray = v3(0, 50, 400);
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
        const ViewBlendStep mid = viewBlendStep(blend, far_dialogue);
        expect((mid.pose.eye - mod.eye).length() > 0.01f, "dialogue blend moves from orbit eye");
        expect((mid.pose.eye - far_dialogue.eye).length() < (mod.eye - far_dialogue.eye).length(),
               "dialogue blend eases toward target");
    }

    expect(idleDriftRate(0) == 0.0f, "idle drift grace at zero");
    expect(idleDriftRate(kIdleGraceFrames - 1) == 0.0f, "idle drift grace before ramp");
    expect(idleDriftRate(kIdleGraceFrames + kIdleRampFrames) > kIdleDriftCap - 0.002f, "idle drift reaches cap");

    if (sFailures != 0) {
        printf("nebula_orbit_math_tests: %d failure(s)\n", sFailures);
        return 1;
    }
    printf("nebula_orbit_math_tests: pass\n");
    return 0;
}