// SPDX-License-Identifier: GPL-3.0-only
#include "Game/System/NebulaPreviewPose.hpp"

#include "Game/Player/MarioAccess.hpp"
#include "Game/Scene/SceneObjHolder.hpp"
#include "Game/System/NebulaHost.hpp"
#include "Game/Util/CameraUtil.hpp"
#include "Game/Util/PlayerUtil.hpp"

#include <nebula_game_api.h>

#include <cstring>

namespace NebulaPreviewPose {
namespace {

constexpr const char* kCameraEvent = "NebulaPreview";

bool g_preview_camera_started = false;

bool player_ready() {
    return MarioAccess::getPlayerActor() != nullptr;
}

bool camera_ready() {
    return MR::isExistSceneObj(SceneObj_CameraContext);
}

void release_camera() {
    if (!g_preview_camera_started) {
        return;
    }
    g_preview_camera_started = false;
    if (MR::isGlobalEventCameraActive(kCameraEvent)) {
        MR::endGlobalEventCamera(kCameraEvent, -1, true);
    }
    MR::resetCameraMan();
    if (player_ready()) {
        MR::setGameCameraTargetToPlayer();
    }
}

void apply_pose(const NebulaPreviewScenePose& pose) {
    if (!player_ready()) {
        return;
    }
    if ((pose.flags & NEBULA_PREVIEW_POSE_APPLY_MARIO) != 0u) {
        const Vec3f pos(pose.mario_x, pose.mario_y, pose.mario_z);
        MR::setPlayerPosAndWait(pos);
        if (Vec3f* const velocity = MR::getPlayerVelocity(); velocity != nullptr) {
            *velocity = Vec3f(0.0f, 0.0f, 0.0f);
        }
        if (Vec3f* const last = MR::getPlayerLastMove(); last != nullptr) {
            *last = Vec3f(0.0f, 0.0f, 0.0f);
        }
        const Vec3f front(pose.mario_front_x, pose.mario_front_y, pose.mario_front_z);
        MR::setPlayerFrontVec(front, 0);
        MR::setPlayerStateWait();
    }
    if ((pose.flags & NEBULA_PREVIEW_POSE_APPLY_CAMERA) != 0u) {
        MR::resetCameraMan();
        MR::setGameCameraTargetToPlayer();
        if ((pose.flags & NEBULA_PREVIEW_POSE_HAS_ORBIT) != 0u) {
            if (const NebulaHostServices* const host = nebula_host(); host != nullptr && host->orbit_publish_game_look != nullptr) {
                NebulaOrbitGameLook look{};
                look.on = 1u;
                look.yaw = pose.orbit_yaw;
                look.pitch = pose.orbit_pitch;
                host->orbit_publish_game_look(host->user, &look);
            }
        }
        MR::declareEventCameraProgrammable(kCameraEvent);
        const Vec3f eye(pose.cam_eye_x, pose.cam_eye_y, pose.cam_eye_z);
        const Vec3f forward(pose.cam_forward_x, pose.cam_forward_y, pose.cam_forward_z);
        const Vec3f watch = eye + forward;
        MR::setProgrammableCameraParam(kCameraEvent, watch, eye, Vec3f(pose.cam_up_x, pose.cam_up_y, pose.cam_up_z), false);
        if (!MR::isGlobalEventCameraActive(kCameraEvent)) {
            MR::startGlobalEventCameraNoTarget(kCameraEvent, -1);
        }
        if (MR::isGlobalEventCameraActive(kCameraEvent)) {
            g_preview_camera_started = true;
        }
    }
}

void read_pose(NebulaPreviewScenePose& pose) {
    std::memset(&pose, 0, sizeof(pose));
    if (!player_ready() || !camera_ready()) {
        return;
    }
    if (Vec3f* const pos = MR::getPlayerPos(); pos != nullptr) {
        pose.mario_x = pos->x;
        pose.mario_y = pos->y;
        pose.mario_z = pos->z;
    }
    Vec3f front(0.0f, 0.0f, 1.0f);
    MR::getPlayerFrontVec(&front);
    pose.mario_front_x = front.x;
    pose.mario_front_y = front.y;
    pose.mario_front_z = front.z;
    const Vec3f eye = MR::getCamPos();
    pose.cam_eye_x = eye.x;
    pose.cam_eye_y = eye.y;
    pose.cam_eye_z = eye.z;
    const Vec3f fwd = MR::getCamZdir();
    pose.cam_forward_x = fwd.x;
    pose.cam_forward_y = fwd.y;
    pose.cam_forward_z = fwd.z;
    const Vec3f up = MR::getCamYdir();
    pose.cam_up_x = up.x;
    pose.cam_up_y = up.y;
    pose.cam_up_z = up.z;
    if (const NebulaHostServices* const host = nebula_host(); host != nullptr && host->orbit_game_look != nullptr) {
        NebulaOrbitGameLook look{};
        host->orbit_game_look(host->user, &look);
        if (look.on != 0u || look.yaw != 0.0f || look.pitch != 0.0f) {
            pose.flags |= NEBULA_PREVIEW_POSE_HAS_ORBIT;
            pose.orbit_yaw = look.yaw;
            pose.orbit_pitch = look.pitch;
        }
    }
}

}  // namespace

void update() {
    const NebulaHostServices* const host = nebula_host();
    if (host == nullptr || host->preview_scene_pose_poll == nullptr) {
        return;
    }
    NebulaPreviewScenePose pose{};
    const int step = host->preview_scene_pose_poll(host->user, &pose);
    if (step == NEBULA_PREVIEW_STEP_RELEASE) {
        release_camera();
    } else if (step == NEBULA_PREVIEW_STEP_APPLY) {
        apply_pose(pose);
    } else if (step == NEBULA_PREVIEW_STEP_READ) {
        read_pose(pose);
        if (host->preview_scene_pose_read_done != nullptr) {
            host->preview_scene_pose_read_done(host->user, &pose);
        }
    }
}

}  // namespace NebulaPreviewPose