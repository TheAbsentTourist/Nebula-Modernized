// SPDX-License-Identifier: GPL-3.0-or-later
// Map collision queries for NebulaOrbitArmCollision (NebulaFreeCam collide.c strike_line / strike_ball mapping).

#include "Game/Camera/NebulaOrbitArmCollision.hpp"

#include "Game/Map/HitInfo.hpp"
#include "Game/Util/CameraUtil.hpp"
#include "Game/Util/MapUtil.hpp"

namespace NebulaOrbitArm {
namespace {

Vec3f faceNormal(const HitInfo* info) {
    if (info == nullptr) {
        return Vec3f{};
    }
    if (const Vec3f* const face = info->mParentTriangle.getFaceNormal(); face != nullptr && face->squared() > 1.0e-8f) {
        Vec3f n = *face;
        const f32 len = n.length();
        if (len > 1.0e-8f) {
            n /= len;
        }
        return n;
    }
    return Vec3f{};
}

bool cameraThrough(const HitInfo* info) {
    return info != nullptr && MR::isCameraCodeThrough(&info->mParentTriangle);
}

constexpr s32 kSolidCap = 12;

s32 insertSolid(Solid* out, s32 found, const Solid& hit) {
    s32 k = 0;
    while (k < found && out[k].t < hit.t - 0.1f) {
        k++;
    }
    if (k == kSolidCap || (k < found && out[k].t < hit.t + 0.1f && out[k].normal.dot(hit.normal) > 0.95f)) {
        return found;
    }
    if (found < kSolidCap) {
        found++;
    }
    for (s32 j = found - 1; j > k; j--) {
        out[j] = out[j - 1];
    }
    out[k] = hit;
    return found;
}

s32 collectAlongImpl(const Vec3f& from, const Vec3f& dir_unit, f32 len, Solid* out, s32 out_cap, void*) {
    if (out_cap <= 0 || len < 1.0f) {
        return 0;
    }
    const Vec3f way = dir_unit * len;
    const s32 count = Collision::checkStrikeLineToMap(from, way, 0, nullptr, nullptr);
    s32 found = 0;
    for (s32 i = 0; i < count && i < 128; i++) {
        const HitInfo* const info = Collision::getStrikeInfoMap(static_cast< u32 >(i));
        if (info == nullptr || cameraThrough(info)) {
            continue;
        }
        Solid hit{};
        hit.pos = info->mHitPos;
        hit.t = dir_unit.dot(hit.pos - from);
        if (hit.t < 0.0f) {
            hit.t = 0.0f;
        }
        if (hit.t > len) {
            hit.t = len;
        }
        hit.normal = faceNormal(info);
        found = insertSolid(out, found, hit);
        if (found >= out_cap) {
            break;
        }
    }
    return found;
}

s32 collectTouchesImpl(const Vec3f& at, f32 radius, Touch* out, s32 out_cap, void*) {
    if (out_cap <= 0 || radius < 0.01f) {
        return 0;
    }
    const s32 count = Collision::checkStrikeBallToMap(at, radius, nullptr, nullptr);
    s32 found = 0;
    for (s32 i = 0; i < count && i < 64 && found < out_cap; i++) {
        const HitInfo* const info = Collision::getStrikeInfoMap(static_cast< u32 >(i));
        if (info == nullptr || cameraThrough(info)) {
            continue;
        }
        const Vec3f move = info->mNormalMove;
        const f32 move_len = move.length();
        if (move_len < 0.01f || move_len > 4.0f * radius) {
            continue;
        }
        out[found].normal = move * (1.0f / move_len);
        out[found].clear = radius - move_len;
        found++;
    }
    return found;
}

bool segmentHitImpl(const Vec3f& from, const Vec3f& to, Solid* out, void* ctx) {
    const Vec3f way = to - from;
    const f32 len = way.length();
    if (len < 1.0f) {
        return false;
    }
    Solid all[kSolidCap];
    const s32 n = collectAlongImpl(from, way * (1.0f / len), len, all, kSolidCap, ctx);
    if (n <= 0) {
        return false;
    }
    *out = all[0];
    out->t /= len;
    return true;
}

}  // namespace

void armMapQueriesFromStage(ArmMapQueries* out) {
    if (out == nullptr) {
        return;
    }
    out->ctx = nullptr;
    out->collect_along = collectAlongImpl;
    out->collect_touches = collectTouchesImpl;
    out->segment_hit = segmentHitImpl;
}

}  // namespace NebulaOrbitArm