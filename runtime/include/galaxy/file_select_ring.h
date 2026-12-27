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
// Minimum XZ distance from the ring centre (AstroCore) after the file-select item smooth blend (chord pull while spinning).
inline constexpr float kRingPlaneMinRadius = 5100.0f;
// FileSelector::control eases each planet toward mItemPositions with this split (must match ring_blend_and_clamp_item_position).
inline constexpr float kRingItemBlendTowardTarget = 0.05f;
inline constexpr float kRingItemBlendKeepPrevious = 0.95f;
inline constexpr float kRingPlaneRadiusNearZero = 1.0e-3f;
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

// Flat horizontal ring in the XZ plane (equal X/Z scale — a true circle, not an ellipse).
inline void ring_plane_position(float radius, float azimuth_rad, float& x, float& z) noexcept {
    x = radius * std::cos(azimuth_rad);
    z = radius * std::sin(azimuth_rad);
}

inline float slot_radius_in_xz(float x, float z) noexcept {
    return std::sqrt(x * x + z * z);
}

// Maximum slot-index lag (animated / target vs visual) before the ring pulls fully to kRingPlaneMinRadius.
inline constexpr float kRingSpinLagSlotsForFullContraction = 1.0f;

// Scalar ease toward `target` (same per-frame rate as the file-select item XZ/Y blend).
inline float ease_scalar_toward(float current, float target, float rate) noexcept {
    return current + (target - current) * rate;
}

// Spin lag in unwrapped slot space used to drive ring contraction while the visual angle catches up.
inline float focus_spin_lag_slots(float animated_focus, float visual_focus, float target_focus_unwrapped) noexcept {
    const float animated_lag = std::fabs(animated_focus - visual_focus);
    const float target_lag = std::fabs(target_focus_unwrapped - visual_focus);
    return animated_lag > target_lag ? animated_lag : target_lag;
}

// Target XZ radius from spin lag; rests at kRingPlaneRadius when lag is zero.
inline float ring_radius_for_spin_lag(float lag_slots, int /*slot_count*/) noexcept {
    float t = lag_slots / kRingSpinLagSlotsForFullContraction;
    if (t > 1.0f) {
        t = 1.0f;
    }
    if (t < 0.0f) {
        t = 0.0f;
    }
    return kRingPlaneRadius - t * (kRingPlaneRadius - kRingPlaneMinRadius);
}

// True when directional spins have finished and the visual ring has caught the unwrapped target.
inline bool ring_focus_fully_settled(float animated_focus, float target_focus_unwrapped, float visual_focus) noexcept {
    const float animated_err = animated_focus - visual_focus;
    const float target_err = target_focus_unwrapped - visual_focus;
    return animated_err < 1.0e-4f && animated_err > -1.0e-4f && target_err < 1.0e-4f && target_err > -1.0e-4f;
}

// When the wheel has fully settled, shift animated, target, and visual focus by the same whole rotations.
inline void canonicalize_resting_ring_focus(float& animated_focus, float& target_focus_unwrapped, float& visual_focus,
                                            int slot_count) noexcept {
    const float canonical = canonicalize_resting_focus(animated_focus, slot_count);
    const float spin_shift = canonical - animated_focus;
    animated_focus = canonical;
    target_focus_unwrapped = target_focus_unwrapped + spin_shift;
    visual_focus = visual_focus + spin_shift;
}

// Unwrapped azimuth (radians) for `slot_index` while the ring spins; increases monotonically with `visual_focus`.
inline float slot_azimuth_unwrapped_rad(int slot_index, float visual_focus, int slot_count) noexcept {
    return slot_azimuth_rad(slot_index, visual_focus, slot_count);
}

// One frame of visual-ring catch-up toward the animated focus and lag-driven radius (far camera ring spin).
inline void step_visual_ring_focus_and_radius(float& visual_focus, float& visual_radius, float& animated_focus,
                                              float& target_focus_unwrapped, int slot_count, bool animating) noexcept {
    const float visual_goal = animating ? animated_focus : target_focus_unwrapped;
    visual_focus = ease_scalar_toward(visual_focus, visual_goal, kRingItemBlendTowardTarget);
    const float lag = focus_spin_lag_slots(animated_focus, visual_focus, target_focus_unwrapped);
    const float target_radius = ring_radius_for_spin_lag(lag, slot_count);
    visual_radius = ease_scalar_toward(visual_radius, target_radius, kRingItemBlendTowardTarget);
    if (!animating && ring_focus_fully_settled(animated_focus, target_focus_unwrapped, visual_focus)) {
        canonicalize_resting_ring_focus(animated_focus, target_focus_unwrapped, visual_focus, slot_count);
    }
}

