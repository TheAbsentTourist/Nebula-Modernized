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
using galaxy::file_select_ring::canonicalize_resting_ring_focus;
using galaxy::file_select_ring::focus_spin_lag_slots;
using galaxy::file_select_ring::kRingItemBlendKeepPrevious;
using galaxy::file_select_ring::kRingItemBlendTowardTarget;
using galaxy::file_select_ring::kRingPlaneMinRadius;
using galaxy::file_select_ring::kRingPlaneRadius;
using galaxy::file_select_ring::ring_blend_and_clamp_item_position;
using galaxy::file_select_ring::ring_blend_item_position;
using galaxy::file_select_ring::ring_blend_item_position_polar;
using galaxy::file_select_ring::ring_item_position_from_visual;
using galaxy::file_select_ring::slot_azimuth_unwrapped_rad;
using galaxy::file_select_ring::ring_focus_fully_settled;
using galaxy::file_select_ring::ring_radius_for_spin_lag;
using galaxy::file_select_ring::step_visual_ring_focus_and_radius;
using galaxy::file_select_ring::ring_blend_and_clamp_item_position;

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

constexpr int kReplaySlotCount = 6;
// Matches NebulaFileSelectRing: NebulaFrameClock::stepsOfSeconds(1) / 2 at 60 Hz.
constexpr int kReplayRotateAnimSteps = 30;

struct RingWheelSim {
    float animated = 0.0f;
    float target = 0.0f;
    float visual_focus = 0.0f;
    float visual_radius = kRingPlaneRadius;
    float anim_start = 0.0f;
    float anim_end = 0.0f;
    int steps_left = 0;
    bool animating = false;

    void step_visual_ring() {
        step_visual_ring_focus_and_radius(visual_focus, visual_radius, animated, target, kReplaySlotCount, animating);
    }

    void step_animation() {
        step_visual_ring();
        if (!animating || steps_left <= 0) {
            animating = false;
            return;
        }
        const int step = kReplayRotateAnimSteps - steps_left;
        const float rate = rotation_ease(static_cast<float>(step) / static_cast<float>(kReplayRotateAnimSteps));
        animated = anim_start + (anim_end - anim_start) * rate;
        steps_left--;
        if (steps_left <= 0) {
            animated = anim_end;
            animating = false;
        }
    }

    void press_directional(int pad_delta) {
        const float end_focus = directional_focus_target(target, pad_delta);
        if (end_focus == animated && !animating) {
            canonicalize_resting_ring_focus(animated, target, visual_focus, kReplaySlotCount);
            return;
        }
        anim_start = animated;
        anim_end = end_focus;
        target = end_focus;
        steps_left = kReplayRotateAnimSteps;
        animating = true;
    }

    void press_right() {
        press_directional(pad_delta_for_screen_right());
    }

    void press_left() {
        press_directional(pad_delta_for_screen_left());
    }

    void layout_slot0_target(float& tx, float& ty, float& tz) const {
        ring_item_position_from_visual(visual_radius, visual_focus, 0, kReplaySlotCount, 0.0f, tx, ty, tz);
    }
};

void blend_slot0_frame(RingWheelSim& wheel, float& px, float& py, float& pz, bool use_cartesian_clamp) {
    wheel.step_animation();
    float tx = 0.0f;
    float ty = 0.0f;
    float tz = 0.0f;
    wheel.layout_slot0_target(tx, ty, tz);
    if (use_cartesian_clamp) {
        ring_blend_and_clamp_item_position(tx, ty, tz, px, py, pz);
    } else {
        ring_blend_item_position_polar(tx, ty, tz, px, py, pz);
    }
}

void start_slot0_on_ring(float& px, float& py, float& pz) {
    ring_plane_position(kRingPlaneRadius, slot_azimuth_rad(0, 0.0f, kReplaySlotCount), px, pz);
    py = 0.0f;
}

struct RapidSpinReplayResult {
    float min_radius = kRingPlaneRadius;
    float max_visual_focus = 0.0f;
    float min_visual_focus = 0.0f;
    float peak_focus_slot_travel = 0.0f;
    float final_radius = 0.0f;
    float final_visual_radius = 0.0f;
    bool monotonic_visual_focus = true;
    bool monotonic_actor_unwrapped_azimuth = true;
    int negative_actor_azimuth_steps = 0;
    bool legacy_animated_layout = false;
};

