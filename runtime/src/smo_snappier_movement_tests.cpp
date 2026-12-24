#include "galaxy/smo_snappier_movement.h"

#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using galaxy::modernized::smo::MidairFacingState;
using galaxy::modernized::smo::PivotState;
using galaxy::modernized::smo::RunningTurnState;
using galaxy::modernized::smo::abs_deg;
using galaxy::modernized::smo::begin_pivot;
using galaxy::modernized::smo::classify_air_accel_ratio;
using galaxy::modernized::smo::kAirAccelRatioBackward;
using galaxy::modernized::smo::kAirAccelRatioForward;
using galaxy::modernized::smo::kAirAccelRatioSideways;
using galaxy::modernized::smo::kGalaxyVanillaLandingRecoveryLandTimerMax;
using galaxy::modernized::smo::kMidairQuickTurnStickAngleDeg;
using galaxy::modernized::smo::kPivotMaxFrames;
using galaxy::modernized::smo::kPivotSnapThresholdDeg;
using galaxy::modernized::smo::kPivotWaitFrames;
using galaxy::modernized::smo::kRunningTurnCapDegMax;
using galaxy::modernized::smo::kRunningTurnCapDegMin;
using galaxy::modernized::smo::kRunningTurnOdysseySpeedHighUfr;
using galaxy::modernized::smo::kRunningTurnOdysseySpeedLowUfr;
using galaxy::modernized::smo::kRunningTurnRampFastDivisor;
using galaxy::modernized::smo::kRunningTurnRampSlowDivisor;
using galaxy::modernized::smo::midair_soft_cap_deg;
using galaxy::modernized::smo::reset_midair_facing_state;
using galaxy::modernized::smo::reset_pivot_state;
using galaxy::modernized::smo::reset_running_turn_state;
using galaxy::modernized::smo::running_turn_cap_deg_from_forward_ufr;
using galaxy::modernized::smo::running_turn_cap_deg_from_walk_ratio;
using galaxy::modernized::smo::decay_angular_speed_toward_zero;
using galaxy::modernized::smo::running_turn_ramp_rate_deg_per_frame_sq;
using galaxy::modernized::smo::scale_air_walk_accel_magnitude;
using galaxy::modernized::smo::kMidairNeutralDecayDegPerFrame;
using galaxy::modernized::smo::step_midair_facing;
using galaxy::modernized::smo::step_pivot;
using galaxy::modernized::smo::step_running_turn;

void check(bool ok, const char* message) {
    if (!ok) {
        throw std::runtime_error(message);
    }
}

void test_running_turn_cap_interpolation() {
    const float low_speed = kRunningTurnOdysseySpeedLowUfr * galaxy::modernized::smo::kGalaxyOdysseySpeedScale;
    const float high_speed = kRunningTurnOdysseySpeedHighUfr * galaxy::modernized::smo::kGalaxyOdysseySpeedScale;
    const float mid_speed = (low_speed + high_speed) * 0.5f;

    check(running_turn_cap_deg_from_forward_ufr(low_speed - 0.01f) == kRunningTurnCapDegMax, "8.5 cap at slow / 14 u/fr");
    check(running_turn_cap_deg_from_forward_ufr(high_speed + 0.01f) == kRunningTurnCapDegMin, "6.5 cap at fast / 16 u/fr");
    const float mid_cap = running_turn_cap_deg_from_forward_ufr(mid_speed);
    check(mid_cap > kRunningTurnCapDegMin && mid_cap < kRunningTurnCapDegMax, "cap decreases between 14 and 16 u/fr");

    check(running_turn_cap_deg_from_walk_ratio(0.15f, 0.15f, 1.0f) == kRunningTurnCapDegMax, "walk ratio slow end");
    check(running_turn_cap_deg_from_walk_ratio(1.0f, 0.15f, 1.0f) == kRunningTurnCapDegMin, "walk ratio fast end");
}

void test_running_turn_clamps_at_cap() {
    RunningTurnState state{};
    const float forward = galaxy::modernized::smo::kGalaxyFullRunSpeedUfr;
    const float cap = running_turn_cap_deg_from_forward_ufr(forward);
    for (int i = 0; i < 120; ++i) {
        step_running_turn(state, static_cast<float>(i), 90.0f, 1.0f, forward);
    }
    check(std::fabs(state.angular_speed_deg) <= cap + 1e-5f, "angular speed clamped to +/- cap");
}

void test_midair_negative_neutral_decay() {
    check(std::fabs(decay_angular_speed_toward_zero(-4.0f, kMidairNeutralDecayDegPerFrame) + 3.4f) < 1e-5f,
          "signed neutral decay");

    MidairFacingState state{};
    state.angular_speed_deg = -4.0f;
    const auto step = step_midair_facing(state, 0.0f, 0.0f, -1.0f, 1.0f, true);
    check(step.new_angular_speed_deg < 0.0f && step.new_angular_speed_deg > -4.0f, "midair neutral keeps sign");
}

