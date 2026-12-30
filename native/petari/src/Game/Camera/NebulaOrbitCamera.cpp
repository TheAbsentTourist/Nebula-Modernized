#include "Game/Camera/NebulaOrbitCamera.hpp"

#include "Game/AudioLib/AudSystem.hpp"
#include "Game/AudioLib/AudWrap.hpp"
#include "Game/Camera/Camera.hpp"
#include "Game/Camera/CameraDirector.hpp"
#include "Game/Camera/CameraManEvent.hpp"
#include "Game/Camera/CameraManGame.hpp"
#include "Game/Camera/CameraPoseParam.hpp"
#include "Game/Camera/NebulaOrbitCameras.hpp"
#include "Game/Camera/NebulaOrbitArmCollision.hpp"
#include "Game/Camera/NebulaOrbitFollow.hpp"
#include "Game/Camera/NebulaOrbitLookInput.hpp"
#include "Game/Camera/NebulaOrbitMath.hpp"
#include "Game/Camera/NebulaOrbitModes.hpp"
#include "Game/Camera/NebulaOrbitRecenter.hpp"
#include "Game/Camera/NebulaOrbitYield.hpp"
#include "Game/Camera/NebulaOrbitZoom.hpp"
#include "Game/Camera/CameraParamChunk.hpp"
#include "Game/Camera/CameraParamChunkID.hpp"
#include "Game/Player/MarioAccess.hpp"
#include "Game/Player/MarioActor.hpp"
#include "Game/Scene/SceneObjHolder.hpp"
#include "Game/Screen/NebulaSettingsMenu.hpp"
#include "Game/System/LumaDrawView.hpp"
#include "Game/System/NebulaHost.hpp"
#include "Game/System/NebulaMods.hpp"
#include "Game/Util/CameraUtil.hpp"
#include "Game/Util/DemoUtil.hpp"
#include "Game/Util/EventUtil.hpp"
#include "Game/Util/GravityUtil.hpp"
#include "Game/Util/MapUtil.hpp"
#include "Game/MapObj/GCapture.hpp"
#include "Game/Util/PlayerUtil.hpp"
#include "Game/Util/SceneUtil.hpp"
#include "Game/System/StarPointerOnOffController.hpp"
#include "Game/Util/StarPointerUtil.hpp"

#include <galaxy/orbit_camera/orbit_host_bridge.h>
#include <nebula_format.h>

#include <cmath>
#include <cstring>

