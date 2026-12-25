#include "galaxy/file_select_ring.h"

#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using galaxy::file_select_ring::kBottomSlotAzimuthRad;
using galaxy::file_select_ring::kPi;
using galaxy::file_select_ring::kTwoPi;
using galaxy::file_select_ring::ring_plane_position;
using galaxy::file_select_ring::rotation_ease;
using galaxy::file_select_ring::shortest_angle_delta_rad;
using galaxy::file_select_ring::shortest_slot_delta;
using galaxy::file_select_ring::slot_azimuth_rad;
using galaxy::file_select_ring::animation_end_focus_slot;
using galaxy::file_select_ring::focus_slot_from_animated;
using galaxy::file_select_ring::wrap_slot;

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

void test_animation_end_focus_exact_integer() {
    expect(animation_end_focus_slot(0.35f, 2, 6) == 2, "mid-flight 0.35 toward 2 ends at 2");
    expect(animation_end_focus_slot(0.35f, 5, 6) == 5, "mid-flight 0.35 toward 5 ends at 5 not 2.35");
    expect(animation_end_focus_slot(-0.6f, 0, 6) == 0, "left wrap from fractional negative focus");
    expect(animation_end_focus_slot(2.0f, 5, 6) == 5, "idle at 2 stepping to 5");
}

}  // namespace

int main() {
    try {
        test_focus_slot_at_bottom();
        test_shortest_slot_delta();
        test_shortest_angle_delta();
        test_wrap_slot();
        test_ring_plane_position();
        test_rotation_ease_endpoints();
        test_focus_slot_from_animated_negative_and_overflow();
        test_animation_end_focus_exact_integer();
        std::cout << "galaxy_file_select_ring_tests: passed\n";
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "galaxy_file_select_ring_tests: " << ex.what() << '\n';
        return 1;
    }
}