float unwrap_angle_delta(float previous_rad, float current_rad) {
    float delta = current_rad - previous_rad;
    while (delta > kPi) {
        delta -= kTwoPi;
    }
    while (delta < -kPi) {
        delta += kTwoPi;
    }
    return delta;
}

RapidSpinReplayResult replay_rapid_directional_spins(int press_count, int press_interval_steps, int pad_delta,
                                                     bool legacy_animated_layout) {
    RingWheelSim wheel;
    float px = 0.0f;
    float py = 0.0f;
    float pz = 0.0f;
    start_slot0_on_ring(px, py, pz);
    RapidSpinReplayResult result;
    result.legacy_animated_layout = legacy_animated_layout;
    result.min_visual_focus = wheel.visual_focus;
    result.max_visual_focus = wheel.visual_focus;
    const float initial_visual_focus = wheel.visual_focus;
    float cumulative_actor_azimuth = 0.0f;
    float prev_actor_azimuth = std::atan2(pz, px);
    float prev_visual_focus = wheel.visual_focus;
    int presses_remaining = press_count;
    const int max_frames = press_count * kReplayRotateAnimSteps + 800;
    for (int step = 0; step < max_frames; ++step) {
        if (presses_remaining > 0 && step > 0 && step % press_interval_steps == 0) {
            if (pad_delta > 0) {
                wheel.press_right();
            } else {
                wheel.press_left();
            }
            presses_remaining--;
        }
        if (legacy_animated_layout) {
            wheel.step_animation();
            float tx = 0.0f;
            float ty = 0.0f;
            float tz = 0.0f;
            const float azimuth = slot_azimuth_rad(0, wheel.animated, kReplaySlotCount);
            ring_plane_position(kRingPlaneRadius, azimuth, tx, tz);
            ty = 0.0f;
            ring_blend_and_clamp_item_position(tx, ty, tz, px, py, pz);
        } else {
            blend_slot0_frame(wheel, px, py, pz, false);
        }
        const float radius = slot_radius_in_xz(px, pz);
        if (radius < result.min_radius) {
            result.min_radius = radius;
        }
        if (wheel.visual_focus > result.max_visual_focus) {
            result.max_visual_focus = wheel.visual_focus;
        }
        if (wheel.visual_focus < result.min_visual_focus) {
            result.min_visual_focus = wheel.visual_focus;
        }
        if (pad_delta > 0) {
            result.peak_focus_slot_travel =
                std::max(result.peak_focus_slot_travel, wheel.visual_focus - initial_visual_focus);
            if (wheel.visual_focus + 1.0e-4f < prev_visual_focus) {
                result.monotonic_visual_focus = false;
            }
        } else {
            result.peak_focus_slot_travel =
                std::max(result.peak_focus_slot_travel, initial_visual_focus - wheel.visual_focus);
            if (wheel.visual_focus > prev_visual_focus + 1.0e-4f) {
                result.monotonic_visual_focus = false;
            }
        }
        const float actor_azimuth = std::atan2(pz, px);
        const float actor_step = unwrap_angle_delta(prev_actor_azimuth, actor_azimuth);
        cumulative_actor_azimuth += actor_step;
        prev_actor_azimuth = actor_azimuth;
        if (pad_delta > 0) {
            if (actor_step < -1.0e-4f) {
                result.negative_actor_azimuth_steps++;
            }
            if (cumulative_actor_azimuth < -1.0e-3f) {
                result.monotonic_actor_unwrapped_azimuth = false;
            }
        } else {
            if (actor_step > 1.0e-4f) {
                result.negative_actor_azimuth_steps++;
            }
            if (cumulative_actor_azimuth > 1.0e-3f) {
                result.monotonic_actor_unwrapped_azimuth = false;
            }
        }
        prev_visual_focus = wheel.visual_focus;
        if (presses_remaining == 0 && !wheel.animating) {
            const float err = wheel.animated - wheel.visual_focus;
            if (err < 1.0e-3f && err > -1.0e-3f) {
                break;
            }
        }
    }
    for (int settle = 0; settle < 900; ++settle) {
        if (legacy_animated_layout) {
            wheel.step_animation();
            float tx = 0.0f;
            float ty = 0.0f;
            float tz = 0.0f;
            const float azimuth = slot_azimuth_rad(0, wheel.animated, kReplaySlotCount);
            ring_plane_position(kRingPlaneRadius, azimuth, tx, tz);
            ty = 0.0f;
            ring_blend_and_clamp_item_position(tx, ty, tz, px, py, pz);
        } else {
            blend_slot0_frame(wheel, px, py, pz, false);
        }
    }
    result.final_radius = slot_radius_in_xz(px, pz);
    result.final_visual_radius = wheel.visual_radius;
    return result;
}