// Place a ring item in XZ from unwrapped visual focus and eased radius; Y is set separately.
inline void ring_item_position_from_visual(float radius, float visual_focus, int slot_index, int slot_count, float vertical_y,
                                           float& x, float& y, float& z) noexcept {
    const float azimuth = slot_azimuth_unwrapped_rad(slot_index, visual_focus, slot_count);
    ring_plane_position(radius, azimuth, x, z);
    y = vertical_y;
}

// Smooth blend toward a ring layout target without XZ radius clamp (layout already uses polar visual focus).
inline void ring_blend_item_position(float target_x, float target_y, float target_z, float& position_x, float& position_y,
                                     float& position_z) noexcept {
    position_x = target_x * kRingItemBlendTowardTarget + position_x * kRingItemBlendKeepPrevious;
    position_y = target_y * kRingItemBlendTowardTarget + position_y * kRingItemBlendKeepPrevious;
    position_z = target_z * kRingItemBlendTowardTarget + position_z * kRingItemBlendKeepPrevious;
}

// Align a wrapped atan2 azimuth into the same unwrapped branch as `target_azimuth_unwrapped`.
inline float align_azimuth_to_unwrapped_branch(float azimuth_wrapped, float target_azimuth_unwrapped) noexcept {
    float aligned = azimuth_wrapped;
    float branch_delta = aligned - target_azimuth_unwrapped;
    while (branch_delta > kPi) {
        aligned -= kTwoPi;
        branch_delta = aligned - target_azimuth_unwrapped;
    }
    while (branch_delta < -kPi) {
        aligned += kTwoPi;
        branch_delta = aligned - target_azimuth_unwrapped;
    }
    return aligned;
}

// Far-ring spin blend: Y Cartesian; XZ polar toward a layout target (monotonic when targets move smoothly on the ring).
inline void ring_blend_item_position_polar(float target_x, float target_y, float target_z, float& position_x,
                                           float& position_y, float& position_z) noexcept {
    position_y = target_y * kRingItemBlendTowardTarget + position_y * kRingItemBlendKeepPrevious;

    const float target_radius = slot_radius_in_xz(target_x, target_z);
    const float position_radius = slot_radius_in_xz(position_x, position_z);
    const float target_azimuth = std::atan2(target_z, target_x);
    const float position_azimuth_unwrapped =
        align_azimuth_to_unwrapped_branch(std::atan2(position_z, position_x), target_azimuth);
    const float blended_radius =
        target_radius * kRingItemBlendTowardTarget + position_radius * kRingItemBlendKeepPrevious;
    const float blended_azimuth =
        position_azimuth_unwrapped + (target_azimuth - position_azimuth_unwrapped) * kRingItemBlendTowardTarget;
    ring_plane_position(blended_radius, blended_azimuth, position_x, position_z);
}

// Raises a blended XZ position to at least kRingPlaneMinRadius from the origin; uses the target direction when radius is ~0.
inline void ring_clamp_position_radius_in_xz(float target_x, float target_z, float& x, float& z) noexcept {
    float radius = slot_radius_in_xz(x, z);
    if (radius >= kRingPlaneMinRadius) {
        return;
    }
    if (radius < kRingPlaneRadiusNearZero) {
        const float target_radius = slot_radius_in_xz(target_x, target_z);
        if (target_radius < kRingPlaneRadiusNearZero) {
            ring_plane_position(kRingPlaneMinRadius, kBottomSlotAzimuthRad, x, z);
            return;
        }
        const float scale = kRingPlaneMinRadius / target_radius;
        x = target_x * scale;
        z = target_z * scale;
        return;
    }
    const float scale = kRingPlaneMinRadius / radius;
    x *= scale;
    z *= scale;
}

// Deprecated: Cartesian blend plus XZ clamp; breaks monotonic spin when focus lag exceeds half a turn.
inline void ring_blend_and_clamp_item_position(float target_x, float target_y, float target_z, float& position_x, float& position_y,
                                               float& position_z) noexcept {
    ring_blend_item_position(target_x, target_y, target_z, position_x, position_y, position_z);
    ring_clamp_position_radius_in_xz(target_x, target_z, position_x, position_z);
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