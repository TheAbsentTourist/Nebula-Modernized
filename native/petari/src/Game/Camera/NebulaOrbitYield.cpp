// SPDX-License-Identifier: GPL-3.0-only
// Game-camera yield, cuts and fixed takeover adapted from keepvaibin/NebulaFreeCam (GPL-3.0), yield.c / camera.c.

#include "Game/Camera/NebulaOrbitYield.hpp"

#include <cstring>

namespace NebulaOrbit {

namespace {

Vec3f unitOr(const Vec3f& v, const Vec3f& fallback) {
    if (finiteVec(v) && v.squared() > 1.0e-8f) {
        Vec3f out = v;
        out.normalize();
        return out;
    }
    return fallback;
}

constexpr u32 kFlatPersistAir = 180u;
constexpr u32 kFixedPersistAir = 60u;
constexpr u32 kFixedTakeoverHold = 300u;

struct OpenView {
    const char* zone;
    u32 view;
};

// Open zones where fixed cameras may be taken over once the player looks around (yield.c).
constexpr OpenView kOpenViews[] = {
    {"AstroGalaxy", 0x9u},           {"AstroGalaxy", 0x13u},         {"AstroGalaxy", 0x14u},
    {"AstroGalaxy", 0x1Au},          {"BlueStarZone", 0x1u},         {"CannonGCaptureZone", 0x2u},
    {"CoCoTwinZone", 0x25Au},        {"CocoPoihanaZone", 0x25Au},    {"CocoPoihanaZone", 0x262u},
    {"ColdTwinFallZone", 0xAu},      {"DesertDiskZone", 0xBu},       {"DesertDiskZone", 0x15u},
    {"DesertDiskZone", 0x1Fu},       {"DiskGardenZone", 0x28u},     {"DiskGardenZone", 0x2Du},
    {"DiskGardenZone", 0x30u},       {"DiskGardenZone", 0x3Cu},     {"ElectricUfoLevel2Zone", 0x66u},
    {"ElectricUfoLevel2Zone", 0x67u}, {"ElectricUfoZone", 0x66u},  {"ElectricUfoZone", 0x67u},
    {"FlowerPlanetZone", 0x2u},      {"FlowerPlanetZone", 0x14u},   {"ForestHomeZone", 0x29u},
    {"FortressJumpBeamerZone", 0xAu}, {"GCaptureTutorialZone", 0x1u}, {"GCaptureTutorialZone", 0x3u},
    {"GCaptureTutorialZone", 0x35u}, {"GCaptureTutorialZone", 0x3Au}, {"GCaptureTutorialZone", 0x7D2u},
    {"HellGcapZone", 0x385u},        {"HellHomeZone", 0x6u},        {"HellProminenceGalaxy", 0x2BCu},
    {"MechanicKoopaZone", 0xBu},     {"MechanicKoopaZone", 0xCu},   {"OceanRingZone", 0x77u},
    {"OtaKingStageZone", 0x25Au},    {"PeachCastleFinalGalaxy", 0x8u}, {"PeachCastleFinalGalaxy", 0xCu},
    {"PeachCastleGardenGalaxy", 0x8u}, {"PeachCastleGardenGalaxy", 0xCu}, {"QuestionBoxZone", 0x10u},
    {"QuestionBoxZone", 0x11u},      {"QuestionBoxZone", 0x12u},    {"ReverseForestHomeZone", 0x22u},
    {"ReverseForestHomeZone", 0xD6u}, {"ReverseForestHomeZone", 0xE1u}, {"ReverseForestHomeZone", 0xFAu},
    {"ReverseForestHomeZone", 0xFBu}, {"SandChangeSizeZone", 0x0u}, {"SoramameZone", 0x67u},
    {"SoramameZone", 0x73u},         {"TamakoroExAZone", 0x68u},    {"TamakoroExAZone", 0x6Au},
    {"TamakoroExAZone", 0x73u},      {"UfoBegomanChainedPlanetZone", 0x32Cu},
    {"UfoBegomanChainedPlanetZone", 0x334u},
};

bool sameText(const char* a, const char* b) {
    if (a == nullptr || b == nullptr) {
        return a == b;
    }
    while (*a != '\0' && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
}

bool parseChunkView(const char* name, u32* out_view) {
    if (name == nullptr || name[0] != 'c' || name[1] != ':') {
        return false;
    }
    u32 view = 0;
    for (const char* s = name + 2; *s != '\0'; s++) {
        u32 digit = 0;
        if (*s >= '0' && *s <= '9') {
            digit = static_cast< u32 >(*s - '0');
        } else if (*s >= 'a' && *s <= 'f') {
            digit = static_cast< u32 >(*s - 'a' + 10);
        } else if (*s >= 'A' && *s <= 'F') {
            digit = static_cast< u32 >(*s - 'A' + 10);
        } else {
            return false;
        }
        view = view * 16u + digit;
    }
    *out_view = view;
    return true;
}

}  // namespace

YieldPlace yieldPlaceForCameraKind(const char* kind) {
    if (kind == nullptr || kind[0] == '\0') {
        return YieldPlace::None;
    }
    if (std::strcmp(kind, "CAM_TYPE_2D_SLIDE") == 0 || std::strcmp(kind, "CAM_TYPE_FRONT_AND_BACK") == 0 ||
        std::strcmp(kind, "CAM_TYPE_TWISTED_PASSAGE") == 0 || std::strcmp(kind, "CAM_TYPE_TRUNDLE") == 0) {
        return YieldPlace::Flat;
    }
    if (std::strcmp(kind, "CAM_TYPE_ANIM") == 0 || std::strcmp(kind, "CAM_TYPE_TALK") == 0 ||
        std::strcmp(kind, "CAM_TYPE_DEAD") == 0 || std::strcmp(kind, "CAM_TYPE_BLACK_HOLE") == 0 ||
        std::strcmp(kind, "CAM_TYPE_SPIRAL_DEMO") == 0 || std::strcmp(kind, "CAM_TYPE_RAIL_DEMO") == 0 ||
        std::strcmp(kind, "CAM_TYPE_SUBJECTIVE") == 0) {
        return YieldPlace::Framed;
    }
    if (std::strcmp(kind, "CAM_TYPE_DPD") == 0 || std::strcmp(kind, "CAM_TYPE_POINT_FIX") == 0 ||
        std::strcmp(kind, "CAM_TYPE_EYEPOS_FIX") == 0 || std::strcmp(kind, "CAM_TYPE_EYEPOS_FIX_THERE") == 0 ||
        std::strcmp(kind, "CAM_TYPE_CHARMED_FIX") == 0) {
        return YieldPlace::Fixed;
    }
    return YieldPlace::None;
}

bool peekGameCamera(YieldPlace place) {
    return place == YieldPlace::Flat || place == YieldPlace::Framed || place == YieldPlace::Fixed ||
           place == YieldPlace::Zoomed;
}

bool vanillaCameraCut(const Pose& prev, const Pose& next, const Vec3f& move, bool had_prev) {
    if (!had_prev) {
        return true;
    }
    const Vec3f look = unitOr(next.at - next.eye, Vec3f(0.0f, 0.0f, -1.0f));
    const Vec3f look_before = unitOr(prev.at - prev.eye, look);
    const f32 move_len = move.length();
    const f32 eye_jump = (next.eye - prev.eye).length();
    if (eye_jump > 600.0f + 4.0f * move_len) {
        return true;
    }
  return look.dot(look_before) < 0.85f;
}

bool openFixedCamera(const char* zone_name, const char* chunk_name) {
    u32 view = 0;
    if (!parseChunkView(chunk_name, &view) || zone_name == nullptr) {
        return false;
    }
    for (const OpenView& entry : kOpenViews) {
        if (entry.view == view && sameText(zone_name, entry.zone)) {
            return true;
        }
    }
    return false;
}

YieldPlace yieldPlaceWithPersistence(YieldPersistence* state, const YieldQuery& query) {
    if (state == nullptr) {
        return YieldPlace::None;
    }
    YieldPlace place = query.place;
    if (query.zoomed_in) {
        place = YieldPlace::Zoomed;
    }
    if (place == YieldPlace::Flat) {
        state->flat_air = 0;
    } else if (state->last == YieldPlace::Flat && !query.on_ground && state->flat_air < kFlatPersistAir) {
        state->flat_air++;
        place = YieldPlace::Flat;
    }
    if (place == YieldPlace::Fixed) {
        state->fixed_air = 0;
        if (query.fixed_takeover && openFixedCamera(query.zone_name, query.chunk_name)) {
            state->fixed_open = true;
        } else if (place == YieldPlace::Fixed) {
            state->fixed_open = openFixedCamera(query.zone_name, query.chunk_name);
        }
    } else if (state->last == YieldPlace::Fixed && !query.on_ground && state->fixed_air < kFixedPersistAir) {
        state->fixed_air++;
        place = YieldPlace::Fixed;
    }

    if (place != YieldPlace::Fixed || !query.fixed_takeover) {
        if (state->fixed_taken && ++state->fixed_hold > kFixedTakeoverHold) {
            state->fixed_taken = false;
        }
    } else if (state->fixed_open) {
        state->fixed_hold = 0;
        if (!state->fixed_taken && (query.wants_control || query.player_looked)) {
            state->fixed_taken = true;
        }
        if (state->fixed_taken) {
            place = YieldPlace::None;
        }
    }
    state->last = place;
    return place;
}

bool orbitPeekGameView(const YieldPersistence& state, YieldPlace place, bool fixed_takeover) {
    if (!peekGameCamera(place)) {
        return false;
    }
    if (place == YieldPlace::Fixed && fixed_takeover && state.fixed_taken) {
        return false;
    }
    return true;
}

}  // namespace NebulaOrbit