#include "galaxy/odyssey_quick_turnaround.h"

#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using galaxy::modernized::OdysseyGroundBrakePhase;
using galaxy::modernized::OdysseyGroundBrakeState;
using galaxy::modernized::OdysseyGroundBrakeStepInput;
using galaxy::modernized::OdysseyMidairQuickturnState;
using galaxy::modernized::kSmoBrakeAngleThresholdDeg;
using galaxy::modernized::kSmoBrakeDecelerationOverNormalRunRatio;
using galaxy::modernized::kSmoBrakeOnSpeedRate;
using galaxy::modernized::kSmoBrakeTurnStartFrame;
using galaxy::modernized::kSmoMidairQuickturnAngleThresholdDeg;
using galaxy::modernized::kSmoMidairQuickturnContinuationMinDeg;
using galaxy::modernized::kSmoMidairQuickturnDegreesPerFrame;
using galaxy::modernized::kSmoNeutralBrakeStopFrames;
using galaxy::modernized::kSmoTurnResumeAfterFlipFrames;
using galaxy::modernized::odyssey_apply_brake_deceleration;
using galaxy::modernized::odyssey_brake_deceleration_normalized;
using galaxy::modernized::odyssey_braking_angle_exceeded;
using galaxy::modernized::odyssey_frames_to_stop_from_full_run;
using galaxy::modernized::odyssey_ground_brake_entry_allowed;
using galaxy::modernized::odyssey_midair_quickturn_angle_exceeded;
using galaxy::modernized::odyssey_midair_quickturn_rotation_deg;
using galaxy::modernized::reset_odyssey_ground_brake;
using galaxy::modernized::reset_odyssey_midair_quickturn;
using galaxy::modernized::step_odyssey_ground_brake;

void check(bool ok, const char* message) {
    if (!ok) {
        throw std::runtime_error(message);
    }
}

void test_braking_threshold() {
    check(!odyssey_braking_angle_exceeded(kSmoBrakeAngleThresholdDeg - 0.1f), "just below braking threshold");
    check(odyssey_braking_angle_exceeded(kSmoBrakeAngleThresholdDeg), "at braking threshold");
    check(odyssey_braking_angle_exceeded(180.0f), "180° over braking threshold");
}

void test_proportional_deceleration() {
    check(std::fabs(kSmoBrakeDecelerationOverNormalRunRatio - 0.1f) < 1.0e-6f, "Odyssey 1.4/14 ratio documented");
    check(std::fabs(odyssey_brake_deceleration_normalized() - (1.0f / static_cast<float>(kSmoNeutralBrakeStopFrames))) <
              1.0e-6f,
          "normalized decel matches tuned stop frames");
    float speed = 1.0f;
    std::uint8_t frames = 0u;
    while (speed > 0.0f && frames < 32u) {
        speed = odyssey_apply_brake_deceleration(speed);
        ++frames;
    }
    check(frames >= kSmoNeutralBrakeStopFrames && frames <= kSmoNeutralBrakeStopFrames + 1u,
          "stop frame count matches tuned neutral brake");
    check(odyssey_frames_to_stop_from_full_run() == kSmoNeutralBrakeStopFrames, "frames_to_stop helper matches tuned stop");
}

void test_turn_timing_and_resume() {
    OdysseyGroundBrakeState state{};
    OdysseyGroundBrakeStepInput input{};
    input.stick_active = true;
    input.stick_vs_facing_deg = 170.0f;
    input.stick_back_relative_to_facing = true;
    input.walk_speed = 1.0f;
    input.min_walk_speed = 0.25f;
    input.movement_ok = true;
    input.entry_allowed = true;

    bool saw_flip = false;
    bool saw_resume = false;
    std::uint8_t turn_flipped_frames = 0u;
    for (int frame = 0; frame < 40; ++frame) {
        input.walk_speed = state.phase == OdysseyGroundBrakePhase::Idle ? 1.0f : input.walk_speed;
        const OdysseyGroundBrakePhase phase_before = state.phase;
        const auto result = step_odyssey_ground_brake(state, input);
        if (result.instant_flip_front) {
            check(state.phase == OdysseyGroundBrakePhase::TurnFlipped, "flip enters TurnFlipped phase");
            check(frame >= static_cast<int>(kSmoBrakeTurnStartFrame), "flip on or after brake turn start frame");
            saw_flip = true;
            input.walk_speed = result.walk_speed;
            continue;
        }
        if (phase_before == OdysseyGroundBrakePhase::TurnFlipped && result.active) {
            ++turn_flipped_frames;
        }
        if (result.resume_running) {
            saw_resume = true;
            check(std::fabs(result.walk_speed - kSmoBrakeOnSpeedRate) < 1.0e-5f, "resume at BrakeOnSpeedRate");
            check(turn_flipped_frames == kSmoTurnResumeAfterFlipFrames, "TurnFlipped phase lasts exactly 13 frames");
            break;
        }
        input.walk_speed = result.walk_speed;
    }

    check(saw_flip, "180° flip occurred while holding back");
    check(saw_resume, "running resumed after turn");
}