void test_rapid_spin_cartesian_blend_without_clamp_cuts_inside_star() {
    RingWheelSim wheel;
    float px = 0.0f;
    float py = 0.0f;
    float pz = 0.0f;
    start_slot0_on_ring(px, py, pz);
    float min_radius = kRingPlaneRadius;
    int presses_remaining = 12;
    for (int step = 0; step < 400; ++step) {
        if (presses_remaining > 0 && step > 0 && step % 10 == 0) {
            wheel.press_right();
            presses_remaining--;
        }
        wheel.step_animation();
        float tx = 0.0f;
        float ty = 0.0f;
        float tz = 0.0f;
        const float azimuth = slot_azimuth_rad(0, wheel.animated, kReplaySlotCount);
        ring_plane_position(kRingPlaneRadius, azimuth, tx, tz);
        ty = 0.0f;
        ring_blend_item_position(tx, ty, tz, px, py, pz);
        min_radius = std::min(min_radius, slot_radius_in_xz(px, pz));
    }
    expect(min_radius < 200.0f, "uncapped cartesian-only blend during 12 rapid right spins collapses inside the star");
}

void test_ring_radius_helpers_contract_with_lag() {
    expect(ring_radius_for_spin_lag(0.0f, kReplaySlotCount) == kRingPlaneRadius, "zero lag rests at full radius");
    near(ring_radius_for_spin_lag(1.0f, kReplaySlotCount), kRingPlaneMinRadius, 0.5f, "one slot of lag hits the floor");
    expect(focus_spin_lag_slots(3.0f, 0.0f, 6.0f) == 6.0f, "queued target lag drives contraction");
}

void assert_monotonic_rapid_spin(int press_count, int press_interval_steps, int pad_delta) {
    const RapidSpinReplayResult result =
        replay_rapid_directional_spins(press_count, press_interval_steps, pad_delta, false);
    expect(result.monotonic_visual_focus, "visual focus moves monotonically in the pressed direction");
    expect(result.monotonic_actor_unwrapped_azimuth, "blended planet azimuth never reverses");
    expect(result.min_radius >= kRingPlaneMinRadius - 1.0f, "XZ radius stays above the 5100 floor");
    expect(result.min_radius < kRingPlaneRadius - 200.0f, "rapid spins pull noticeably inward");
    near(result.final_visual_radius, kRingPlaneRadius, 45.0f, "visual ring radius settles back to 6900 at rest");
    near(result.final_radius, kRingPlaneRadius, 150.0f, "blended planet radius settles near 6900 at rest");
    near(result.peak_focus_slot_travel, static_cast<float>(press_count), 0.75f,
         "visual focus completes the full multi-revolution travel for the press count");
}

void test_rapid_right_spin_monotonic_six_and_twelve() {
    for (const int interval : {1, 3, 10}) {
        assert_monotonic_rapid_spin(6, interval, pad_delta_for_screen_right());
        assert_monotonic_rapid_spin(12, interval, pad_delta_for_screen_right());
    }
}

void test_rapid_left_spin_monotonic_six_and_twelve() {
    for (const int interval : {1, 3, 10}) {
        assert_monotonic_rapid_spin(6, interval, pad_delta_for_screen_left());
        assert_monotonic_rapid_spin(12, interval, pad_delta_for_screen_left());
    }
}

bool focus_within_resting_slot_span(float focus, int slot_count) noexcept {
    return focus >= -1.0e-4f && focus <= static_cast<float>(slot_count) - 1.0e-4f;
}

void run_rapid_spins_until_settled(RingWheelSim& wheel, float& px, float& py, float& pz, int press_count, int pad_delta,
                                  int press_interval_steps) {
    start_slot0_on_ring(px, py, pz);
    int presses_remaining = press_count;
    const int max_frames = press_count * kReplayRotateAnimSteps + 1200;
    for (int step = 0; step < max_frames; ++step) {
        if (presses_remaining > 0 && step > 0 && step % press_interval_steps == 0) {
            if (pad_delta > 0) {
                wheel.press_right();
            } else {
                wheel.press_left();
            }
            presses_remaining--;
        }
        blend_slot0_frame(wheel, px, py, pz, false);
        if (presses_remaining == 0 && !wheel.animating &&
            ring_focus_fully_settled(wheel.animated, wheel.target, wheel.visual_focus)) {
            break;
        }
    }
    for (int settle = 0; settle < 900; ++settle) {
        blend_slot0_frame(wheel, px, py, pz, false);
        if (ring_focus_fully_settled(wheel.animated, wheel.target, wheel.visual_focus)) {
            break;
        }
    }
}

