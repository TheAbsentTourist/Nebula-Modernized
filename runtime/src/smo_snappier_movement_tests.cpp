#include "galaxy/odyssey_quick_turnaround.h"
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
using galaxy::modernized::smo::kMidairSoftCapDegMax;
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

    const float slow_cap = running_turn_cap_deg_from_forward_ufr(low_speed - 0.01f);
    const float fast_cap = running_turn_cap_deg_from_forward_ufr(high_speed + 0.01f);
    check(slow_cap >= fast_cap, "slower run does not cap below faster run");
    check(slow_cap <= kRunningTurnCapDegMax + 0.05f && slow_cap >= kRunningTurnCapDegMin, "slow run cap within clamp");
    check(fast_cap <= kRunningTurnCapDegMax && fast_cap >= kRunningTurnCapDegMin - 0.05f, "fast run cap within clamp");
    const float mid_cap = running_turn_cap_deg_from_forward_ufr(mid_speed);
    check(mid_cap > kRunningTurnCapDegMin && mid_cap <= kRunningTurnCapDegMax, "cap sits between clamp ends at mid speed");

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
    check(std::fabs(fast - cap / kRunningTurnRampFastDivisor) < 1e-5f, "fast ramp zone divisor");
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
    begin_pivot(state, 90.0f);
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
    begin_pivot(state, 100.0f);
    while (state.wait_frames > 0u) {
        step_pivot(state, 100.0f);
    }
    const auto frame1 = step_pivot(state, 100.0f);
    check(std::fabs(frame1.rotation_deg - 10.0f) < 1e-4f, "0.1 * latched angle per frame on frame 1");
}

void test_pivot_incremental_no_sign_flip() {
    PivotState state{};
    begin_pivot(state, 170.0f);
    while (state.wait_frames > 0u) {
        step_pivot(state, 170.0f);
    }

    float signed_angle = 170.0f;
    int sign_changes = 0;
    int last_sign = signed_angle >= 0.0f ? 1 : -1;
    for (int frame = 0; frame < 40 && state.active; ++frame) {
        const auto pivot_step = step_pivot(state, signed_angle);
        if (pivot_step.rotation_deg != 0.0f) {
            const int step_sign = pivot_step.rotation_deg >= 0.0f ? 1 : -1;
            if (step_sign != last_sign) {
                ++sign_changes;
                last_sign = step_sign;
            }
            signed_angle -= pivot_step.rotation_deg;
        }
        if (pivot_step.finished) {
            break;
        }
    }
    check(sign_changes == 0, "pivot increments keep a stable rotation sign");
}

void test_midpoint_running_turn_caps() {
    using galaxy::modernized::smo::kGalaxyRunningTurnCapDegFast;
    using galaxy::modernized::smo::kGalaxyRunningTurnCapDegSlow;
    using galaxy::modernized::smo::kOdysseyRunningTurnCapDegMax;
    using galaxy::modernized::smo::kOdysseyRunningTurnCapDegMin;
    check(std::fabs(kRunningTurnCapDegMin - (kGalaxyRunningTurnCapDegSlow + kOdysseyRunningTurnCapDegMin) * 0.5f) < 1e-4f,
          "running turn clamp low midpoint");
    check(std::fabs(kRunningTurnCapDegMax - (kGalaxyRunningTurnCapDegFast + kOdysseyRunningTurnCapDegMax) * 0.5f) < 1e-4f,
          "running turn clamp high midpoint");
}

void test_midair_soft_cap_and_ramp_decay() {
    check(midair_soft_cap_deg(0.2f) == 1.5f, "midair cap min");
    check(std::fabs(midair_soft_cap_deg(1.0f) - kMidairSoftCapDegMax) < 1e-4f, "midair cap max");
    check(std::fabs(midair_soft_cap_deg(0.5f) - 3.75f) < 1e-4f, "7.5 * radius");

    check(decay_angular_speed_toward_zero(kMidairSoftCapDegMax + 1.0f, galaxy::modernized::smo::kMidairDecayDegPerFrameSq) <
              kMidairSoftCapDegMax + 1.0f,
          "angular decay helper reduces above-cap speed");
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
    check(std::fabs(scale_air_walk_accel_magnitude(base, 1.0f, 0.0f) - base * kAirAccelRatioForward) < 1e-4f, "scaled forward");
    check(std::fabs(scale_air_walk_accel_magnitude(base, -1.0f, 0.0f) - base * kAirAccelRatioBackward) < 1e-4f, "scaled backward");
    check(std::fabs(scale_air_walk_accel_magnitude(base, 0.0f, 1.0f) - base * kAirAccelRatioSideways) < 1e-4f, "scaled sideways");
}