void test_midair_quickturn() {
    check(!odyssey_midair_quickturn_angle_exceeded(134.0f), "134° below midair threshold");
    check(odyssey_midair_quickturn_angle_exceeded(135.0f), "135° at midair threshold");

    OdysseyMidairQuickturnState state{};
    const float first = odyssey_midair_quickturn_rotation_deg(state, true, 160.0f, 1.0f, false);
    check(std::fabs(first - kSmoMidairQuickturnDegreesPerFrame) < 1.0e-5f, "midair quickturn deg/frame on threshold exceed");

    const float cont = odyssey_midair_quickturn_rotation_deg(state, true, 120.0f, 1.0f, false);
    check(std::fabs(cont - kSmoMidairQuickturnDegreesPerFrame) < 1.0e-5f,
          "continuation while prior rotation exceeded 3°");
    check(kSmoMidairQuickturnContinuationMinDeg == 3.0f, "continuation min degrees documented");
}

void test_midair_180_finishes_and_neutral_stops() {
    OdysseyMidairQuickturnState state{};
    float remaining = 180.0f;
    float total_rotated = 0.0f;
    int max_frames = 32;
    while (remaining > 0.5f && max_frames-- > 0) {
        const float step = odyssey_midair_quickturn_rotation_deg(state, true, remaining, 1.0f, false);
        if (step == 0.0f) {
            break;
        }
        total_rotated += std::fabs(step);
        remaining -= std::fabs(step);
    }
    check(remaining <= 0.5f, "180° quickturn reaches alignment");
    check(total_rotated <= 180.0f + 0.5f, "quickturn does not overshoot stick bearing");
    check(odyssey_midair_quickturn_rotation_deg(state, true, remaining, 1.0f, false) == 0.0f, "no rotation once aligned");
    check(state.rotation_sign == 0, "quickturn state cleared when aligned");

    reset_odyssey_midair_quickturn(state);
    (void)odyssey_midair_quickturn_rotation_deg(state, true, 180.0f, 1.0f, false);
    check(odyssey_midair_quickturn_rotation_deg(state, true, 180.0f, 0.0f, true) == 0.0f, "neutral stick stops quickturn");
    check(state.rotation_sign == 0, "quickturn state cleared on neutral stick");
}

void test_midair_exact_180_zero_cross() {
    OdysseyMidairQuickturnState state{};
    const float start =
        odyssey_midair_quickturn_rotation_deg(state, true, 180.0f, 0.0f, false);
    check(std::fabs(start - kSmoMidairQuickturnDegreesPerFrame) < 1.0e-5f, "exact 180° with zero cross starts quickturn");
    check(state.rotation_sign == 1, "default tiebreak rotation is clockwise when cross is zero");

    reset_odyssey_midair_quickturn(state);
    (void)odyssey_midair_quickturn_rotation_deg(state, true, 180.0f, 0.0f, false);
    state.rotation_sign = -1;
    const float keep = odyssey_midair_quickturn_rotation_deg(state, true, 180.0f, 0.0f, false);
    check(keep < 0.0f, "zero cross keeps existing rotation sign");

    reset_odyssey_midair_quickturn(state);
    (void)odyssey_midair_quickturn_rotation_deg(state, true, 180.0f, 0.0f, false);
    check(odyssey_midair_quickturn_rotation_deg(state, true, 180.0f, 0.0f, true) == 0.0f,
          "zero cross with neutral stick does not quickturn");
    check(state.rotation_sign == 0, "neutral stick clears state after active quickturn");
}

