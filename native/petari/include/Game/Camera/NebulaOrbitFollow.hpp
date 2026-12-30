// SPDX-FileCopyrightText: 2026 keepvaibin
// SPDX-License-Identifier: GPL-3.0-only
// Follow-assist and chase camera behavior ported from keepvaibin/NebulaFreeCam (GPL-3.0, nebula-free-cam/source/camera.c).

#pragma once

#include "Game/Camera/NebulaOrbitMath.hpp"

#include <cstring>

namespace NebulaOrbit {

enum class FollowAssist : u8 { Off = 0, Subtle = 1, Classic = 2 };

inline bool cameraChaseKind(const char* kind) {
    if (kind == nullptr || kind[0] == '\0') {
        return false;
    }
    return std::strcmp(kind, "CAM_TYPE_SLIDER") == 0 || std::strcmp(kind, "CAM_TYPE_RACE_FOLLOW") == 0;
}

struct FollowState {
    f32 quiet_time = 0.0f;
    f32 follow_ease = 0.0f;
    Vec3f last_pos{};
    bool have_last_pos = false;
};

struct FollowContext {
    FollowAssist assist = FollowAssist::Classic;
    bool chase_mode = true;
    bool chase_scene = false;
    bool swim = false;
    bool fly = false;
    bool ground = true;
    bool captured = false;
    bool stick_active = false;
    f32 flat_speed = 0.0f;
    Vec3f move{};
    Vec3f front{};
    Vec3f up{};
};

FollowState followStateStart();
OrbitCam followAssistStep(const OrbitCam& cam, FollowState* state, const FollowContext& ctx, bool look_idle, bool allow_ease);

}  // namespace NebulaOrbit