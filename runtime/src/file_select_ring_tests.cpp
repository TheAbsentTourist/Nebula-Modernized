#include "galaxy/file_select_ring.h"

#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using galaxy::file_select_ring::kBottomSlotAzimuthRad;
using galaxy::file_select_ring::kPi;
using galaxy::file_select_ring::kTwoPi;
using galaxy::file_select_ring::pad_delta_for_screen_left;
using galaxy::file_select_ring::pad_delta_for_screen_right;
using galaxy::file_select_ring::ring_plane_position;
using galaxy::file_select_ring::rotation_ease;
using galaxy::file_select_ring::shortest_angle_delta_rad;
using galaxy::file_select_ring::shortest_slot_delta;
using galaxy::file_select_ring::slot_azimuth_rad;
using galaxy::file_select_ring::slot_radius_in_xz;
using galaxy::file_select_ring::slot_screen_x;
using galaxy::file_select_ring::animation_end_focus_shortest;
using galaxy::file_select_ring::canonicalize_resting_focus;
using galaxy::file_select_ring::directional_focus_target;
using galaxy::file_select_ring::normalize_animated_focus;
using galaxy::file_select_ring::round_to_int;
using galaxy::file_select_ring::focus_slot_from_animated;
using galaxy::file_select_ring::wrap_slot;
using galaxy::file_select_ring::kRingPlaneMinRadius;
using galaxy::file_select_ring::kRingPlaneRadius;
using galaxy::file_select_ring::kRingSpinFullPullChaseSlots;
using galaxy::file_select_ring::kRingSpinFullPullDeltaSlots;
using galaxy::file_select_ring::ring_placement_radius;
using galaxy::file_select_ring::ring_spin_pull01;

constexpr float kTestRingRadius = kRingPlaneRadius;