namespace {

using namespace NebulaOrbit;

constexpr f32 kLookIdle = 0.0008f;

struct Settings {
    bool enabled = true;
    f32 look_scale = 0.4f;
    f32 pointer_gain = 0.5f;
    bool invert_x = false;
    bool invert_y = false;
    bool collision = true;
    bool run_pitch_settle = true;
    FollowAssist follow_assist = FollowAssist::Classic;
    bool chase_mode = true;
    bool zoom = true;
    bool zoom_fov = true;
    ZoomPreset zoom_preset = ZoomPreset::Normal;
    bool eased_recenter = true;
    bool fixed_takeover = true;
};

Settings loadSettings() {
    Settings s;
    s.enabled = NebulaHost::option(NEBULA_OPTION_ORBIT_ENABLED) != 0u;
    s.look_scale = static_cast< f32 >(NebulaHost::option(NEBULA_OPTION_ORBIT_LOOK_SCALE_MILLI)) * 0.001f;
    s.pointer_gain = static_cast< f32 >(NebulaHost::option(NEBULA_OPTION_ORBIT_POINTER_GAIN_MILLI)) * 0.001f;
    s.invert_x = NebulaHost::option(NEBULA_OPTION_ORBIT_INVERT_X) != 0u;
    s.invert_y = NebulaHost::option(NEBULA_OPTION_ORBIT_INVERT_Y) != 0u;
    s.collision = NebulaHost::option(NEBULA_OPTION_ORBIT_COLLISION) != 0u;
    s.run_pitch_settle = NebulaHost::option(NEBULA_OPTION_ORBIT_RUN_PITCH_SETTLE) != 0u;
    switch (NebulaHost::option(NEBULA_OPTION_ORBIT_FOLLOW_ASSIST)) {
    case 0u:
        s.follow_assist = FollowAssist::Off;
        break;
    case 1u:
        s.follow_assist = FollowAssist::Subtle;
        break;
    default:
        s.follow_assist = FollowAssist::Classic;
        break;
    }
    s.chase_mode = NebulaHost::option(NEBULA_OPTION_ORBIT_CHASE_MODE) != 0u;
    s.zoom = NebulaHost::option(NEBULA_OPTION_ORBIT_ZOOM) != 0u;
    s.zoom_fov = NebulaHost::option(NEBULA_OPTION_ORBIT_ZOOM_FOV) != 0u;
    const u32 preset = NebulaHost::option(NEBULA_OPTION_ORBIT_ZOOM_PRESET);
    s.zoom_preset = preset == 0u ? ZoomPreset::Close : preset >= 2u ? ZoomPreset::Far : ZoomPreset::Normal;
    s.eased_recenter = NebulaHost::option(NEBULA_OPTION_ORBIT_EASED_RECENTER) != 0u;
    s.fixed_takeover = NebulaHost::option(NEBULA_OPTION_ORBIT_FIXED_TAKEOVER) != 0u;
    if (s.look_scale < 0.05f) {
        s.look_scale = 0.05f;
    }
    if (s.look_scale > 4.0f) {
        s.look_scale = 4.0f;
    }
    if (s.pointer_gain < 0.05f) {
        s.pointer_gain = 0.05f;
    }
    return s;
}

bool hasPlayer() {
    return MR::isExistSceneObj(SceneObj_MarioHolder) && MarioAccess::getPlayerActor() != nullptr;
}

bool hasStage() {
    return MR::isExistSceneObj(SceneObj_CameraDirector);
}

OrbitCam sCam = camStart();
ModeState sMode = modeStart();
bool sResetting = false;
MenuClick sMenuClick = menuClickStart();
bool sMenuWas = false;
bool sMenuLeftWas = false;
bool sMouseMiddleWas = false;
NebulaOrbitArm::ArmState sArm = NebulaOrbitArm::armStateStart();
Vec3f sPlayerPosPrev{};
u32 sPlayerPosTick = 0xffffffffu;
bool sWasGameView = false;
ViewBlend sBlend = viewBlendIdle();
bool sHolding = false;
FollowState sFollow = followStateStart();
Pose sLastDisplayed{};
f32 sLastFov = 45.0f;
bool sLastDisplayedValid = false;
char sLastCameraKind[48] = "";
bool sPlayAiming = false;
bool sPlayBits = false;
Pose sLastGameViewTarget{};
bool sLastGameViewTargetValid = false;
OrbitCam sSavedPlayCam = camStart();
bool sSavedPlayCamValid = false;
GravityTracker sGravity = gravityTrackerStart();
u32 sCamTick = 0;
u32 sGravityTick = 0xffffffffu;
LookTurnState sLookTurn{};
f32 sLookQuietSeconds = 10.0f;
f32 sZoomDistTo = 1050.0f;
f32 sZoomTau = 0.38f;
bool sZoomSeeded = false;
RecenterEase sRecenter = recenterEaseIdle();
YieldPersistence sYield{};
bool sFramedTookOver = false;
bool sGameViewThisTick = false;
Vec3f sLastMove{};
Vec3f sLastPlayerPos{};
bool sLastPlayerPosValid = false;

bool sampleGravityUp(MarioActor* mario, const Vec3f& pos, Vec3f* out) {
    Vec3f pull;
    if (!MR::calcGravityVector(mario, pos, &pull, nullptr, nullptr)) {
        return false;
    }
    return gravityUpFromVector(pull, out);
}

Vec3f queryPlayerGravityUp(const Vec3f& previous) {
    if (!hasPlayer()) {
        return holdGravityUp(previous, previous);
    }
    MarioActor* const mario = MarioAccess::getPlayerActor();
    if (MR::isPlayerGCaptured()) {
        return holdGravityUp(previous, previous);
    }
    Vec3f primary{};
    Vec3f alternate{};
    bool have_primary = false;
    bool have_alternate = false;

    // NebulaFreeCam tracks Mario's air gravity so the horizon follows the walk path.
    have_primary = gravityUpFromVector(mario->getAirGravityVec(), &primary);

    // Bind/rush yields orbit view (`isPlayerInRush`). Pose Y from `getPlayerBaseMtx`
    // spins through Launch Star / pull-star / tumble animations, so gravity-up stays
    // on sampled gravity when air gravity is unusable.
    if (MR::isPlayerElementModeBee()) {
        if (!have_primary) {
            have_primary = sampleGravityUp(mario, mario->mPosition, &primary);
        }
        have_alternate = sampleGravityUp(mario, mario->mCenterPos, &alternate);
    } else if (!have_primary) {
        Vec3f gravity;
        mario->getGravityVector(&gravity);
        have_primary = gravityUpFromVector(gravity, &primary);
        have_alternate = sampleGravityUp(mario, mario->mCenterPos, &alternate);
        if (!have_primary) {
            have_primary = sampleGravityUp(mario, mario->mPosition, &primary);
        }
    } else {
        have_alternate = sampleGravityUp(mario, mario->mCenterPos, &alternate);
    }

    if (!have_primary && !have_alternate) {
        Vec3f player_up;
        mario->getUpVec(&player_up);
        if (finiteVec(player_up) && player_up.squared() > 1.0e-8f) {
            return holdGravityUp(previous, player_up);
        }
        return holdGravityUp(previous, previous);
    }
    if (!have_primary) {
        return selectContinuousUp(previous, alternate, alternate);
    }
    if (!have_alternate) {
        return selectContinuousUp(previous, primary, primary);
    }
    return selectContinuousUp(previous, primary, alternate);
}

Vec3f gravityUp() {
    if (sGravity.ready && sGravityTick == sCamTick) {
        return sGravity.up;
    }
    const Vec3f previous = sGravity.ready ? sGravity.last_target : Vec3f(0.0f, 1.0f, 0.0f);
    const Vec3f raw = queryPlayerGravityUp(previous);
    // Camera-kind changes and game-view exits also ask for gravity in the same
    // tick as afterCalcPose; caching the raw target once per tick avoids double steps.
    sGravity.up = raw;
    sGravity.ready = true;
    sGravityTick = sCamTick;
    return raw;
}

bool menuActive() {
    if (NebulaSettingsMenu::isShown()) {
        return true;
    }
    if (MR::isStarPointerPauseMenuActive()) {
        return true;
    }
    if (AudSystem* const audio = AudWrap::getSystem(); audio != nullptr) {
        if (audio->isPauseMenuActive() || audio->isHomeButtonMenuActive()) {
            return true;
        }
    }
    if (MR::isSystemTalking() || MR::isNormalTalking()) {
        return true;
    }
    return false;
}

s32 gameStarPointerMode() {
    StarPointerOnOffController* const controller = MR::getStarPointerOnOffController();
    return controller != nullptr ? controller->mMode : -1;
}

bool pointerMenuContext(const galaxy::orbit_camera::OrbitHostFrame& host) {
    if (!host.window_focused) {
        return false;
    }
    if (!hasPlayer()) {
        return true;
    }
    if (menuActive()) {
        return true;
    }
    if (pointerMenuMode(host.star_pointer_mode)) {
        return true;
    }
    return false;
}

bool sphereSelectorPointerMode(s32 mode) {
    return mode == StarPointerMode_SphereSelectorOnReaction || mode == StarPointerMode_SphereSelectorFinger;
}

// Camera yield: sphere-selector modes from the host frame or the game
// controller, without waiting on window focus. Pause/talk still use the
// focused pointer-menu context.
bool cameraPointerMenu(const galaxy::orbit_camera::OrbitHostFrame& host) {
    return pointerMenuYieldsCamera(pointerMenuContext(host),
                                   sphereSelectorPointerMode(host.star_pointer_mode) ||
                                       sphereSelectorPointerMode(gameStarPointerMode()));
}

const char* currentCameraType(CameraDirector* director);

FollowContext buildFollowContext(const Settings& settings, CameraDirector* director) {
    FollowContext ctx{};
    ctx.assist = settings.follow_assist;
    ctx.chase_mode = settings.chase_mode;
    ctx.chase_scene = cameraChaseKind(currentCameraType(director));
    ctx.swim = MR::isPlayerSwimming();
    ctx.fly = MR::isPlayerFlying();
    ctx.ground = MR::isOnGroundPlayer();
    ctx.captured = MR::isPlayerGCaptured();
    ctx.up = sCam.up;
    if (!hasPlayer()) {
        return ctx;
    }
    MarioActor* const mario = MarioAccess::getPlayerActor();
    Vec3f pos = mario->mCenterPos;
    if (sFollow.have_last_pos) {
        ctx.move = pos - sFollow.last_pos;
    }
    sFollow.last_pos = pos;
    sFollow.have_last_pos = true;
    mario->getFrontVec(&ctx.front);
    const Vec3f* const vel_ptr = MarioAccess::getVelocity();
    const Vec3f vel = vel_ptr != nullptr ? *vel_ptr : Vec3f{};
    Vec3f axis = ctx.up;
    if (axis.squared() < 1.0e-8f) {
        axis.set(0.0f, 1.0f, 0.0f);
    }
    Vec3f flat_vel = vel - axis * vel.dot(axis);
    ctx.flat_speed = flat_vel.length();
    f32 stick_x = 0.0f;
    f32 stick_y = 0.0f;
    mario->getStickValue(&stick_x, &stick_y);
    ctx.stick_active = (stick_x * stick_x + stick_y * stick_y) > 0.01f;
    return ctx;
}

bool cannonView() {
    return MR::isActiveLauncherCamera() || MR::isActiveLauncherFlightCamera();
}

bool yielding() {
    if (MR::isDemoActive()) {
        return true;
    }
    if (MR::isFirstPersonCamera()) {
        return true;
    }
    if (MR::isPlayerInRush()) {
        return true;
    }
    if (cannonView()) {
        return true;
    }
    return false;
}

void seedZoomFromSettings(const Settings& settings, const OrbitCam& cam, bool ready) {
    if (sZoomSeeded && ready) {
        return;
    }
    sZoomDistTo = settings.zoom ? zoomPresetDistance(settings.zoom_preset)
                                : (cam.ready ? cam.dist : zoomPresetDistance(settings.zoom_preset));
    sZoomTau = 0.38f;
    sZoomSeeded = true;
}

const char* currentChunkName(CameraDirector* director) {
    if (director == nullptr || director->mCameraManGame == nullptr) {
        return "";
    }
    CameraParamChunk* const chunk = director->mCameraManGame->mChunk;
    if (chunk == nullptr || chunk->mParamChunkID == nullptr) {
        return "";
    }
    const char* const name = chunk->mParamChunkID->mName;
    return name != nullptr ? name : "";
}

bool cameraZoomedIn(CameraDirector* director) {
    if (director == nullptr || director->mCameraManGame == nullptr) {
        return false;
    }
    return director->mCameraManGame->mZoomedIn;
}

bool wantsCameraControl(bool middle_pressed, f32 look_yaw, f32 look_pitch, s32 wheel) {
    if (middle_pressed || wheel != 0) {
        return true;
    }
    return std::fabs(look_yaw) >= kLookIdle || std::fabs(look_pitch) >= kLookIdle;
}

YieldPlace activeYieldPlace(CameraDirector* director, const Settings& settings, bool wants_control, bool player_looked) {
    YieldQuery query{};
    query.place = yieldPlaceForCameraKind(currentCameraType(director));
    query.zoomed_in = cameraZoomedIn(director);
    query.on_ground = MR::isOnGroundPlayer();
    query.player_looked = player_looked;
    query.wants_control = wants_control;
    query.fixed_takeover = settings.fixed_takeover;
    query.zone_name = MR::getCurrentPlacementZoneName();
    query.chunk_name = currentChunkName(director);
    return yieldPlaceWithPersistence(&sYield, query);
}

bool blueStarPullActive() {
    if (!hasPlayer()) {
        return false;
    }
    return blueStarPullPointerScene(MR::isPlayerInAreaObj("BlueStarGuidanceCube"),
                                    MR::isOnGameEventFlagOffAstroDomeGuidance(), MR::isSystemTalking());
}

bool gameViewActive(const galaxy::orbit_camera::OrbitHostFrame& host, CameraDirector* director, const Settings& settings,
                    bool wants_control, bool player_looked) {
    if (orbitYieldsToNativeView(hasPlayer(), cameraPointerMenu(host), yielding(),
                                director != nullptr && director->isEventCameraActive(), currentCameraType(director))) {
        return true;
    }
    if (blueStarPullActive()) {
        return true;
    }
    const YieldPlace place = activeYieldPlace(director, settings, wants_control, player_looked);
    if (!orbitPeekGameView(sYield, place, settings.fixed_takeover)) {
        return false;
    }
    if (place == YieldPlace::None) {
        return false;
    }
    if (player_looked || (place == YieldPlace::Fixed && sYield.fixed_taken)) {
        return false;
    }
    return true;
}

bool cutsToNativeInterpolator(const galaxy::orbit_camera::OrbitHostFrame& host, CameraDirector* director) {
    return orbitCutsToNativeInterpolator(director != nullptr && director->isEventCameraActive(), cameraPointerMenu(host));
}

CameraPoseParam* currentPose(CameraDirector* director) {
    if (director == nullptr) {
        return nullptr;
    }
    return director->mPoseParam1;
}

const char* currentCameraType(CameraDirector* director) {
    if (!hasStage() || director == nullptr) {
        return "";
    }
    CameraHolder* const holder = director->getHolder();
    if (holder == nullptr) {
        return "";
    }
    Camera* camera = nullptr;
    if (director->isEventCameraActive()) {
        if (director->mCameraManEvent != nullptr) {
            camera = director->mCameraManEvent->mCamera;
        }
    } else if (director->mCameraManGame != nullptr) {
        camera = director->mCameraManGame->mCamera;
    }
    if (camera == nullptr) {
        return "";
    }
    const s32 index = holder->getIndexOf(camera);
    if (index < 0) {
        return "";
    }
    const char* const kind = holder->getNameStrOf(index);
    return kind != nullptr ? kind : "";
}

Pose displayedOr(const Pose& fallback) {
    if (sLastDisplayedValid && (sLastDisplayed.at - sLastDisplayed.eye).length() >= 1.0f) {
        Pose shown = sLastDisplayed;
        shown.fov = sLastFov;
        return shown;
    }
    return fallback;
}

Pose gameViewPose(CameraPoseParam* pose) {
    if (pose == nullptr) {
        return Pose{};
    }
    Vec3f up = pose->mUpVec;
    if (up.squared() < 1.0e-8f) {
        up = MR::getCamYdir();
    }
    if (up.squared() < 1.0e-8f) {
        up = pose->mWatchUpVec;
    }
    Pose out = poseFromGame(pose->mWatchPos, pose->mPos, up);
    out.up = up;
    Vec3f look = pose->mWatchPos - pose->mPos;
    if (look.squared() > 1.0e-8f) {
        look = look * (1.0f / look.length());
        Vec3f projected = up - look * up.dot(look);
        if (projected.squared() > 1.0e-8f) {
            projected = projected * (1.0f / projected.length());
            out.up = projected;
        }
    }
    out.fov = pose->mFovy;
    if (out.fov < 2.0f || out.fov > 178.0f) {
        out.fov = 45.0f;
    }
    return out;
}

Pose modViewPose() {
    if (!sCam.ready) {
        return Pose{};
    }
    Pose pose = poseFromOrbitCam(sCam);
    if (sArm.shown_arm > 1.0f && sArm.shown_arm + 0.5f < sCam.dist) {
        const f32 len = sCam.dir.length();
        if (len > 1.0e-6f) {
            pose.eye = sCam.watch + sCam.dir * (sArm.shown_arm / len);
        }
    }
    pose.fov = sLastFov;
    return pose;
}

void beginGameViewBlend() {
    const Pose shown = displayedOr(modViewPose());
    if ((shown.at - shown.eye).length() >= 1.0f) {
        sBlend = viewBlendBegin(shown);
    }
}

Vec3f armUnit(const Vec3f& v, const Vec3f& fallback) {
    if (v.squared() < 1.0e-8f) {
        return fallback;
    }
    Vec3f out = v;
    const f32 len = out.length();
    if (len > 1.0e-8f) {
        out /= len;
    }
    return out;
}

NebulaOrbitArm::ArmPlayerFrame playerFrameForArm(const Vec3f& up) {
    NebulaOrbitArm::ArmPlayerFrame frame{};
    frame.up = up;
    frame.tick = sCamTick;
    frame.contiguous_tick = sPlayerPosTick != 0xffffffffu && sCamTick - sPlayerPosTick == 1u;
    if (hasPlayer()) {
        MarioActor* const mario = MarioAccess::getPlayerActor();
        frame.pos = mario->mPosition;
        frame.center = mario->mCenterPos;
        mario->getUpVec(&frame.tall);
        frame.tall = armUnit(frame.tall, up);
        Vec3f drawn;
        mario->getFrontVec(&drawn);
        if (drawn.squared() > 1.0e-8f) {
            frame.leans = armUnit(drawn, frame.tall);
        } else {
            frame.leans = frame.tall;
        }
        if (sPlayerPosTick != 0xffffffffu) {
            frame.move = frame.pos - sPlayerPosPrev;
        }
        sPlayerPosPrev = frame.pos;
        sPlayerPosTick = sCamTick;
    } else {
        frame.pos = sCam.watch;
        frame.center = sCam.watch;
        frame.tall = up;
        frame.leans = up;
    }
    return frame;
}

f32 armPitch(const Vec3f& offset, const Vec3f& up) {
    const f32 span = offset.length();
    if (span < 0.0001f || up.squared() < 1.0e-8f) {
        return 0.0f;
    }
    const Vec3f up_n = armUnit(up, up);
    const f32 vertical = offset.dot(up_n);
    Vec3f flat = offset - up_n * vertical;
    f32 horiz = flat.length();
    if (horiz < 0.0001f) {
        horiz = 0.0001f;
    }
    return atan2f(vertical, horiz);
}

void applyPlayerBodyVisibility(bool hide_body) {
    if (!hasPlayer()) {
        return;
    }
    MarioActor* const mario = MarioAccess::getPlayerActor();
    if (hide_body) {
        mario->mModHidden |= kModHiddenBody;
    } else {
        mario->mModHidden &= static_cast< u8 >(~kModHiddenBody);
    }
}

NebulaOrbitArm::ArmCollideResult collideArm(const Vec3f& watch, const Vec3f& eye, const Vec3f& up, f32 fov, bool use_collision) {
    NebulaOrbitArm::ArmCollideResult passthrough{};
    passthrough.eye = eye;
    passthrough.near_z = NebulaOrbitArm::kNearPlane;
    const Vec3f delta = eye - watch;
    const f32 clear = delta.length();
    if (clear < 1.0e-6f) {
        return passthrough;
    }
    NebulaOrbitArm::ArmOptions options{};
    options.collision = use_collision;
    options.foresee = use_collision;
    options.stay_behind_thin = use_collision;
    NebulaOrbitArm::ArmMapQueries map{};
    if (hasStage()) {
        NebulaOrbitArm::armMapQueriesFromStage(&map);
    }
    Vec3f pivot = watch;
    const Vec3f arm_dir = armUnit(delta, delta);
    const f32 pitch = armPitch(delta, up);
    const NebulaOrbitArm::ArmCollideResult solved =
        NebulaOrbitArm::armCollide(sArm, map, playerFrameForArm(up), &pivot, arm_dir, pitch, clear, fov, options,
                                   NebulaOrbit::kCamStepDt);
    applyPlayerBodyVisibility(solved.hide_player_body);
    return solved;
}

void releaseView() {
    if (sHolding) {
        luma::draw::view::nativeClearMainEye();
        sHolding = false;
    }
    NebulaOrbitArm::armCollideReset(sArm);
}

void releaseCamera() {
    releaseView();
    sPlayerPosTick = 0xffffffffu;
    sResetting = false;
    sCam.ready = false;
    sBlend = viewBlendIdle();
    sLastDisplayedValid = false;
    sGravity = gravityTrackerStart();
    sGravityTick = 0xffffffffu;
    sSavedPlayCamValid = false;
    sLookTurn = LookTurnState{};
    sLookQuietSeconds = 10.0f;
    sZoomSeeded = false;
    sRecenter = recenterEaseIdle();
    sYield = YieldPersistence{};
    sFramedTookOver = false;
}

void applyBlendedView(const Pose& p, f32 fov, f32 near_z) {
    if ((p.at - p.eye).length() < 1.0f) {
        return;
    }
    const f32 use_fov = p.fov > 1.0f ? p.fov : fov;
    luma::draw::view::nativeSetMainEye(p.eye, p.at, p.up, use_fov, near_z);
    sHolding = true;
    sLastDisplayed = p;
    sLastFov = use_fov;
    sLastDisplayedValid = true;
}

void publishBridge(const Settings& settings, const galaxy::orbit_camera::OrbitHostFrame& host, CameraDirector* director,
                   bool game_view, bool input_active) {
    galaxy::orbit_camera::OrbitGameBridge bridge{};
    bridge.enabled = settings.enabled;
    bridge.input_active = input_active;
    bridge.look_on = orbitLookOn(settings.enabled, hasPlayer(), game_view, luma::draw::view::modHoldsMain());
    bridge.look_scale = settings.look_scale;
    bridge.game_view = game_view;
    bridge.menu_inject = game_view || !hasPlayer();
    bridge.holds_player = hasPlayer();
    if (!game_view && input_active) {
        bridge.play_aiming = sPlayAiming;
        bridge.play_bits = sPlayBits;
        bridge.pointer_x = sMode.pointer_x;
        bridge.pointer_y = sMode.pointer_y;
    } else if ((blueStarPullActive() || cannonView()) && host.window_focused && !host.host_menu_open) {
        // Host cursor confine reads game_view && play_aiming && !look_on (ABI frozen at 183).
        bridge.play_aiming = true;
    }
    bridge.menu_click_blocked = sMenuClick.blocked;
    const bool blue_star_pull = blueStarPullActive();
    const bool pointer_scene =
        cameraPointerMenu(host) || pointerSelectCamera(currentCameraType(director)) ||
        host.star_pointer_mode == StarPointerMode_BlueStar ||
        host.star_pointer_mode == StarPointerMode_BlueStarReady || blue_star_pull;
    bridge.game_menu_active = menuActive() || pointer_scene;
    galaxy::orbit_camera::publish_orbit_game_bridge(bridge);
}

void onCameraChange(CameraDirector* director, CameraPoseParam* pose) {
    if (!hasPlayer() || pose == nullptr) {
        return;
    }
    const Vec3f up = gravityUp();
    if (watchTeleported(sCam.watch, pose->mWatchPos)) {
        sCam.ready = false;
        sBlend = viewBlendIdle();
        sGravity = gravityTrackerStart();
        sGravityTick = 0xffffffffu;
        sFollow = followStateStart();
    }
    sCam = cameraChange(sCam, pose->mWatchPos, up);
    sResetting = false;
    (void)director;
}

void beginRecenter(MarioActor* mario, const Settings& settings) {
    Vec3f front{};
    if (mario != nullptr) {
        mario->getFrontVec(&front);
    }
    const Vec3f up = sCam.up;
    Vec3f heading = front;
    if (up.squared() > 1.0e-8f) {
        heading = heading - up * heading.dot(up);
    }
    if (heading.squared() < 1.0e-8f) {
        heading = sCam.dir;
    }
    heading.normalize();
    const f32 pitch = presetPitchDegrees(sZoomDistTo) * (kPi / 180.0f);
    if (settings.eased_recenter) {
        sRecenter = recenterEaseBegin(heading, pitch, kRecenterEaseSeconds);
        sResetting = false;
    } else {
        sRecenter = recenterEaseIdle();
        sResetting = true;
    }
}

f32 playerStickPower() {
    if (!hasPlayer()) {
        return 0.0f;
    }
    MarioActor* const mario = MarioAccess::getPlayerActor();
    if (mario == nullptr || mario->mMario == nullptr) {
        return 0.0f;
    }
    return mario->mMario->mStickPos.z;
}

void readControls(const Settings& settings, const galaxy::orbit_camera::OrbitGameLook& look,
                  const galaxy::orbit_camera::OrbitHostFrame& host, CameraDirector* director) {
    const bool mouse_right = (host.mouse_buttons & 2u) != 0u;
    const bool mouse_left = (host.mouse_buttons & 1u) != 0u;
    const bool mouse_middle = (host.mouse_buttons & 4u) != 0u;
    sPlayAiming = mouse_right;
    sPlayBits = mouse_left;
    const bool middle_pressed = mouse_middle && !sMouseMiddleWas;
    sMouseMiddleWas = mouse_middle;

    if (settings.zoom && !menuActive()) {
        const s32 wheel = NebulaHost::pointerWheel();
        if (wheel != 0) {
            sZoomDistTo = zoomWheelDistance(sZoomDistTo, static_cast< f32 >(wheel) / 120.0f);
            sZoomTau = 0.10f;
        }
    }

    // look.on is "look is holding", not "orbit view should show". Dropping the
    // native eye here camera-cuts interpolation and resets wall pull.
    const f32 raw_yaw = look.on ? look.yaw : 0.0f;
    const f32 raw_pitch = look.on ? look.pitch : 0.0f;
    const LookTurnDelta processed =
        processOrbitLookInput(look.device, raw_yaw, raw_pitch, settings.look_scale, kCamStepDt, &sLookTurn);
    const f32 look_yaw = processed.yaw;
    const f32 look_pitch = processed.pitch;
    sMode = modeStep(sMode, mouse_right, look_yaw, look_pitch, settings.pointer_gain);
    if (middle_pressed) {
        beginRecenter(MarioAccess::getPlayerActor(), settings);
    }
    const LookDelta turned = orbitLook(sMode, look_yaw, look_pitch);
    const bool idle = std::fabs(turned.yaw) < kLookIdle && std::fabs(turned.pitch) < kLookIdle;
    if (!idle) {
        sLookQuietSeconds = 0.0f;
    } else {
        sLookQuietSeconds = std::min(sLookQuietSeconds + kCamStepDt, 10.0f);
    }

    const Vec3f up = sCam.up;
    CameraPoseParam* const pose = currentPose(director);
    if (sRecenter.active) {
        const RecenterEaseStep stepped = recenterEaseStep(sRecenter, sCam.dir, up);
        sRecenter = stepped.ease;
        OrbitCam next = sCam;
        next.dir = stepped.dir;
        sCam = stabilizeCamBasis(next);
    } else if (sResetting && pose != nullptr) {
        Vec3f target = dirFromEye(pose->mWatchPos, pose->mPos).dir;
        if (MarioActor* const mario = MarioAccess::getPlayerActor(); mario != nullptr) {
            Vec3f front{};
            mario->getFrontVec(&front);
            if (up.squared() > 1.0e-8f) {
                front = front - up * front.dot(up);
            }
            if (front.squared() > 1.0e-8f) {
                front.normalize();
                target = dirFromHeadingPitch(front, up, presetPitchDegrees(sZoomDistTo) * (kPi / 180.0f));
            }
        }
        sCam = resetStepDir(sCam, target, kResetDirStep);
        if (resetDoneDir(sCam, target)) {
            sResetting = false;
        }
    } else if (sMode.mode == OrbitMode::Camera && !idle) {
        sCam = addLookDir(sCam, up, cameraYaw(turned.yaw, settings.invert_x), -turned.pitch, settings.invert_y);
    } else if (sMode.mode == OrbitMode::Camera && pose != nullptr) {
        sCam = applyRunPitchSettle(sCam, up, sLookQuietSeconds, playerStickPower(), kCamStepDt,
                                   settings.run_pitch_settle);
        const FollowContext ctx = buildFollowContext(settings, director);
        const bool allow_ease = !sResetting;
        sCam = followAssistStep(sCam, &sFollow, ctx, idle, allow_ease);
    }
}

Settings update(CameraDirector* director) {
    const Settings settings = loadSettings();
    const galaxy::orbit_camera::OrbitHostFrame host = galaxy::orbit_camera::orbit_host_frame();

    if (!settings.enabled || luma::draw::view::modHoldsMain() || !hasPlayer()) {
        releaseCamera();
        sWasGameView = false;
        publishBridge(settings, host, director, true, false);
        return settings;
    }

    const galaxy::orbit_camera::OrbitGameLook look_probe = galaxy::orbit_camera::orbit_game_look();
    const bool mouse_middle = (host.mouse_buttons & 4u) != 0u;
    const bool middle_pressed = mouse_middle && !sMouseMiddleWas;
    const f32 probe_yaw = look_probe.on ? look_probe.yaw : 0.0f;
    const f32 probe_pitch = look_probe.on ? look_probe.pitch : 0.0f;
    const bool wants_control = wantsCameraControl(middle_pressed, probe_yaw, probe_pitch, 0);
    if (wants_control) {
        sFramedTookOver = true;
    }
    const bool game_view = gameViewActive(host, director, settings, wants_control, sFramedTookOver);
    sGameViewThisTick = game_view;
    const bool input_active = !game_view;

    if (hasPlayer()) {
        MarioActor* const mario = MarioAccess::getPlayerActor();
        if (mario != nullptr) {
            const Vec3f pos = mario->mPosition;
            if (sLastPlayerPosValid) {
                sLastMove = pos - sLastPlayerPos;
            } else {
                sLastMove.zero();
            }
            sLastPlayerPos = pos;
            sLastPlayerPosValid = true;
        }
    }

    if (game_view) {
        const bool menu_now = pointerMenuContext(host);
        if (menu_now) {
            sMenuClick = menuClickStep(sMenuClick, true, (host.mouse_buttons & 1u) != 0u, !sMenuWas);
            sMenuWas = true;
        }
        if (!sWasGameView) {
            if (sCam.ready) {
                sSavedPlayCam = sCam;
                sSavedPlayCamValid = true;
            }
            if (!cutsToNativeInterpolator(host, director)) {
                beginGameViewBlend();
            } else {
                sBlend = viewBlendIdle();
            }
        }
        sWasGameView = true;
        publishBridge(settings, host, director, true, false);
        return settings;
    }

    if (sWasGameView) {
        sMenuWas = false;
        sMenuClick = menuClickStart();
        sMenuLeftWas = false;
        sFramedTookOver = false;
        if (CameraPoseParam* const pose = currentPose(director); pose != nullptr) {
            const Pose from = displayedOr(gameViewPose(pose));
            const bool same_area =
                sSavedPlayCamValid && !watchTeleported(sSavedPlayCam.watch, pose->mWatchPos);
            if (same_area) {
                sCam = sSavedPlayCam;
                sCam.ready = true;
            } else {
                const Vec3f up = gravityUp();
                const DirAndDist pair = dirFromEye(pose->mWatchPos, pose->mPos);
                sCam.dir = pair.dir;
                sCam.dist = pair.dist;
                sCam.up = up;
                sCam.watch = pose->mWatchPos;
                sCam.ready = true;
            }
            sBlend = viewBlendBegin(from);
        }
        sSavedPlayCamValid = false;
        sWasGameView = false;
    }

    const char* const camera_kind = currentCameraType(director);
    if (sLastCameraKind[0] != '\0' && std::strcmp(camera_kind, sLastCameraKind) != 0) {
        sFramedTookOver = false;
        if (CameraPoseParam* const pose = currentPose(director); pose != nullptr) {
            onCameraChange(director, pose);
        }
    }
    nebula_snprintf(sLastCameraKind, sizeof(sLastCameraKind), "%s", camera_kind);

    const galaxy::orbit_camera::OrbitGameLook look = galaxy::orbit_camera::orbit_game_look();
    readControls(settings, look, host, director);
    publishBridge(settings, host, director, false, input_active);
    return settings;
}

}  // namespace

