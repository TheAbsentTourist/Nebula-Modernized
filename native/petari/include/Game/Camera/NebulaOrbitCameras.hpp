#pragma once

// Which camera types keep a locked angle (galaxy-orbit-camera/source/cameras.lum). Auto-follow cameras hold the
// player's orbit. Header only, no game dependencies.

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

}  // namespace NebulaOrbit