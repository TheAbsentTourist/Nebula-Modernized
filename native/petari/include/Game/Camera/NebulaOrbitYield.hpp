// SPDX-License-Identifier: GPL-3.0-only
// Game-camera yield, cuts and fixed takeover adapted from keepvaibin/NebulaFreeCam (GPL-3.0), yield.c / camera.c.

#pragma once

#include "Game/Camera/NebulaOrbitMath.hpp"

namespace NebulaOrbit {

enum class YieldPlace : u8 {
    None = 0,
    Flat,
    Framed,
    Fixed,
    Zoomed,
};

YieldPlace yieldPlaceForCameraKind(const char* kind);
bool peekGameCamera(YieldPlace place);
bool vanillaCameraCut(const Pose& prev, const Pose& next, const Vec3f& move, bool had_prev);

struct YieldPersistence {
    YieldPlace last = YieldPlace::None;
    u32 flat_air = 0;
    u32 fixed_air = 0;
    bool fixed_taken = false;
    bool fixed_open = false;
    u32 fixed_hold = 0;
};

struct YieldQuery {
    YieldPlace place = YieldPlace::None;
    bool zoomed_in = false;
    bool on_ground = true;
    bool player_looked = false;
    bool wants_control = false;
    bool fixed_takeover = false;
    const char* zone_name = nullptr;
    const char* chunk_name = nullptr;
};

bool openFixedCamera(const char* zone_name, const char* chunk_name);
YieldPlace yieldPlaceWithPersistence(YieldPersistence* state, const YieldQuery& query);
bool orbitPeekGameView(const YieldPersistence& state, YieldPlace place, bool fixed_takeover);

}  // namespace NebulaOrbit