namespace NebulaOrbitCamera {

void init() {
    sCam = camStart();
    sMode = modeStart();
    sBlend = viewBlendIdle();
    sGravity = gravityTrackerStart();
    sGravityTick = 0xffffffffu;
    sFollow = followStateStart();
    sLastCameraKind[0] = '\0';
    sZoomSeeded = false;
    sZoomDistTo = zoomPresetDistance(ZoomPreset::Normal);
    sRecenter = recenterEaseIdle();
    sYield = YieldPersistence{};
    sFramedTookOver = false;
    sGameViewThisTick = false;
}

bool enabled() {
    return loadSettings().enabled;
}

bool orbitViewActive() {
    return luma::draw::view::mainWatchPos() != nullptr || luma::draw::view::nativeHoldsMain();
}

void afterCalcPose(CameraDirector* director) {
    if (director == nullptr) {
        return;
    }
    sCamTick++;
    const Settings settings = update(director);
    if (!settings.enabled || luma::draw::view::modHoldsMain() || !hasPlayer()) {
        return;
    }

    CameraPoseParam* const pose = currentPose(director);
    if (pose == nullptr) {
        return;
    }

    f32 fov = pose->mFovy;
    if (fov < 2.0f || fov > 178.0f) {
        fov = 45.0f;
    }

    const galaxy::orbit_camera::OrbitHostFrame host = galaxy::orbit_camera::orbit_host_frame();
    const bool game_view = sGameViewThisTick;

    if (game_view) {
        const Pose target = gameViewPose(pose);
        const bool watch_teleport =
            sLastGameViewTargetValid && watchTeleported(sLastGameViewTarget.at, target.at);
        const bool demo_cut = MR::isDemoActive();
        const bool cut_native = cutsToNativeInterpolator(host, director);
        const bool vanilla_cut =
            vanillaCameraCut(sLastGameViewTarget, target, sLastMove, sLastGameViewTargetValid);
        if ((watch_teleport || demo_cut || cut_native || vanilla_cut) &&
            (sLastDisplayedValid || sBlend.active || sHolding)) {
            sBlend = viewBlendIdle();
            releaseView();
            sLastDisplayedValid = false;
        } else if (!cut_native && !vanilla_cut && !sBlend.active && sLastDisplayedValid) {
            const f32 target_jump =
                sLastGameViewTargetValid ? (target.eye - sLastGameViewTarget.eye).length() : 0.0f;
            if (target_jump > 80.0f) {
                beginGameViewBlend();
            }
        }
        sLastGameViewTarget = target;
        sLastGameViewTargetValid = true;

        if (sBlend.active) {
            const ViewBlendStep stepped = viewBlendStep(sBlend, target);
            sBlend = stepped.blend;
            applyBlendedView(stepped.pose, fov, 0.0f);
            return;
        }
        releaseView();
        sLastDisplayed = target;
        sLastFov = target.fov > 1.0f ? target.fov : fov;
        sLastDisplayedValid = (target.at - target.eye).length() >= 1.0f;
        return;
    }
    sLastGameViewTargetValid = false;

    if (sCam.ready && watchTeleported(sCam.watch, pose->mWatchPos)) {
        // Warp/respawn: snap tracker and camera together. Resetting only the
        // tracker left sCam.up on the old planet while gravity jumped.
        sCam.ready = false;
        sBlend = viewBlendIdle();
        sGravity = gravityTrackerStart();
        sGravityTick = 0xffffffffu;
    }
    const Vec3f gravity_target = gravityUp();
    seedZoomFromSettings(settings, sCam, sCam.ready);
    if (!sCam.ready) {
        const DirAndDist pair = dirFromEye(pose->mWatchPos, pose->mPos);
        sCam.dir = pair.dir;
        sCam.dist = settings.zoom ? sZoomDistTo : pair.dist;
        sCam.up = gravity_target;
        sCam.watch = pose->mWatchPos;
    }
    sCam = smoothCamUp(sCam, gravity_target, sCam.dir, &sGravity);
    const Vec3f up = sCam.up;
    sCam = updateFreeCam(sCam, pose->mWatchPos, pose->mPos, up, settings.zoom);
    if (settings.zoom) {
        sCam.dist = smoothZoomDistance(sCam.dist, sZoomDistTo, sZoomTau);
        sZoomTau = sZoomTau + (0.10f - sZoomTau) * (1.0f - std::exp(-kCamStepDt / 0.8f));
    }
    Pose orbit_pose = poseFromOrbitCam(sCam);
    if (settings.zoom && settings.zoom_fov) {
        orbit_pose.fov = kBaseFov + presetFovDelta(sCam.dist);
    } else {
        orbit_pose.fov = fov;
    }
    fov = orbit_pose.fov > 1.0f ? orbit_pose.fov : fov;

    if (sBlend.active) {
        const NebulaOrbitArm::ArmCollideResult arm =
            collideArm(sCam.watch, orbit_pose.eye, up, fov, settings.collision);
        Pose shown = orbit_pose;
        shown.eye = arm.eye;
        const ViewBlendStep stepped = viewBlendStep(sBlend, shown);
        sBlend = stepped.blend;
        applyBlendedView(stepped.pose, fov, settings.collision ? arm.near_z : 0.0f);
        return;
    }

    const NebulaOrbitArm::ArmCollideResult arm =
        collideArm(sCam.watch, orbit_pose.eye, up, fov, settings.collision);
    const Vec3f eye = arm.eye;
    Vec3f pic = orbit_pose.up;
    if ((sCam.watch - eye).length() < 1.0f) {
        return;
    }
    const Vec3f look = sCam.watch - eye;
    const Vec3f prev_pic = sLastDisplayedValid ? sLastDisplayed.up : sCam.pic_up;
    pic = displayPictureUp(look, pic, prev_pic, sCam.right);
    orbit_pose.eye = eye;
    luma::draw::view::nativeSetMainEye(eye, sCam.watch, pic, fov, settings.collision ? arm.near_z : 0.0f);
    sHolding = true;
    sCam.ready = true;
    sLastDisplayed = Pose{eye, sCam.watch, pic, fov};
    sLastFov = fov;
    sLastDisplayedValid = true;
}

}  // namespace NebulaOrbitCamera