void test_ground_brake_no_reflip_ping_pong_at_low_speed() {
    OdysseyGroundBrakeState state{};
    OdysseyGroundBrakeStepInput input{};
    input.stick_active = true;
    input.stick_vs_facing_deg = 175.0f;
    input.stick_back_relative_to_facing = true;
    input.walk_speed = 0.0f;
    input.min_walk_speed = 0.25f;
    input.movement_ok = true;
    input.entry_allowed = true;

    std::uint8_t flip_count = 0u;
    for (int frame = 0; frame < 120; ++frame) {
        const auto result = step_odyssey_ground_brake(state, input);
        if (result.instant_flip_front) {
            ++flip_count;
        }
        input.walk_speed = result.walk_speed;
    }
    check(flip_count == 0u, "no ground flip when walk speed stays below slip threshold");
}

void test_ground_brake_single_flip_with_lockout() {
    OdysseyGroundBrakeState state{};
    OdysseyGroundBrakeStepInput input{};
    input.stick_active = true;
    input.stick_vs_facing_deg = 175.0f;
    input.stick_back_relative_to_facing = true;
    input.walk_speed = 1.0f;
    input.min_walk_speed = 0.25f;
    input.movement_ok = true;
    input.entry_allowed = true;

    std::uint8_t flip_count = 0u;
  bool finished = false;
    for (int frame = 0; frame < 80 && !finished; ++frame) {
        const auto result = step_odyssey_ground_brake(state, input);
        if (result.instant_flip_front) {
            ++flip_count;
        }
        if (result.resume_running) {
            finished = true;
        }
        input.walk_speed = result.walk_speed;
        input.stick_vs_facing_deg = 175.0f;
    }

    check(flip_count == 1u, "exactly one 180 flip per braking gesture");
    check(finished, "resume completes");

    flip_count = 0u;
    input.walk_speed = 1.0f;
    for (int frame = 0; frame < static_cast<int>(kSmoTurnResumeAfterFlipFrames) + 5; ++frame) {
        const auto result = step_odyssey_ground_brake(state, input);
        if (result.instant_flip_front) {
            ++flip_count;
        }
        input.walk_speed = result.walk_speed;
    }
    check(flip_count == 0u, "post-flip lockout blocks immediate re-flip while stick still opposed");
}

void test_midpoint_quickturn_rate() {
    check(std::fabs(kSmoMidairQuickturnDegreesPerFrame - 23.75f) < 1.0e-5f, "midair quickturn deg/frame midpoint");
    check(kSmoBrakeTurnStartFrame == 8u, "brake turn start frame midpoint");
    check(kSmoTurnResumeAfterFlipFrames == 10u, "turn resume frame midpoint");
    check(kSmoNeutralBrakeStopFrames == 13u, "neutral stop frame midpoint");
}

void test_toggle_off_vanilla_path_helpers() {
    check(!odyssey_ground_brake_entry_allowed(false, true, false), "toggle off skips odyssey entry helper");
    OdysseyGroundBrakeState state{};
    reset_odyssey_ground_brake(state);
    check(state.phase == OdysseyGroundBrakePhase::Idle, "reset leaves idle phase");
}

}  // namespace

int main() {
    try {
        test_braking_threshold();
        test_proportional_deceleration();
        test_turn_timing_and_resume();
        test_midair_quickturn();
        test_midair_180_finishes_and_neutral_stops();
        test_midair_exact_180_zero_cross();
        test_ground_brake_no_reflip_ping_pong_at_low_speed();
        test_ground_brake_single_flip_with_lockout();
        test_midpoint_quickturn_rate();
        test_toggle_off_vanilla_path_helpers();
        std::cout << "nebula_modernized_odyssey_quick_turnaround_tests: passed\n";
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "nebula_modernized_odyssey_quick_turnaround_tests: " << ex.what() << '\n';
        return 1;
    }
}