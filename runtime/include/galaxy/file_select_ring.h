#pragma once

#include <cmath>
#include <cstdint>

namespace galaxy::file_select_ring {

inline constexpr float kPi = 3.14159265f;
inline constexpr float kTwoPi = 2.0f * kPi;
// Screen-bottom slot in the file-select ring (camera on +Z, ring in XZ).
inline constexpr float kBottomSlotAzimuthRad = kPi * 0.5f;

// Elevated far file-select camera and flat ring layout (single source for runtime tests and game code).
inline constexpr float kRingPlaneRadius = 6900.0f;
// Closest the save-file ring may contract toward AstroCore while the wheel chases a far-ahead unwrapped target or spins quickly.
inline constexpr float kRingPlaneMinRadius = 5750.0f;
// |target - animated| (slots) at which inward pull reaches the minimum radius floor.
inline constexpr float kRingSpinFullPullChaseSlots = 1.5f;
// Per-frame |Δanimated_focus| (slots) that also counts as full pull (rapid animation restarts / high wheel speed).
inline constexpr float kRingSpinFullPullDeltaSlots = 0.14f;
inline constexpr float kFarCameraEyeX = 0.0f;
inline constexpr float kFarCameraEyeY = 9500.0f;
inline constexpr float kFarCameraEyeZ = 16500.0f;
inline constexpr float kFarCameraTargetX = 0.0f;
inline constexpr float kFarCameraTargetY = 0.0f;
inline constexpr float kFarCameraTargetZ = 0.0f;

// Azimuth (radians) for a slot on an evenly spaced ring; `animated_focus` may be fractional while the ring spins.
// Negative sweep: +1 slot index steps clockwise on screen (toward +X) from the front anchor at pi/2.
inline float slot_azimuth_rad(int slot_index, float animated_focus, int slot_count) noexcept {
    if (slot_count <= 0) {
        return kBottomSlotAzimuthRad;
    }
    const float index = static_cast<float>(slot_index) - animated_focus;
    return kBottomSlotAzimuthRad - kTwoPi * index / static_cast<float>(slot_count);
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
// Shortest-path animated-focus endpoint for pointer clicks (non-directional).
inline float animation_end_focus_shortest(float animated_focus, int to_slot, int slot_count) noexcept {
    const int from_nearest = round_to_int(animated_focus);
    const int from_slot = normalize_slot(from_nearest, slot_count);
    const int delta = shortest_slot_delta(from_slot, to_slot, slot_count);
    return static_cast<float>(from_nearest + delta);
}

// Unwrapped target after a directional pad step (+1 screen-right, -1 screen-left).
inline float directional_focus_target(float target_focus, int pad_delta) noexcept {
    return target_focus + static_cast<float>(pad_delta);
}

// After the wheel rests, shift both current and target by the same whole rotations so the float stays in range.
inline float canonicalize_resting_focus(float focus, int slot_count) noexcept {
    const int rounded = round_to_int(focus);
    const int slot = normalize_slot(rounded, slot_count);
    const int spin_steps = rounded - slot;
    return focus - static_cast<float>(spin_steps);
}

inline float normalize_animated_focus(float animated_focus, int slot_count) noexcept {
    return canonicalize_resting_focus(animated_focus, slot_count);
}

// Deprecated name: same as animation_end_focus_shortest.
inline int animation_end_focus_animated(float animated_focus, int to_slot, int slot_count) noexcept {
    return round_to_int(animation_end_focus_shortest(animated_focus, to_slot, slot_count));
}

// How far the wheel is ahead of the eased animated focus while directional input keeps adding unwrapped spins.
inline float ring_focus_chase_abs(float animated_focus, float target_focus_unwrapped) noexcept {
    return std::fabs(target_focus_unwrapped - animated_focus);
}

// Spin load in [0, 1] from chase distance and the latest animated-focus step (whichever is stronger).
inline float ring_spin_pull01(float animated_focus, float target_focus_unwrapped, float previous_animated_focus) noexcept {
    const float chase = ring_focus_chase_abs(animated_focus, target_focus_unwrapped);
    const float delta = std::fabs(animated_focus - previous_animated_focus);
    const float from_chase = chase / kRingSpinFullPullChaseSlots;
    const float from_delta = delta / kRingSpinFullPullDeltaSlots;
    const float load = from_chase > from_delta ? from_chase : from_delta;
    return load < 1.0f ? load : 1.0f;
}

// Placement radius after inward pull; never below kRingPlaneMinRadius (comfortable clearance around the center star).
inline float ring_placement_radius(float animated_focus, float target_focus_unwrapped, float previous_animated_focus) noexcept {
    const float pull = ring_spin_pull01(animated_focus, target_focus_unwrapped, previous_animated_focus);
    const float span = kRingPlaneRadius - kRingPlaneMinRadius;
    const float radius = kRingPlaneRadius - pull * span;
    return radius < kRingPlaneMinRadius ? kRingPlaneMinRadius : radius;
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
    return 1;
}

inline int pad_delta_for_screen_left() noexcept {
    return -1;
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