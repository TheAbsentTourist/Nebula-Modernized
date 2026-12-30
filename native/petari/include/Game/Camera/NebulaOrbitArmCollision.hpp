// SPDX-License-Identifier: GPL-3.0-or-later
// Predictive spring-arm camera collision, ported from keepvaibin/NebulaFreeCam collide.c (GPL-3.0).

#pragma once

#include <nebula_geometry.hpp>

namespace NebulaOrbitArm {

constexpr f32 kEase = 48.0f;
constexpr f32 kHard = 20.0f;
constexpr f32 kNearLeast = 10.1f;
constexpr f32 kGlideLeast = 220.0f;
constexpr f32 kThin = 130.0f;
constexpr f32 kNoLimit = 1.0e9f;
constexpr f32 kNearPlane = 100.0f;
constexpr f32 kBodyClear = 86.0f;

constexpr f32 kInSpring = 22.0f;
constexpr f32 kOutSpring = 5.0f;
constexpr f32 kHoldSeconds = 0.35f;
constexpr f32 kThinPassSeconds = 0.22f;
constexpr f32 kSteep = 0.3f;

struct Solid {
    Vec3f pos{};
    Vec3f normal{};
    f32 t = 0.0f;
};

struct Touch {
    Vec3f normal{};
    f32 clear = 0.0f;
};

struct ArmPlayerFrame {
    Vec3f pos{};
    Vec3f center{};
    Vec3f up{};
    Vec3f tall{};
    Vec3f leans{};
    Vec3f move{};
    u32 tick = 0;
    bool contiguous_tick = false;
};

struct ArmOptions {
    bool collision = true;
    bool foresee = true;
    bool stay_behind_thin = true;
};

struct ArmState {
    f32 limit = kNoLimit;
    f32 limit_wait = 0.0f;
    f32 thin_wait = 0.0f;
    f32 pivot_reach = 1.0f;
    s32 past_place = 0;
    f32 raised = 0.0f;
    f32 raise_rate = 0.0f;
    f32 arm_rate = 0.0f;
    f32 arm_haste = 0.0f;
    f32 ahead_room = kNoLimit;
    f32 shown_arm = 0.0f;
    f32 near_z = kNearPlane;
    Vec3f push{};
    Vec3f last_eye{};
    u32 last_eye_tick = 0;
    bool player_hidden = false;
    f32 body_clear_hold = 0.0f;
};

struct ArmCollideResult {
    Vec3f eye{};
    f32 near_z = kNearPlane;
    bool hide_player_body = false;
};

// Map collision callbacks (wired to Collision::checkStrikeLineToMap / checkStrikeBallToMap in the game DLL).
struct ArmMapQueries {
    void* ctx = nullptr;
    s32 (*collect_along)(const Vec3f& from, const Vec3f& dir_unit, f32 len, Solid* out, s32 out_cap, void* ctx) = nullptr;
    s32 (*collect_touches)(const Vec3f& at, f32 radius, Touch* out, s32 out_cap, void* ctx) = nullptr;
    bool (*segment_hit)(const Vec3f& from, const Vec3f& to, Solid* out, void* ctx) = nullptr;
};

ArmState armStateStart();
void armCollideReset(ArmState& state);

// Critically damped spring step (NebulaFreeCam collide.c `spring`; exposed for unit tests).
f32 critSpring(f32 at, f32 to, f32* rate, f32 omega, f32 dt);

f32 gapFor(f32 into_wall);
f32 beforeSolid(const Solid& hit, const Vec3f& dir_unit);

f32 bodyGapAt(const ArmPlayerFrame& player, const Vec3f& at);

// One frame of spring-arm resolution. `arm_dir` is unit pivot→desired-eye; `dist` is full arm length.
ArmCollideResult armCollide(ArmState& state, const ArmMapQueries& map, const ArmPlayerFrame& player, Vec3f* pivot,
                            const Vec3f& arm_dir_unit, f32 pitch, f32 dist, f32 fov_y, const ArmOptions& options,
                            f32 dt);

void armMapQueriesFromStage(ArmMapQueries* out);

}  // namespace NebulaOrbitArm