void expect(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void near(float value, float expected, float epsilon, const char* message) {
    if (std::fabs(value - expected) > epsilon) {
        throw std::runtime_error(message);
    }
}

void test_focus_slot_at_bottom() {
    const int count = 6;
    for (int focus = 0; focus < count; ++focus) {
        near(slot_azimuth_rad(focus, static_cast<float>(focus), count), kBottomSlotAzimuthRad, 0.001f,
             "focused slot sits at the bottom azimuth");
    }
}

void test_flat_ring_is_true_circle() {
    const int count = 6;
    for (int slot = 0; slot < count; ++slot) {
        const float az = slot_azimuth_rad(slot, 0.0f, count);
        float x = 0.0f;
        float z = 0.0f;
        ring_plane_position(kTestRingRadius, az, x, z);
        near(slot_radius_in_xz(x, z), kTestRingRadius, 1.0f, "every slot sits on the same XZ circle radius");
    }

    for (int slot = 0; slot < count; ++slot) {
        const float az = slot_azimuth_rad(slot, 0.0f, count);
        const float azNext = slot_azimuth_rad((slot + 1) % count, 0.0f, count);
        near(std::fabs(shortest_angle_delta_rad(az, azNext)), kTwoPi / static_cast<float>(count), 0.001f,
             "adjacent slots are 60 degrees apart");
    }
}

void test_shortest_slot_delta() {
    expect(shortest_slot_delta(0, 1, 6) == 1, "+1 step on a six-slot ring");
    expect(shortest_slot_delta(0, 5, 6) == -1, "wrap chooses the shorter direction");
    expect(std::abs(shortest_slot_delta(2, 5, 6)) == 3, "opposite slot is three steps around the ring");
    expect(std::abs(shortest_slot_delta(3, 0, 6)) == 3, "shortest delta symmetry");
}

void test_shortest_angle_delta() {
    near(shortest_angle_delta_rad(0.0f, kPi * 0.25f), kPi * 0.25f, 0.001f, "small positive turn");
    near(shortest_angle_delta_rad(0.0f, kTwoPi - 0.1f), -0.1f, 0.001f, "wraps across zero the short way");
}

void test_wrap_slot() {
    expect(wrap_slot(0, 1, 6) == 1, "forward wrap");
    expect(wrap_slot(0, -1, 6) == 5, "backward wrap");
}

void test_ring_plane_position() {
    float x = 0.0f;
    float z = 0.0f;
    ring_plane_position(kTestRingRadius, kBottomSlotAzimuthRad, x, z);
    near(x, 0.0f, 1.0f, "bottom slot is centred in X");
    near(z, kTestRingRadius, 1.0f, "bottom slot extends toward the camera");
}

void test_pad_direction_matches_screen_space() {
    const int count = 6;
    const int focus = 0;
    const int rightSlot = wrap_slot(focus, pad_delta_for_screen_right(), count);
    const int leftSlot = wrap_slot(focus, pad_delta_for_screen_left(), count);

    const float focusX = slot_screen_x(kTestRingRadius, slot_azimuth_rad(focus, 0.0f, count));
    const float rightX = slot_screen_x(kTestRingRadius, slot_azimuth_rad(rightSlot, 0.0f, count));
    const float leftX = slot_screen_x(kTestRingRadius, slot_azimuth_rad(leftSlot, 0.0f, count));

    expect(rightX > focusX, "pressing Right targets a planet on the screen-right side (+X)");
    expect(leftX < focusX, "pressing Left targets a planet on the screen-left side (-X)");
    expect(leftSlot == 5, "screen-left is slot index -1 stepping toward -X");
    expect(rightSlot == 1, "screen-right is slot index +1 stepping toward +X");
}

void test_sequential_slots_left_to_right_order() {
    const int count = 6;
    const float focus = 0.0f;
    auto xz = [&](int slot) {
        float x = 0.0f;
        float z = 0.0f;
        ring_plane_position(kTestRingRadius, slot_azimuth_rad(slot, focus, count), x, z);
        return std::pair<float, float>{x, z};
    };

    const auto s0 = xz(0);
    near(s0.first, 0.0f, 1.0f, "slot 1 (index 0) is centred in X at the front");
    expect(s0.second > 0.0f, "slot 1 sits in front toward the camera");

    const auto s1 = xz(1);
    expect(s1.first > 0.0f && s1.second > 0.0f, "slot 2 is front-right");
    const auto s2 = xz(2);
    expect(s2.first > 0.0f && s2.second < 0.0f, "slot 3 is back-right");
    const auto s3 = xz(3);
    near(s3.first, 0.0f, 1.0f, "slot 4 is centred in X at the back");
    expect(s3.second < 0.0f, "slot 4 sits behind the star");
    const auto s4 = xz(4);
    expect(s4.first < 0.0f && s4.second < 0.0f, "slot 5 is back-left");
    const auto s5 = xz(5);
    expect(s5.first < 0.0f && s5.second > 0.0f, "slot 6 is front-left");
}

void test_front_row_left_to_right_when_focused() {
    const int count = 6;
  const int focus = 2;
    auto slotX = [&](int slot) {
        return slot_screen_x(kTestRingRadius, slot_azimuth_rad(slot, static_cast<float>(focus), count));
    };

    const float xLeft = slotX(1);
    const float xCenter = slotX(2);
    const float xRight = slotX(3);
    expect(xLeft < xCenter && xCenter < xRight, "focus slot 3: slots 2, 3, 4 read left-to-right across the front");
}

void test_rotation_ease_endpoints() {
    near(rotation_ease(0.0f), 0.0f, 0.001f, "ease starts at zero");
    near(rotation_ease(1.0f), 1.0f, 0.001f, "ease ends at one");
}

void test_focus_slot_from_animated_negative_and_overflow() {
    expect(focus_slot_from_animated(-1.0f, 6) == 5, "animated -1 maps to slot 5");
    expect(focus_slot_from_animated(-0.6f, 6) == 5, "animated -0.6 rounds to slot 5");
    expect(focus_slot_from_animated(6.2f, 6) == 0, "animated past the count wraps to slot 0");
    expect(focus_slot_from_animated(2.35f, 6) == 2, "fractional focus near slot 2");
}

void test_animation_end_focus_short_path() {
    const int count = 6;
    const float start0 = 0.0f;
    const float endTo5 = animation_end_focus_shortest(start0, 5, count);
    expect(round_to_int(endTo5) - round_to_int(start0) == -1, "0 toward 5 animates -1 step not +5");
    expect(normalize_animated_focus(endTo5, count) == 5.0f, "resting after -1 is slot 5");

    const float start5 = 5.0f;
    const float endTo0 = animation_end_focus_shortest(start5, 0, count);
    expect(round_to_int(endTo0) - round_to_int(start5) == 1, "5 toward 0 animates +1 step not -5");
    expect(normalize_animated_focus(endTo0, count) == 0.0f, "resting after +1 from 5 is slot 0");
}

void test_animation_end_focus_mid_flight() {
    const int count = 6;
    near(animation_end_focus_shortest(0.35f, 2, count), 2.0f, 0.001f, "mid-flight 0.35 toward 2 ends at 2");
    near(animation_end_focus_shortest(0.35f, 5, count), -1.0f, 0.001f, "mid-flight 0.35 toward 5 uses short path -1");
    near(animation_end_focus_shortest(-0.6f, 0, count), 0.0f, 0.001f, "negative focus toward 0 lands at 0");
    near(animation_end_focus_shortest(2.0f, 5, count), 5.0f, 0.001f, "idle at 2 toward 5 uses +3 steps to animated 5");
}

void test_directional_focus_keeps_spinning_left() {
    const int count = 6;
    float target = 0.0f;
    for (int i = 0; i < 5; ++i) {
        target = directional_focus_target(target, -1);
    }
    expect(target == -5.0f, "five left presses accumulate -5 on the unwrapped target");
    expect(focus_slot_from_animated(target, count) == 1, "unwrapped -5 places slot 2 at the bottom");
    const float continued = directional_focus_target(target, -1);
    expect(continued == -6.0f, "a sixth left press continues to -6 instead of reversing");
    expect(focus_slot_from_animated(continued, count) == 0, "unwrapped -6 places slot 1 at the bottom");

    float spinning = -1.0f;
    spinning = directional_focus_target(spinning, -1);
    expect(spinning == -2.0f, "left while already targeting -1 advances to -2, not the +5 shortcut");
    near(animation_end_focus_shortest(0.35f, 5, count), -1.0f, 0.001f, "pointer pick still uses shortest path");
}

void test_canonicalize_resting_focus() {
    const int count = 6;
    near(canonicalize_resting_focus(-1.0f, count), 5.0f, 0.001f, "rest at -1 becomes 5");
    near(canonicalize_resting_focus(6.0f, count), 0.0f, 0.001f, "rest at 6 becomes 0");
    near(canonicalize_resting_focus(2.25f, count), 2.25f, 0.001f, "in-range fractional focus is unchanged");
}

void test_ring_placement_radius_at_rest() {
    near(ring_placement_radius(2.0f, 2.0f, 2.0f), kRingPlaneRadius, 0.01f, "idle wheel uses the full ring radius");
    near(ring_spin_pull01(0.0f, 0.0f, 0.0f), 0.0f, 0.001f, "no chase and no motion means no inward pull");
}

void test_ring_placement_radius_clamps_extreme_spin() {
    const int count = 6;
    float target = 0.0f;
    for (int i = 0; i < 24; ++i) {
        target = directional_focus_target(target, pad_delta_for_screen_right());
    }
    expect(target == 24.0f, "rapid right presses accumulate a far-ahead unwrapped target");
    const float animated = 0.1f;
    const float prev = 0.05f;
    const float radius = ring_placement_radius(animated, target, prev);
    expect(radius >= kRingPlaneMinRadius - 0.01f, "extreme chase never contracts inside the minimum clearance floor");
    near(radius, kRingPlaneMinRadius, 0.5f, "sustained rapid spin hits the contracted floor");

    const float delta_radius = ring_placement_radius(1.0f, 1.0f, 0.82f);
    expect(delta_radius >= kRingPlaneMinRadius - 0.01f, "a large per-frame focus step respects the floor");
    expect(ring_spin_pull01(1.0f, 1.0f, 1.0f - kRingSpinFullPullDeltaSlots * 2.0f) >= 1.0f, "double the full pull delta saturates inward pull");

    auto radius_at_step = [&](float animated_value) {
        return ring_placement_radius(animated_value, target, animated_value - kRingSpinFullPullDeltaSlots * 1.5f);
    };
    for (float spin = -8.0f; spin <= 8.0f; spin += 0.37f) {
        const float chase_radius = ring_placement_radius(spin, spin + kRingSpinFullPullChaseSlots * 3.0f, spin);
        expect(chase_radius >= kRingPlaneMinRadius - 0.01f, "wide chase sweep stays above the floor");
        const float step_radius = radius_at_step(spin);
        expect(step_radius >= kRingPlaneMinRadius - 0.01f, "wide delta sweep stays above the floor");
        float x = 0.0f;
        float z = 0.0f;
        ring_plane_position(step_radius, slot_azimuth_rad(focus_slot_from_animated(spin, count), spin, count), x, z);
        expect(slot_radius_in_xz(x, z) >= kRingPlaneMinRadius - 1.0f, "layout samples sit on the clamped circle");
    }
}

}  // namespace

int main() {
    try {
        test_focus_slot_at_bottom();
        test_flat_ring_is_true_circle();
        test_shortest_slot_delta();
        test_shortest_angle_delta();
        test_wrap_slot();
        test_ring_plane_position();
        test_pad_direction_matches_screen_space();
        test_sequential_slots_left_to_right_order();
        test_rotation_ease_endpoints();
        test_focus_slot_from_animated_negative_and_overflow();
        test_animation_end_focus_short_path();
        test_animation_end_focus_mid_flight();
        test_directional_focus_keeps_spinning_left();
        test_canonicalize_resting_focus();
        test_ring_placement_radius_at_rest();
        test_ring_placement_radius_clamps_extreme_spin();
        std::cout << "galaxy_file_select_ring_tests: passed\n";
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "galaxy_file_select_ring_tests: " << ex.what() << '\n';
        return 1;
    }
}