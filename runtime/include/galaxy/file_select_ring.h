#pragma once

#include <cmath>
#include <cstdint>

namespace galaxy::file_select_ring {

inline constexpr float kPi = 3.14159265f;
inline constexpr float kTwoPi = 2.0f * kPi;
// Screen-bottom slot in the file-select ring (camera on +Z, ring in XZ).
inline constexpr float kBottomSlotAzimuthRad = kPi * 0.5f;

// Azimuth (radians) for a slot on an evenly spaced ring; `animated_focus` may be fractional while the ring spins.
// Positive sweep (clockwise from +Y): +1 slot index moves toward -X (screen-left) from the front anchor at pi/2.
inline float slot_azimuth_rad(int slot_index, float animated_focus, int slot_count) noexcept {
    if (slot_count <= 0) {
        return kBottomSlotAzimuthRad;
    }
    const float index = static_cast<float>(slot_index) - animated_focus;
    return kBottomSlotAzimuthRad + kTwoPi * index / static_cast<float>(slot_count);
}

// Shortest signed slot delta in [-slot_count/2, slot_count/2] (positive = increasing slot index).
inline int shortest_slot_delta(int from_slot, int to_slot, int slot_count) noexcept {
    if (slot_count <= 0) {
        return 0;
    }
    int delta = (to_slot - from_slot) % slot_count;
    if (delta < 0) {
        delta += slot_count;
    }
    if (delta > slot_count / 2) {
        delta -= slot_count;
    }
    return delta;
}

// Shortest signed angle from `from_rad` to `to_rad`, both in radians.
inline float shortest_angle_delta_rad(float from_rad, float to_rad) noexcept {
    float delta = to_rad - from_rad;
    while (delta > kPi) {
        delta -= kTwoPi;
    }
    while (delta < -kPi) {
        delta += kTwoPi;
    }
    return delta;
}

inline int wrap_slot(int slot, int delta, int slot_count) noexcept {
    if (slot_count <= 0) {
        return 0;
    }
    int wrapped = (slot + delta) % slot_count;
    if (wrapped < 0) {
        wrapped += slot_count;
    }
    return wrapped;
}

// Map a possibly out-of-range slot index into [0, slot_count).
inline int normalize_slot(int slot, int slot_count) noexcept {
    return wrap_slot(slot, 0, slot_count);
}

inline int round_to_int(float x) noexcept {
    return static_cast<int>(x >= 0.0f ? x + 0.5f : x - 0.5f);
}

// Nearest slot index for a fractional animated focus (handles negative / overflow before modulo).
inline int focus_slot_from_animated(float animated_focus, int slot_count) noexcept {
    return normalize_slot(round_to_int(animated_focus), slot_count);
}

// Animated-focus value after a shortest-path step to `to_slot` (may be negative or > slot_count; normalize at rest).
inline int animation_end_focus_animated(float animated_focus, int to_slot, int slot_count) noexcept {
    const int from_nearest = round_to_int(animated_focus);
    const int from_slot = normalize_slot(from_nearest, slot_count);
    const int delta = shortest_slot_delta(from_slot, to_slot, slot_count);
    return from_nearest + delta;
}

inline float normalize_animated_focus(float animated_focus, int slot_count) noexcept {
    return static_cast<float>(normalize_slot(round_to_int(animated_focus), slot_count));
}

// Flat horizontal ring in the XZ plane (equal X/Z scale — a true circle, not an ellipse).
inline void ring_plane_position(float radius, float azimuth_rad, float& x, float& z) noexcept {
    x = radius * std::cos(azimuth_rad);
    z = radius * std::sin(azimuth_rad);
}

inline float slot_radius_in_xz(float x, float z) noexcept {
    return std::sqrt(x * x + z * z);
}

// World-space +X used for screen-left/right tests (camera sits on +Z with a slight +X offset in file select).
inline float slot_screen_x(float radius, float azimuth_rad) noexcept {
    float x = 0.0f;
    float z = 0.0f;
    ring_plane_position(radius, azimuth_rad, x, z);
    return x;
}

// Pad/stick delta that moves focus to the planet visually to the right (+X on screen).
inline int pad_delta_for_screen_right() noexcept {
    return -1;
}

inline int pad_delta_for_screen_left() noexcept {
    return 1;
}

inline constexpr float kRadToDeg = 180.0f / kPi;

// Pitch (X) and yaw (Y) in degrees so a file-select item at world position faces the given camera eye.
// `spin_yaw_deg` is additive user spin about the item's local up (pointer drag).
struct ItemFaceCameraEulerDeg {
    float pitch_x_deg = 0.0f;
    float yaw_y_deg = 0.0f;
};

inline ItemFaceCameraEulerDeg item_face_camera_euler_deg(float item_x, float item_y, float item_z, float camera_x, float camera_y,
                                                         float camera_z, float spin_yaw_deg = 0.0f) noexcept {
    const float dx = camera_x - item_x;
    const float dy = camera_y - item_y;
    const float dz = camera_z - item_z;
    const float horizontal = std::sqrt(dx * dx + dz * dz);
    const float yaw_rad = std::atan2(dx, dz);
    const float pitch_rad = -std::atan2(dy, horizontal > 1.0e-6f ? horizontal : 1.0e-6f);
    ItemFaceCameraEulerDeg out;
    out.pitch_x_deg = pitch_rad * kRadToDeg;
    out.yaw_y_deg = yaw_rad * kRadToDeg + spin_yaw_deg;
    return out;
}

// Smooth step in [0, 1] for ring rotation (quadratic ease in-out).
inline float rotation_ease(float t) noexcept {
    if (t <= 0.0f) {
        return 0.0f;
    }
    if (t >= 1.0f) {
        return 1.0f;
    }
    if (t < 0.5f) {
        const float u = 2.0f * t;
        return 0.5f * u * u;
    }
    const float u = 2.0f * (1.0f - t);
    return 1.0f - 0.5f * u * u;
}

}  // namespace galaxy::file_select_ring