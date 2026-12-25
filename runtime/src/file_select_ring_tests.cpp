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
using galaxy::file_select_ring::animation_end_focus_animated;
using galaxy::file_select_ring::normalize_animated_focus;
using galaxy::file_select_ring::round_to_int;
using galaxy::file_select_ring::focus_slot_from_animated;
using galaxy::file_select_ring::wrap_slot;
using galaxy::file_select_ring::item_face_camera_euler_deg;

constexpr float kTestRingRadius = 5000.0f;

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
        near(shortest_angle_delta_rad(az, azNext), kTwoPi / static_cast<float>(count), 0.001f, "adjacent slots are 60 degrees apart");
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
    ring_plane_position(5000.0f, kBottomSlotAzimuthRad, x, z);
    near(x, 0.0f, 1.0f, "bottom slot is centred in X");
    near(z, 5000.0f, 1.0f, "bottom slot extends toward the camera");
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
    expect(rightSlot == 5, "screen-right is slot index -1 with the positive sweep");
    expect(leftSlot == 1, "screen-left is slot index +1 with the positive sweep");
}

void test_slot_order_sequential_left_from_front() {
    const int count = 6;
    constexpr float kEps = 25.0f;
    auto xz = [&](int slot, float& x, float& z) {
        const float az = slot_azimuth_rad(slot, 0.0f, count);
        ring_plane_position(kTestRingRadius, az, x, z);
    };
    float x = 0.0f;
    float z = 0.0f;
    xz(0, x, z);
    expect(std::fabs(x) < kEps && z > 0.0f, "slot 0 is front (+Z)");
    xz(1, x, z);
    expect(x < -kEps && z > 0.0f, "slot 1 is front-left");
    xz(2, x, z);
    expect(x < -kEps && z < 0.0f, "slot 2 is back-left");
    xz(3, x, z);
    expect(std::fabs(x) < kEps && z < 0.0f, "slot 3 is back (-Z)");
    xz(4, x, z);
    expect(x > kEps && z < 0.0f, "slot 4 is back-right");
    xz(5, x, z);
    expect(x > kEps && z > 0.0f, "slot 5 is front-right");
}

void test_item_faces_elevated_far_camera() {
    constexpr float camY = 8000.0f;
    constexpr float camZ = 14500.0f;
    constexpr float radius = kTestRingRadius;
    const auto front = item_face_camera_euler_deg(0.0f, 0.0f, radius, 0.0f, camY, camZ, 0.0f);
    expect(front.pitch_x_deg < 0.0f, "front slot pitches toward the elevated camera");
    expect(std::fabs(front.yaw_y_deg) < 1.0f, "front slot keeps neutral yaw toward centre");
    const float leftAz = slot_azimuth_rad(1, 0.0f, 6);
    float leftX = 0.0f;
    float leftZ = 0.0f;
    ring_plane_position(radius, leftAz, leftX, leftZ);
    const auto frontLeft = item_face_camera_euler_deg(leftX, 0.0f, leftZ, 0.0f, camY, camZ, 0.0f);
    expect(frontLeft.yaw_y_deg > 0.0f, "front-left slot yaws toward the elevated camera");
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
    const int endTo5 = animation_end_focus_animated(start0, 5, count);
    expect(endTo5 - round_to_int(start0) == -1, "0 toward 5 animates -1 step not +5");
    expect(normalize_animated_focus(static_cast<float>(endTo5), count) == 5.0f, "resting after -1 is slot 5");

    const float start5 = 5.0f;
    const int endTo0 = animation_end_focus_animated(start5, 0, count);
    expect(endTo0 - round_to_int(start5) == 1, "5 toward 0 animates +1 step not -5");
    expect(normalize_animated_focus(static_cast<float>(endTo0), count) == 0.0f, "resting after +1 from 5 is slot 0");
}

void test_animation_end_focus_mid_flight() {
    const int count = 6;
    expect(animation_end_focus_animated(0.35f, 2, count) == 2, "mid-flight 0.35 toward 2 ends at 2");
    expect(animation_end_focus_animated(0.35f, 5, count) == -1, "mid-flight 0.35 toward 5 uses short path -1");
    expect(animation_end_focus_animated(-0.6f, 0, count) == 0, "negative focus toward 0 lands at 0");
    expect(animation_end_focus_animated(2.0f, 5, count) == 5, "idle at 2 toward 5 uses +3 steps to animated 5");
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
        test_slot_order_sequential_left_from_front();
        test_item_faces_elevated_far_camera();
        test_rotation_ease_endpoints();
        test_focus_slot_from_animated_negative_and_overflow();
        test_animation_end_focus_short_path();
        test_animation_end_focus_mid_flight();
        std::cout << "galaxy_file_select_ring_tests: passed\n";
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "galaxy_file_select_ring_tests: " << ex.what() << '\n';
        return 1;
    }
}