#pragma once

// Super Mario Odyssey braking, 180° ground turn, and midair quickturn helpers.
// Frame counts, angles, and ratios match PlayerConst / smo.wiki unless noted as Galaxy-scaled.
// https://smo.wiki/Braking https://smo.wiki/Quickturn https://pastebin.com/raRJaE8a

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace galaxy::modernized {

// smo.wiki Braking — stick at least this many degrees off facing (or neutral while stopping).
inline constexpr float kSmoBrakeAngleThresholdDeg = 95.0f;
// smo.wiki — neutral-stick release braking duration from normal run.
inline constexpr std::uint8_t kSmoNeutralBrakeStopFrames = 11u;
// smo.wiki — deceleration while braking (Odyssey horizontal units per frame per frame).
inline constexpr float kSmoBrakeDecelerationPerFrame = 1.4f;
// PlayerConst::mNormalMaxSpeed
inline constexpr float kSmoNormalRunningSpeed = 14.0f;

// PlayerConst ground turn while braking (stick held opposite).
inline constexpr std::uint8_t kSmoBrakeTurnStartFrame = 5u;
// PlayerConst::mBrakeOnSpeedRate
inline constexpr float kSmoBrakeOnSpeedRate = 0.5f;
// PlayerConst::mBrakeOnCounterBorder
inline constexpr std::uint8_t kSmoBrakeOnCounterBorder = 10u;
// smo.wiki — frames after the instant 180° flip before running resumes opposite.
inline constexpr std::uint8_t kSmoTurnResumeAfterFlipFrames = 13u;
// PlayerConst::mRoundBrakeFrame
inline constexpr std::uint8_t kSmoRoundBrakeFrame = 20u;
// PlayerConst::mRoundFastDegree
inline constexpr float kSmoRoundFastDegree = 45.0f;

// PlayerConst::mJumpTurnAngleFast / mJumpTurnAngleFastLimit (midair quickturn).
inline constexpr float kSmoMidairQuickturnAngleThresholdDeg = 135.0f;
inline constexpr float kSmoMidairQuickturnDegreesPerFrame = 25.0f;
inline constexpr float kSmoMidairQuickturnAlignedThresholdDeg = 0.5f;
// smo.wiki revolving quickturn — prior rotation in the same direction above this continues at 25°/frame.
inline constexpr float kSmoMidairQuickturnContinuationMinDeg = 3.0f;
// PlayerConst::mJumpTurnAccelFrameFast — angular slowdown when within threshold (revolving tail).
inline constexpr float kSmoMidairQuickturnAngularSlowdownDegPerFrameSq = 2.5f;

inline constexpr float kPi = 3.14159265f;
inline constexpr float kDegToRad = kPi / 180.0f;

inline float degrees_to_radians(float degrees) { return degrees * kDegToRad; }

// Raw Odyssey ratio (1.4 / 14): ~10 frames from full normalized run if applied verbatim.
inline constexpr float kSmoBrakeDecelerationOverNormalRunRatio =
    kSmoBrakeDecelerationPerFrame / kSmoNormalRunningSpeed;

// Galaxy gameplay decel: smo.wiki documents an 11-frame neutral stop from normal run — use 1/11 so
// tests and simulation match that frame count deterministically (not ceil(1 / (1.4/14)) == 10).
inline float odyssey_brake_deceleration_normalized() {
    return 1.0f / static_cast<float>(kSmoNeutralBrakeStopFrames);
}

inline bool odyssey_braking_angle_exceeded(float stick_vs_facing_deg) {
    return stick_vs_facing_deg >= kSmoBrakeAngleThresholdDeg;
}

inline bool odyssey_midair_quickturn_angle_exceeded(float stick_vs_facing_deg) {
    return stick_vs_facing_deg >= kSmoMidairQuickturnAngleThresholdDeg;
}

// External hooks — circle-spin and future overrides call these without touching Mario.
inline bool odyssey_ground_brake_entry_allowed(bool feature_enabled, bool movement_ok, bool circle_spin_blocks) {
    return feature_enabled && movement_ok && !circle_spin_blocks;
}

inline bool odyssey_should_begin_ground_brake(bool stick_active, float stick_vs_facing_deg, bool requesting_stop,
                                              float walk_speed, float min_walk_speed) {
    if (walk_speed <= min_walk_speed) {
        return false;
    }
    if (!stick_active && requesting_stop) {
        return true;
    }
    if (stick_active && odyssey_braking_angle_exceeded(stick_vs_facing_deg)) {
        return true;
    }
    return false;
}

inline bool odyssey_stick_holds_turn(float stick_vs_facing_deg, bool stick_back_relative_to_facing) {
    return stick_back_relative_to_facing && odyssey_braking_angle_exceeded(stick_vs_facing_deg);
}

inline float odyssey_apply_brake_deceleration(float normalized_walk_speed) {
    const float decel = odyssey_brake_deceleration_normalized();
    return std::max(0.0f, normalized_walk_speed - decel);
}

inline std::uint8_t odyssey_frames_to_stop_from_full_run() {
    const float decel = odyssey_brake_deceleration_normalized();
    if (decel <= 0.0f) {
        return 0u;
    }
    return static_cast<std::uint8_t>(std::ceil(1.0f / decel));
}

enum class OdysseyGroundBrakePhase : std::uint8_t {
    Idle = 0,
    Braking,
    TurnFlipped,
};

struct OdysseyGroundBrakeState {
    OdysseyGroundBrakePhase phase = OdysseyGroundBrakePhase::Idle;
    std::uint8_t phaseFrame = 0u;
    float entrySpeed = 0.0f;
    float turnResumeSpeed = 0.0f;
};

struct OdysseyGroundBrakeStepInput {
    bool stick_active = false;
    float stick_vs_facing_deg = 0.0f;
    bool stick_back_relative_to_facing = false;
    bool requesting_stop = false;
    float walk_speed = 0.0f;
    float min_walk_speed = 0.0f;
    bool movement_ok = true;
    bool entry_allowed = true;
};

struct OdysseyGroundBrakeStepResult {
    bool active = false;
    bool begin_turn_brake_anim = false;
    bool play_brake_effect = false;
    bool instant_flip_front = false;
    bool resume_running = false;
    float walk_speed = 0.0f;
    bool clear_galaxy_turn_ready = false;
    bool suppress_galaxy_turn_slip = false;
};

inline void reset_odyssey_ground_brake(OdysseyGroundBrakeState& state) {
    state.phase = OdysseyGroundBrakePhase::Idle;
    state.phaseFrame = 0u;
    state.entrySpeed = 0.0f;
    state.turnResumeSpeed = 0.0f;
}

inline OdysseyGroundBrakeStepResult step_odyssey_ground_brake(OdysseyGroundBrakeState& state,
                                                              const OdysseyGroundBrakeStepInput& input) {
    OdysseyGroundBrakeStepResult result{};
    result.walk_speed = input.walk_speed;

    if (!input.entry_allowed || !input.movement_ok) {
        reset_odyssey_ground_brake(state);
        return result;
    }

    const bool hold_turn = odyssey_stick_holds_turn(input.stick_vs_facing_deg, input.stick_back_relative_to_facing);

    if (state.phase == OdysseyGroundBrakePhase::Idle) {
        if (!odyssey_should_begin_ground_brake(input.stick_active, input.stick_vs_facing_deg, input.requesting_stop,
                                               input.walk_speed, input.min_walk_speed)) {
            return result;
        }
        state.phase = OdysseyGroundBrakePhase::Braking;
        state.phaseFrame = 0u;
        state.entrySpeed = input.walk_speed;
        state.turnResumeSpeed = std::max(input.min_walk_speed, state.entrySpeed * kSmoBrakeOnSpeedRate);
        result.begin_turn_brake_anim = true;
        result.play_brake_effect = true;
        result.clear_galaxy_turn_ready = true;
        result.suppress_galaxy_turn_slip = true;
    }

    result.active = true;
    result.suppress_galaxy_turn_slip = true;
    result.clear_galaxy_turn_ready = true;

    if (state.phase == OdysseyGroundBrakePhase::Braking) {
        result.walk_speed = odyssey_apply_brake_deceleration(input.walk_speed);

        if (hold_turn && state.phaseFrame >= kSmoBrakeTurnStartFrame &&
            state.phaseFrame < kSmoBrakeOnCounterBorder) {
            state.phase = OdysseyGroundBrakePhase::TurnFlipped;
            state.phaseFrame = 0u;
            result.instant_flip_front = true;
            result.walk_speed = 0.0f;
            return result;
        } else if (!hold_turn && !input.stick_active && state.phaseFrame + 1u >= kSmoNeutralBrakeStopFrames) {
            result.walk_speed = 0.0f;
            reset_odyssey_ground_brake(state);
            return result;
        } else if (!hold_turn && result.walk_speed <= input.min_walk_speed) {
            result.walk_speed = 0.0f;
            reset_odyssey_ground_brake(state);
            return result;
        }

        state.phaseFrame = static_cast<std::uint8_t>(state.phaseFrame + 1u);
        if (state.phaseFrame > kSmoRoundBrakeFrame) {
            result.walk_speed = 0.0f;
            reset_odyssey_ground_brake(state);
        }
        return result;
    }

    if (state.phase == OdysseyGroundBrakePhase::TurnFlipped) {
        result.walk_speed = 0.0f;
        result.instant_flip_front = false;
        if (state.phaseFrame + 1u >= kSmoTurnResumeAfterFlipFrames) {
            result.resume_running = true;
            result.walk_speed = state.turnResumeSpeed;
            reset_odyssey_ground_brake(state);
            return result;
        }
        state.phaseFrame = static_cast<std::uint8_t>(state.phaseFrame + 1u);
        return result;
    }

    return result;
}

struct OdysseyMidairQuickturnState {
    std::int8_t rotation_sign = 0;
    float rotated_this_frame_deg = 0.0f;
};

inline void reset_odyssey_midair_quickturn(OdysseyMidairQuickturnState& state) {
    state.rotation_sign = 0;
    state.rotated_this_frame_deg = 0.0f;
}

inline float odyssey_midair_quickturn_step_clamped(float stick_vs_facing_deg, float step_deg) {
    return std::min(step_deg, stick_vs_facing_deg);
}

inline std::int8_t odyssey_midair_quickturn_desired_sign(OdysseyMidairQuickturnState& state, float stick_cross_sign,
                                                        float stick_vs_facing_deg, bool stick_neutral) {
    if (stick_neutral) {
        return 0;
    }
    if (stick_cross_sign > 0.0f) {
        return 1;
    }
    if (stick_cross_sign < 0.0f) {
        return -1;
    }
    // WASD straight back: stick on but front×moveDir cross is zero — pick a stable spin axis.
    if (odyssey_midair_quickturn_angle_exceeded(stick_vs_facing_deg)) {
        return state.rotation_sign != 0 ? state.rotation_sign : 1;
    }
    return 0;
}

inline float odyssey_midair_quickturn_rotation_deg(OdysseyMidairQuickturnState& state, bool feature_enabled,
                                                   float stick_vs_facing_deg, float stick_cross_sign, bool stick_neutral) {
    if (!feature_enabled) {
        reset_odyssey_midair_quickturn(state);
        return 0.0f;
    }

    if (stick_neutral) {
        reset_odyssey_midair_quickturn(state);
        return 0.0f;
    }

    if (stick_vs_facing_deg <= kSmoMidairQuickturnAlignedThresholdDeg) {
        reset_odyssey_midair_quickturn(state);
        return 0.0f;
    }

    const std::int8_t desired_sign =
        odyssey_midair_quickturn_desired_sign(state, stick_cross_sign, stick_vs_facing_deg, stick_neutral);
    if (desired_sign == 0) {
        reset_odyssey_midair_quickturn(state);
        return 0.0f;
    }

    const bool over_threshold = odyssey_midair_quickturn_angle_exceeded(stick_vs_facing_deg);

    if (over_threshold) {
        state.rotation_sign = desired_sign;
        const float step = odyssey_midair_quickturn_step_clamped(stick_vs_facing_deg, kSmoMidairQuickturnDegreesPerFrame);
        state.rotated_this_frame_deg = step;
        return static_cast<float>(desired_sign) * step;
    }

    if (state.rotation_sign != 0 && state.rotated_this_frame_deg > kSmoMidairQuickturnContinuationMinDeg &&
        desired_sign == state.rotation_sign) {
        const float step = odyssey_midair_quickturn_step_clamped(stick_vs_facing_deg, kSmoMidairQuickturnDegreesPerFrame);
        if (step <= kSmoMidairQuickturnAlignedThresholdDeg) {
            reset_odyssey_midair_quickturn(state);
            return 0.0f;
        }
        state.rotated_this_frame_deg = step;
        return static_cast<float>(state.rotation_sign) * step;
    }

    if (state.rotation_sign != 0) {
        float speed = state.rotated_this_frame_deg;
        speed = std::max(0.0f, speed - kSmoMidairQuickturnAngularSlowdownDegPerFrameSq);
        if (speed <= kSmoMidairQuickturnAlignedThresholdDeg) {
            reset_odyssey_midair_quickturn(state);
            return 0.0f;
        }
        const float step = odyssey_midair_quickturn_step_clamped(stick_vs_facing_deg, speed);
        state.rotated_this_frame_deg = step;
        return static_cast<float>(state.rotation_sign) * step;
    }

    reset_odyssey_midair_quickturn(state);
    return 0.0f;
}

}  // namespace galaxy::modernized