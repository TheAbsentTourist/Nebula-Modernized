#pragma once

// Which camera types keep a locked angle (galaxy-orbit-camera/source/cameras.lum). Auto-follow cameras hold the
// player's orbit. angleLocked is idle drift only: it must not drop orbit view or mouse look.
// Header only, no game dependencies.

#include <cstring>

namespace NebulaOrbit {

inline bool angleLocked(const char* kind, bool round_left, bool round_right) {
    if (kind == nullptr || kind[0] == '\0') {
        return false;
    }
    if (std::strcmp(kind, "CAM_TYPE_POINT_FIX") == 0 || std::strcmp(kind, "CAM_TYPE_EYEPOS_FIX") == 0 ||
        std::strcmp(kind, "CAM_TYPE_EYEPOS_FIX_THERE") == 0) {
        return true;
    }
    if (std::strcmp(kind, "CAM_TYPE_CHARMED_FIX") == 0 || std::strcmp(kind, "CAM_TYPE_2D_SLIDE") == 0 ||
        std::strcmp(kind, "CAM_TYPE_OBJ_PARALLEL") == 0) {
        return true;
    }
    if (std::strcmp(kind, "CAM_TYPE_MTXREG_PARALLEL") == 0 || std::strcmp(kind, "CAM_TYPE_FRONT_AND_BACK") == 0 ||
        std::strcmp(kind, "CAM_TYPE_RAIL_WATCH") == 0) {
        return true;
    }
    if (std::strcmp(kind, "CAM_TYPE_RAIL_DEMO") == 0 || std::strcmp(kind, "CAM_TYPE_ANIM") == 0 ||
        std::strcmp(kind, "CAM_TYPE_SPIRAL_DEMO") == 0) {
        return true;
    }
    if (std::strcmp(kind, "CAM_TYPE_DEAD") == 0 || std::strcmp(kind, "CAM_TYPE_TALK") == 0 ||
        std::strcmp(kind, "CAM_TYPE_DPD") == 0) {
        return true;
    }
    // Parallel is a side view. It drifts only when the zone does not allow rounding.
    if (std::strcmp(kind, "CAM_TYPE_XZ_PARA") == 0) {
        return !round_left && !round_right;
    }
    return false;
}

inline bool pointerSelectCamera(const char* kind) {
    if (kind == nullptr || kind[0] == '\0') {
        return false;
    }
    return std::strcmp(kind, "CAM_TYPE_DPD") == 0 || std::strcmp(kind, "CAM_TYPE_TALK") == 0;
}

// Talk, pointer, death, and demo cameras show the native view. Gameplay cameras that
// angleLocked marks for idle drift (parallel with rounding off, fixed eye, slides) keep orbit.
inline bool nativeSceneCamera(const char* kind) {
    if (kind == nullptr || kind[0] == '\0') {
        return false;
    }
    return std::strcmp(kind, "CAM_TYPE_TALK") == 0 || std::strcmp(kind, "CAM_TYPE_DPD") == 0 ||
           std::strcmp(kind, "CAM_TYPE_DEAD") == 0 || std::strcmp(kind, "CAM_TYPE_RAIL_DEMO") == 0 ||
           std::strcmp(kind, "CAM_TYPE_ANIM") == 0 || std::strcmp(kind, "CAM_TYPE_SPIRAL_DEMO") == 0;
}

// game_view: menus, demos, cannons, event cameras, and native scene cameras. A locked
// gameplay camera still orbits; look_on follows !game_view so the host keeps the mouse.
inline bool orbitYieldsToNativeView(bool has_player, bool pointer_menu, bool yielding, bool event_camera,
                                    const char* kind) {
    if (!has_player || pointer_menu || yielding || event_camera) {
        return true;
    }
    return nativeSceneCamera(kind);
}

// SphereSelector / galaxy-map pointer modes yield the camera even when the host
// window-focus flag is stale: the native interpolator owns that view.
inline bool pointerMenuYieldsCamera(bool host_pointer_menu, bool game_pointer_menu) {
    return host_pointer_menu || game_pointer_menu;
}

// Event cameras and sphere-selector menus already interpolate or cut in the
// native director. Orbit must not blend from a raw pose and hide that ease:
// releasing the hold lets the interpolator finish, and a later give-back
// would snap.
inline bool orbitCutsToNativeInterpolator(bool event_camera, bool pointer_menu) {
    return event_camera || pointer_menu;
}

inline bool orbitLookOn(bool enabled, bool has_player, bool game_view, bool mod_holds_main) {
    return enabled && has_player && !game_view && !mod_holds_main;
}

// Pull-star rooms (observatory domes and similar) use BlueStarGuidanceCube; vanilla keeps the IR on
// while star_pointer_mode stays Game (25). Host input uses game_menu_active for pointer_on only.
inline bool blueStarPullPointerScene(bool in_guidance_cube, bool guidance_disabled, bool talking) {
    return in_guidance_cube && !guidance_disabled && !talking;
}

inline bool blueStarPullGameView(bool has_player, bool in_guidance_cube, bool guidance_disabled, bool talking) {
    return has_player && blueStarPullPointerScene(in_guidance_cube, guidance_disabled, talking);
}

// Locked gameplay cameras (PR #37) keep orbit unless pull-star guidance is active.
inline bool orbitGameView(bool has_player, bool pointer_menu, bool yielding, bool event_camera, const char* kind,
                          bool in_guidance_cube, bool guidance_disabled, bool talking) {
    if (orbitYieldsToNativeView(has_player, pointer_menu, yielding, event_camera, kind)) {
        return true;
    }
    return blueStarPullGameView(has_player, in_guidance_cube, guidance_disabled, talking);
}

}  // namespace NebulaOrbit