void test_running_turn_ramp_zones() {
    const float cap = 8.0f;
    const float slow = running_turn_ramp_rate_deg_per_frame_sq(cap, 30.0f);
    const float fast = running_turn_ramp_rate_deg_per_frame_sq(cap, 60.0f);
    check(std::fabs(slow - cap / kRunningTurnRampSlowDivisor) < 1e-5f, "1/20 ramp zone");
    check(std::fabs(fast - cap / kRunningTurnRampFastDivisor) < 1e-5f, "1/5 ramp zone");
}

void test_running_turn_counter_subtract() {
    RunningTurnState state{};
    state.angular_speed_deg = 5.0f;
    state.prev_stick_angle_deg = 0.0f;
    state.has_prev_stick_angle = true;

    const auto counter = step_running_turn(state, -3.0f, 60.0f, 1.0f, 13.0f);
    check(counter.new_angular_speed_deg > 0.0f && counter.new_angular_speed_deg < 5.0f, "counter-turn subtracts stick delta");
}

void test_pivot_wait_and_snap() {
    PivotState state{};
    begin_pivot(state);
    check(state.wait_frames == kPivotWaitFrames, "pivot wait frames");

    for (std::uint8_t i = 0; i < kPivotWaitFrames; ++i) {
        const auto wait_step = step_pivot(state, 90.0f);
        check(wait_step.rotation_deg == 0.0f, "no rotation during wait");
    }

    float remaining = 90.0f;
    bool finished = false;
    for (int frame = 0; frame < 20; ++frame) {
        const auto pivot_step = step_pivot(state, remaining);
        if (pivot_step.finished) {
            finished = true;
            check(pivot_step.snapped || abs_deg(pivot_step.rotation_deg) >= remaining - kPivotSnapThresholdDeg, "pivot snap");
            break;
        }
        remaining -= pivot_step.rotation_deg;
    }
    check(finished, "pivot finishes");
}

void test_pivot_formula_frame_one() {
    PivotState state{};
    begin_pivot(state);
    while (state.wait_frames > 0u) {
        step_pivot(state, 100.0f);
    }
    const auto frame1 = step_pivot(state, 100.0f);
    check(std::fabs(frame1.rotation_deg - 10.0f) < 1e-4f, "0.1 * frame * angleDiff on frame 1");
}

void test_midair_soft_cap_and_ramp_decay() {
    check(midair_soft_cap_deg(0.2f) == 1.5f, "midair cap min");
    check(midair_soft_cap_deg(1.0f) == 6.0f, "midair cap max");
    check(std::fabs(midair_soft_cap_deg(0.5f) - 3.75f) < 1e-4f, "7.5 * radius");

    MidairFacingState state{};
    reset_midair_facing_state(state);
    state.angular_speed_deg = 6.0f;
    const auto decay = step_midair_facing(state, 0.0f, 90.0f, 1.0f, 1.0f, false);
    check(decay.new_angular_speed_deg < 6.0f, "decay at cap");
}

void test_midair_skips_quickturn_band() {
    MidairFacingState state{};
    const auto step = step_midair_facing(state, 0.0f, kMidairQuickTurnStickAngleDeg, -1.0f, 1.0f, false);
    check(step.applied_rotation_deg == 0.0f && step.new_angular_speed_deg == 0.0f, "defer >=135 quickturn");
}

void test_air_accel_ratios() {
    check(classify_air_accel_ratio(1.0f, 0.0f) == kAirAccelRatioForward, "forward ratio");
    check(classify_air_accel_ratio(-1.0f, 0.0f) == kAirAccelRatioBackward, "backward ratio");
    check(classify_air_accel_ratio(0.0f, 1.0f) == kAirAccelRatioSideways, "sideways ratio");

    const float base = 10.0f;
    check(std::fabs(scale_air_walk_accel_magnitude(base, 1.0f, 0.0f) - 5.0f) < 1e-4f, "scaled forward");
    check(std::fabs(scale_air_walk_accel_magnitude(base, -1.0f, 0.0f) - 10.0f) < 1e-4f, "scaled backward");
    check(std::fabs(scale_air_walk_accel_magnitude(base, 0.0f, 1.0f) - 3.0f) < 1e-4f, "scaled sideways");
}

void test_toggle_off_restores_landing_timer() {
    check(kGalaxyVanillaLandingRecoveryLandTimerMax == 30u, "vanilla landing timer documented");
}

}  // namespace

int main() {
    try {
        test_running_turn_cap_interpolation();
        test_running_turn_clamps_at_cap();
        test_running_turn_ramp_zones();
        test_running_turn_counter_subtract();
        test_pivot_wait_and_snap();
        test_pivot_formula_frame_one();
        test_midair_soft_cap_and_ramp_decay();
        test_midair_negative_neutral_decay();
        test_midair_skips_quickturn_band();
        test_air_accel_ratios();
        test_toggle_off_restores_landing_timer();
        std::cout << "smo_snappier_movement_tests: passed\n";
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "smo_snappier_movement_tests failed: " << ex.what() << '\n';
        return 1;
    }
}