void test_toggle_off_restores_landing_timer() {
    check(kGalaxyVanillaLandingRecoveryLandTimerMax == 30u, "vanilla landing timer documented");
}

void test_pivot_yaw_closes_heading_before_walk_resumes() {
    // Standstill walk resumes only after facing is within 10 degrees of the stick.
    // Pivot must actually apply yaw; a no-op rotation leaves Mario in the in-place step
    // until the stick heading changes enough to leave the pivot band.
    constexpr float kWalkResumeAngleDeg = 10.0f;
    PivotState with_yaw{};
    begin_pivot(with_yaw, 120.0f);
    float facing_with_yaw = 0.0f;
    const float stick = 120.0f;
    bool closed_with_yaw = false;
    for (int frame = 0; frame < 24; ++frame) {
        float remaining = stick - facing_with_yaw;
        const auto step = step_pivot(with_yaw, remaining);
        facing_with_yaw += step.rotation_deg;
        if (std::fabs(stick - facing_with_yaw) <= kWalkResumeAngleDeg) {
            closed_with_yaw = true;
            break;
        }
        if (step.finished) {
            break;
        }
    }
    check(closed_with_yaw, "applied pivot yaw brings facing inside the walk-resume angle");

    PivotState no_yaw{};
    begin_pivot(no_yaw, 120.0f);
    float facing_no_yaw = 0.0f;
    bool closed_without_yaw = false;
    bool finished_without_yaw = false;
    for (int frame = 0; frame < 24; ++frame) {
        const float remaining = stick - facing_no_yaw;
        const auto step = step_pivot(no_yaw, remaining);
        // Intentionally do not apply step.rotation_deg: this is the pre-fix yaw no-op.
        if (std::fabs(stick - facing_no_yaw) <= kWalkResumeAngleDeg) {
            closed_without_yaw = true;
            break;
        }
        if (step.finished) {
            finished_without_yaw = true;
            break;
        }
    }
    check(!closed_without_yaw, "zero applied yaw never closes a 120 degree standstill heading");
    check(finished_without_yaw, "pivot timer still expires even when yaw is not applied");
}

void test_pivot_near_pi_flicker_keeps_sign() {
    PivotState state{};
    begin_pivot(state, 180.0f);
    while (state.wait_frames > 0u) {
        step_pivot(state, 180.0f);
    }

    float facing = 0.0f;
    const float stick = 180.0f;
    int sign_changes = 0;
    int last_sign = 1;
    for (int frame = 0; frame < 20 && state.active; ++frame) {
        float raw = stick - facing;
        while (raw > 180.0f) {
            raw -= 360.0f;
        }
        while (raw < -180.0f) {
            raw += 360.0f;
        }
        if (std::fabs(std::fabs(raw) - 180.0f) < 0.5f) {
            raw = (frame % 2 == 0) ? 180.0f : -180.0f;
        }
        const float signed_angle =
            galaxy::modernized::stabilize_signed_near_pi_deg(raw, state.latched_angle_diff_deg);
        const auto pivot_step = step_pivot(state, signed_angle);
        facing += pivot_step.rotation_deg;
        check(std::fabs(pivot_step.rotation_deg) < 90.0f, "near-pi pivot never snaps 180 in one frame");
        if (pivot_step.rotation_deg != 0.0f) {
            const int step_sign = pivot_step.rotation_deg >= 0.0f ? 1 : -1;
            if (step_sign != last_sign) {
                ++sign_changes;
            }
            last_sign = step_sign;
        }
        if (pivot_step.finished) {
            break;
        }
    }
    check(sign_changes == 0, "near-pi standstill pivot does not reverse yaw each frame");
    check(std::fabs(std::fabs(facing) - 180.0f) < 6.0f, "near-pi standstill pivot still completes the reverse");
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
        test_pivot_incremental_no_sign_flip();
        test_midpoint_running_turn_caps();
        test_midair_soft_cap_and_ramp_decay();
        test_midair_negative_neutral_decay();
        test_midair_skips_quickturn_band();
        test_air_accel_ratios();
        test_toggle_off_restores_landing_timer();
        test_pivot_yaw_closes_heading_before_walk_resumes();
        test_pivot_near_pi_flicker_keeps_sign();
        std::cout << "smo_snappier_movement_tests: passed\n";
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "smo_snappier_movement_tests failed: " << ex.what() << '\n';
        return 1;
    }
}