#pragma once

// Camera mode orbits (galaxy-orbit-camera/source/modes.lum). Pointer mode moves the stored pointer from look deltas.
// Switching modes keeps the stored pointer, so the cursor does not jump. Header only, no game dependencies.

#include <nebula_geometry.hpp>

namespace NebulaOrbit {

enum class OrbitMode { Camera, Pointer };

struct ModeState {
    OrbitMode mode = OrbitMode::Camera;
    f32 pointer_x = 0.0f;
    f32 pointer_y = 0.0f;
};

inline ModeState modeStart() {
    return ModeState{};
}

inline ModeState modeStep(const ModeState& now, bool pointer_held, f32 look_yaw, f32 look_pitch, f32 pointer_gain) {
    ModeState next = now;
    if (pointer_held) {
        next.mode = OrbitMode::Pointer;
        next.pointer_x = FloatUtil::clamp(now.pointer_x + look_yaw * pointer_gain, -1.0f, 1.0f);
        // Look pitch is up-positive. Pointer y is down-positive.
        next.pointer_y = FloatUtil::clamp(now.pointer_y - look_pitch * pointer_gain, -1.0f, 1.0f);
    } else {
        next.mode = OrbitMode::Camera;
    }
    return next;
}

// Matches galaxy/input/pointer_control.cpp play_context_from_star_pointer_mode (menu screens).
inline bool pointerMenuMode(s32 mode) {
    if (mode < 0) {
        return false;
    }
    const u32 m = static_cast< u32 >(mode);
    if (m <= 9) {
        return true;
    }
    if (m == 16 || m == 17) {
        return true;
    }
    return false;
}

struct LookDelta {
    f32 yaw = 0.0f;
    f32 pitch = 0.0f;
};
inline LookDelta orbitLook(const ModeState& now, f32 look_yaw, f32 look_pitch) {
    if (now.mode == OrbitMode::Pointer) {
        return LookDelta{};
    }
    return LookDelta{look_yaw, look_pitch};
}

// A left click already held when a menu opens does not count as a select until it is released.
struct MenuClick {
    bool blocked = false;
};

inline MenuClick menuClickStart() {
    return MenuClick{};
}

inline MenuClick menuClickStep(const MenuClick& now, bool in_menu, bool left_down, bool entered) {
    MenuClick next = now;
    if (!in_menu) {
        next.blocked = false;
        return next;
    }
    if (entered && left_down) {
        next.blocked = true;
    }
    if (!left_down) {
        next.blocked = false;
    }
    return next;
}

inline bool menuSelect(const MenuClick& now, bool in_menu, bool left_down) {
    return in_menu && left_down && !now.blocked;
}

inline bool menuSelectPressed(const MenuClick& now, bool in_menu, bool left_pressed) {
    return in_menu && left_pressed && !now.blocked;
}

}  // namespace NebulaOrbit