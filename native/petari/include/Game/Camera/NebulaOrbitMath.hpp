#pragma once

// Decoupled orbit camera math (galaxy-orbit-camera/source/orbit.lum 0.7.4). Tests run without game calls;
// native/tests/nebula_orbit_math_tests.cpp mirrors tools/test_orbit.py for the ported pieces.

#include <nebula_geometry.hpp>

namespace NebulaOrbit {

constexpr f32 kPi = 3.14159265f;
// NebulaFreeCam tilt limits: about -22° below horizon to +78° above (ground play).
constexpr f32 kPitchLow = -0.383972435f;
constexpr f32 kPitchHigh = 1.36135679f;
constexpr f32 kPitchSoft = 0.157079633f;  // 9° deceleration band at each limit
constexpr f32 kCamStepDt = 1.0f / 60.0f;  // orbit camera updates once per 60 Hz game tick
constexpr f32 kRunPitchSettleQuiet = 0.7f;

constexpr s32 kPullGrace = 3;
constexpr f32 kPullInRate = 0.62f;
constexpr f32 kPullOutRate = 0.08f;
constexpr f32 kPullOutStep = 14.0f;
constexpr f32 kTeleportWatch = 1000.0f;
constexpr f32 kDistSmooth = 0.14f;
constexpr f32 kLockBlendRate = 0.12f;
constexpr f32 kResetDirStep = 0.35f;
constexpr f32 kUpSmoothRate = 0.22f;
constexpr f32 kUpSmoothMaxStep = 0.14f;
constexpr f32 kUpFlipGentleStep = 0.048f;
constexpr f32 kUpFlipRampAngle = 0.698132f;  // ~40 degrees
constexpr f32 kWatchVertSmooth = 0.20f;
constexpr f32 kWatchTangentSmooth = 0.47f;
constexpr f32 kWatchSmoothTime = 0.12f;
constexpr f32 kPullSmoothTime = 0.10f;
constexpr f32 kPitchSettleStep = 0.08f;
constexpr f32 kBasisTwistRate = 0.28f;
constexpr f32 kBasisTwistMaxStep = 0.12f;
// Gravity frame track (NebulaFreeCam camera.c frame_step, keepvaibin/NebulaFreeCam, GPL-3.0-only).
constexpr f32 kGravityStepLo = 1.6f * kPi / 180.0f;
constexpr f32 kGravityStepHi = 3.2f * kPi / 180.0f;
constexpr f32 kGravityEaseTau = 1.0f / 7.0f;
constexpr f32 kGravityMaxTurnRate = 5.0f;  // radians per second cap on the eased move
constexpr f32 kGravityFlipAngle = 150.0f * kPi / 180.0f;
constexpr s32 kViewBlendTotal = 27;
constexpr s32 kIdleGraceFrames = 240;
constexpr s32 kIdleRampFrames = 165;
constexpr f32 kIdleDriftCap = 0.016f;

struct Offset {
    f32 yaw = 0.0f;
    f32 pitch = 0.0f;
};

struct Pose {
    Vec3f eye{};
    Vec3f at{};
    Vec3f up{};
    f32 fov = 45.0f;
};

struct Pull {
    bool ready = false;
    f32 dist = 0.0f;
    s32 hit_frames = 0;
    f32 vel = 0.0f;
    f32 last_want = 0.0f;
    bool last_blocked = false;
};

struct OrbitCam {
    bool ready = false;
    Vec3f dir{};
    f32 dist = 400.0f;
    Vec3f up{};
    Vec3f watch{};
    Vec3f watch_vel{};
    Vec3f pic_up{};
    Vec3f right{};
    Vec3f twist_axis{};
    bool basis_ready = false;
};

struct ViewBlend {
    bool active = false;
    s32 frame = 0;
    Pose from{};
    Vec3f up{};
    Vec3f right{};
    Vec3f twist_axis{};
};

struct GravityTracker {
    bool ready = false;
    Vec3f up{};           // this frame's raw gravity-up target from the game
    Vec3f last_target{};  // previous frame's raw target (cam.last_up in NebulaFreeCam)
};

struct DirAndDist {
    Vec3f dir{};
    f32 dist = 0.0f;
};

Pull pullStart();
ViewBlend viewBlendIdle();
ViewBlend viewBlendBegin(const Pose& from);
OrbitCam camStart();
GravityTracker gravityTrackerStart();

Vec3f localUp(const Vec3f& gravity);
bool finiteVec(const Vec3f& v);
bool gravityUpFromVector(const Vec3f& gravity, Vec3f* out);
Vec3f holdGravityUp(const Vec3f& previous, const Vec3f& raw);
Vec3f selectContinuousUp(const Vec3f& previous, const Vec3f& primary, const Vec3f& alternate);
GravityTracker gravityTrackerStep(const GravityTracker& now, const Vec3f& raw, const Vec3f& ref_dir);
Vec3f rotateAround(const Vec3f& v, const Vec3f& axis, f32 angle);
Vec3f slerpUp(const Vec3f& from_up, const Vec3f& to_up, f32 rate, f32 max_step, const Vec3f& ref_dir);
Vec3f slerpUp(const Vec3f& from_up, const Vec3f& to_up, f32 rate, f32 max_step, const Vec3f& ref_dir, const Vec3f& prev_axis);

Pose poseFromOrbit(const Vec3f& watch, const Vec3f& dir, f32 dist, const Vec3f& up);
Pose poseFromOrbitCam(const OrbitCam& cam);
Pose poseFromGame(const Vec3f& watch, const Vec3f& eye, const Vec3f& up);

struct ViewBlendStep {
    Pose pose{};
    ViewBlend blend{};
};
ViewBlendStep viewBlendStep(const ViewBlend& blend, const Pose& to);

f32 idleDriftRate(s32 idle_frames);
f32 adaptiveUpMaxStep(const Vec3f& from_up, const Vec3f& to_up);
Vec3f smoothWatchPos(const Vec3f& smoothed, const Vec3f& raw, const Vec3f& up);
Vec3f smoothWatchPosDamped(const Vec3f& smoothed, const Vec3f& raw, Vec3f* vel, const Vec3f& up);
OrbitCam smoothCamUp(const OrbitCam& cam, const Vec3f& target_up, const Vec3f& ref_dir);
OrbitCam smoothCamUp(const OrbitCam& cam, const Vec3f& target_up, const Vec3f& ref_dir, GravityTracker* tracker);

Vec3f carryVec(const Vec3f& v, const Vec3f& from_dir, const Vec3f& to_dir, const Vec3f& flip_spare);
Vec3f stepGravityUp(const Vec3f& before, const Vec3f& target, const Vec3f& prev_target, const Vec3f& ref_dir);
Vec3f parallelTransportDir(const Vec3f& dir, const Vec3f& from_up, const Vec3f& to_up);
Vec3f parallelTransportDir(const Vec3f& dir, const Vec3f& from_up, const Vec3f& to_up, const Vec3f& prev_axis);

DirAndDist dirFromEye(const Vec3f& watch, const Vec3f& eye);
Vec3f eyeFromDir(const Vec3f& watch, const Vec3f& dir, f32 dist);
bool watchTeleported(const Vec3f& prev, const Vec3f& next);
OrbitCam snapCamToPose(const Vec3f& watch, const Vec3f& eye, const Vec3f& up);
Vec3f turnDir(const Vec3f& dir, const Vec3f& up, f32 yaw, f32 pitch);
[[nodiscard]] f32 applySoftPitchDelta(f32 elev, f32 delta, f32 lo, f32 hi, f32 soft);
[[nodiscard]] f32 runPitchSettleElev(f32 elev, f32 lo, f32 quiet_seconds, f32 stick_power, f32 dt, bool enabled);
Vec3f clampDirPitch(const Vec3f& offset, const Vec3f& up);
Vec3f settleDirPitch(const Vec3f& dir, const Vec3f& up);
Vec3f pictureUp(const Vec3f& dir, const Vec3f& up);
Vec3f pictureUpStable(const Vec3f& dir, const Vec3f& gravity_up, const Vec3f& prev_up, const Vec3f& prev_right);
Vec3f displayPictureUp(const Vec3f& look, const Vec3f& pic, const Vec3f& prev_pic, const Vec3f& prev_right);
OrbitCam stabilizeCamBasis(const OrbitCam& cam);
Vec3f blendDir(const Vec3f& from, const Vec3f& to, f32 t);
Vec3f blendDir(const Vec3f& from, const Vec3f& to, f32 t, const Vec3f& prev_axis);
f32 stepDist(f32 now, f32 target, f32 rate);

OrbitCam updateFreeCam(const OrbitCam& cam, const Vec3f& watch, const Vec3f& game_eye, const Vec3f& up);
OrbitCam updateLockedCam(const OrbitCam& cam, const Vec3f& watch, const Vec3f& game_eye, const Vec3f& up);
OrbitCam cameraChange(const OrbitCam& cam, const Vec3f& watch, const Vec3f& up);
OrbitCam resetStepDir(const OrbitCam& cam, const Vec3f& target_dir, f32 step);
bool resetDoneDir(const OrbitCam& cam, const Vec3f& target_dir);
f32 cameraYaw(f32 look_yaw, bool invert_x);
OrbitCam addLookDir(const OrbitCam& cam, const Vec3f& up, f32 yaw, f32 pitch, bool invert_y);
OrbitCam applyRunPitchSettle(const OrbitCam& cam, const Vec3f& up, f32 quiet_seconds, f32 stick_power, f32 dt,
                             bool enabled);
OrbitCam idleDriftDir(const OrbitCam& cam, const Vec3f& target_dir, bool locked, bool idle, f32 rate);

f32 pullDistance(const Vec3f& at, const Vec3f& eye, const Vec3f& hit, f32 margin);
f32 softenWallPull(const Vec3f& ray_dir, const Vec3f& hit_normal, f32 want, f32 clear);
Pull pullStep(const Pull& now, f32 want, f32 clear, bool blocked);
Vec3f pullIn(const Vec3f& at, const Vec3f& eye, const Vec3f& hit, f32 margin);
Vec3f smoothGravityUp(const Vec3f& smoothed, const Vec3f& raw, const Vec3f& ref_dir);
Vec3f smoothGravityUp(const Vec3f& smoothed, const Vec3f& raw, const Vec3f& ref_dir, Vec3f* twist_axis);

Pose applyOrbit(const Vec3f& eye, const Vec3f& at, const Vec3f& up, f32 yaw, f32 pitch);
Offset addLook(const Offset& offset, f32 yaw, f32 pitch, bool invert_y);
Offset resetStep(const Offset& offset, f32 step);
bool resetDone(const Offset& offset);
Offset idleDrift(const Offset& offset, bool locked, bool idle, f32 rate);

}  // namespace NebulaOrbit