void assert_idle_focus_and_radius_stable_after_laps(int press_count, int pad_delta) {
    RingWheelSim wheel;
    float px = 0.0f;
    float py = 0.0f;
    float pz = 0.0f;
    run_rapid_spins_until_settled(wheel, px, py, pz, press_count, pad_delta, 1);
    expect(focus_within_resting_slot_span(wheel.animated, kReplaySlotCount), "animated focus in resting span before idle");
    expect(focus_within_resting_slot_span(wheel.target, kReplaySlotCount), "target focus in resting span before idle");
    expect(focus_within_resting_slot_span(wheel.visual_focus, kReplaySlotCount), "visual focus in resting span before idle");
    near(wheel.animated, wheel.target, 1.0e-3f, "animated matches target before idle");
    near(wheel.target, wheel.visual_focus, 1.0e-3f, "target matches visual before idle");
    near(wheel.visual_radius, kRingPlaneRadius, 2.0f, "visual radius at full ring before idle");

    for (int idle = 0; idle < 1200; ++idle) {
        wheel.step_animation();
        float tx = 0.0f;
        float ty = 0.0f;
        float tz = 0.0f;
        wheel.layout_slot0_target(tx, ty, tz);
        ring_blend_item_position_polar(tx, ty, tz, px, py, pz);
        expect(focus_within_resting_slot_span(wheel.animated, kReplaySlotCount),
               "animated focus stays in resting span during idle");
        expect(focus_within_resting_slot_span(wheel.target, kReplaySlotCount),
               "target focus stays in resting span during idle");
        expect(focus_within_resting_slot_span(wheel.visual_focus, kReplaySlotCount),
               "visual focus stays in resting span during idle");
        near(wheel.animated, wheel.target, 1.0e-3f, "animated and target stay matched during idle");
        near(wheel.target, wheel.visual_focus, 1.0e-3f, "target and visual stay matched during idle");
        near(wheel.visual_radius, kRingPlaneRadius, 2.0f, "visual radius does not pulse inward during idle");
    }
}

void test_idle_no_pulse_after_six_and_twelve_right_spins() {
    assert_idle_focus_and_radius_stable_after_laps(6, pad_delta_for_screen_right());
    assert_idle_focus_and_radius_stable_after_laps(12, pad_delta_for_screen_right());
}

void test_idle_no_pulse_after_six_and_twelve_left_spins() {
    assert_idle_focus_and_radius_stable_after_laps(6, pad_delta_for_screen_left());
    assert_idle_focus_and_radius_stable_after_laps(12, pad_delta_for_screen_left());
}

void test_legacy_clamp_reverses_during_twelve_rapid_right() {
    const RapidSpinReplayResult legacy =
        replay_rapid_directional_spins(12, 1, pad_delta_for_screen_right(), true);
    const RapidSpinReplayResult visual =
        replay_rapid_directional_spins(12, 1, pad_delta_for_screen_right(), false);
    expect(legacy.negative_actor_azimuth_steps > visual.negative_actor_azimuth_steps,
           "legacy animated layout plus cartesian clamp reverses blended planet travel more than the visual-ring fix");
    expect(visual.monotonic_visual_focus, "visual-ring polar blend keeps queued focus monotonic on rapid right spins");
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
        test_rapid_spin_cartesian_blend_without_clamp_cuts_inside_star();
        test_ring_radius_helpers_contract_with_lag();
        test_rapid_right_spin_monotonic_six_and_twelve();
        test_rapid_left_spin_monotonic_six_and_twelve();
        test_idle_no_pulse_after_six_and_twelve_right_spins();
        test_idle_no_pulse_after_six_and_twelve_left_spins();
        test_legacy_clamp_reverses_during_twelve_rapid_right();
        std::cout << "galaxy_file_select_ring_tests: passed\n";
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "galaxy_file_select_ring_tests: " << ex.what() << '\n';
        return 1;
    }
}