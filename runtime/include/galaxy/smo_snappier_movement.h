#pragma once

// Super Mario Odyssey movement constants (60 Hz) from https://smo.wiki/Running,
// https://smo.wiki/Pivot, https://smo.wiki/Midair_facing_angle, https://smo.wiki/Vectoring

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace galaxy::modernized::smo {

inline constexpr float kPi = 3.14159265f;
inline constexpr float kDegToRad = kPi / 180.0f;
inline constexpr float kRadToDeg = 180.0f / kPi;

inline constexpr float midpoint(float galaxy_vanilla, float odyssey) {
    return (galaxy_vanilla + odyssey) * 0.5f;
}

inline constexpr std::uint8_t midpoint_u8(std::uint8_t galaxy_vanilla, std::uint8_t odyssey) {
    return static_cast<std::uint8_t>((static_cast<unsigned>(galaxy_vanilla) + static_cast<unsigned>(odyssey) + 1u) / 2u);
}

// --- Galaxy vanilla references (Super Mario Galaxy, MarioConst / procMove) ---
inline constexpr float kGalaxyVanillaTurnAngleSpeed2Rad = 0.15f;         // mTurnAngleSpeed2 at fast run
inline constexpr float kGalaxyVanillaTurnAngleSpeedSlowWalkRad = 0.04f;  // mTurnAngleSpeedSlowWalk
inline constexpr float kGalaxyVanillaMaxTurnSnapDeg = 22.5f;             // vecBlendSphere fallback step
inline constexpr float kGalaxyVanillaPivotEnterStickAngleDeg = 90.0f;    // large standstill turn threshold
inline constexpr std::uint8_t kGalaxyVanillaStandingTurnFrames = 10u;   // mStandingTurnTime
inline constexpr std::uint8_t kGalaxyVanillaPivotWaitFrames = 0u;      // no Odyssey-style pivot wait
inline constexpr float kGalaxyVanillaPivotAngularScale = 0.1f;          // ~1 / mStandingTurnTime
inline constexpr float kGalaxyVanillaAirAccelRatioUnified = 1.0f;      // no directional vectoring
inline constexpr float kGalaxyVanillaMidairSoftCapDegMaxRad = 0.15f;     // ~mTurnAngleSpeed2 rad cap

// --- Odyssey references (smo.wiki verbatim, pre-retune) ---
inline constexpr float kOdysseyRunningTurnCapDegMin = 6.5f;
inline constexpr float kOdysseyRunningTurnCapDegMax = 8.5f;
inline constexpr float kRunningTurnOdysseySpeedLowUfr = 14.0f;
inline constexpr float kRunningTurnOdysseySpeedHighUfr = 16.0f;
inline constexpr float kRunningTurnOdysseyCapLerpPivot = 22.5f;
inline constexpr float kOdysseyRunningTurnStickAlignDeadzoneDeg = 0.5f;
inline constexpr float kOdysseyRunningTurnRampZone1MaxDeg = 45.0f;
inline constexpr float kOdysseyRunningTurnRampZone2MaxDeg = 95.0f;
inline constexpr float kOdysseyRunningTurnRampSlowDivisor = 20.0f;
inline constexpr float kOdysseyRunningTurnRampFastDivisor = 5.0f;
inline constexpr std::uint8_t kOdysseyPivotWaitFrames = 2u;
inline constexpr std::uint8_t kOdysseyPivotMaxFrames = 10u;
inline constexpr float kOdysseyPivotAngularScale = 0.1f;
inline constexpr float kOdysseyPivotSnapThresholdDeg = 5.0f;
inline constexpr float kOdysseyPivotEnterStickAngleDeg = 95.0f;
inline constexpr float kOdysseyMidairQuickTurnStickAngleDeg = 135.0f;
inline constexpr float kOdysseyMidairSoftCapStickScale = 7.5f;
inline constexpr float kOdysseyMidairSoftCapDegMin = 1.5f;
inline constexpr float kOdysseyMidairSoftCapDegMax = 6.0f;
inline constexpr float kOdysseyMidairRampDivisor = 20.0f;
inline constexpr float kOdysseyMidairDecayDegPerFrameSq = 2.5f;
inline constexpr float kOdysseyMidairNeutralDecayDegPerFrame = 0.6f;
inline constexpr float kOdysseyMidairNeutralStickDeadzoneDeg = 1.0f;
inline constexpr float kOdysseyAirAccelRatioForward = 0.5f;
inline constexpr float kOdysseyAirAccelRatioBackward = 1.0f;
inline constexpr float kOdysseyAirAccelRatioSideways = 0.3f;

// --- Active tuned values: halfway between Galaxy vanilla and Odyssey ---
inline constexpr float kGalaxyRunningTurnCapDegFast = kGalaxyVanillaTurnAngleSpeed2Rad * kRadToDeg;
inline constexpr float kGalaxyRunningTurnCapDegSlow = kGalaxyVanillaTurnAngleSpeedSlowWalkRad * kRadToDeg;
inline constexpr float kGalaxyMidairSoftCapDegMax = kGalaxyVanillaMidairSoftCapDegMaxRad * kRadToDeg;

// std::clamp(..., min, max): min pairs Galaxy/Odyssey slow-end caps; max pairs fast-end caps.
inline constexpr float kRunningTurnCapDegMin = midpoint(kGalaxyRunningTurnCapDegSlow, kOdysseyRunningTurnCapDegMin);
inline constexpr float kRunningTurnCapDegMax = midpoint(kGalaxyRunningTurnCapDegFast, kOdysseyRunningTurnCapDegMax);
inline constexpr float kRunningTurnStickAlignDeadzoneDeg = kOdysseyRunningTurnStickAlignDeadzoneDeg;
inline constexpr float kRunningTurnRampZone1MaxDeg = kOdysseyRunningTurnRampZone1MaxDeg;
inline constexpr float kRunningTurnRampZone2MaxDeg = kOdysseyRunningTurnRampZone2MaxDeg;
inline constexpr float kRunningTurnRampSlowDivisor =
    midpoint(static_cast<float>(kGalaxyVanillaStandingTurnFrames), kOdysseyRunningTurnRampSlowDivisor);
inline constexpr float kRunningTurnRampFastDivisor =
    midpoint(static_cast<float>(kGalaxyVanillaStandingTurnFrames) * 0.5f, kOdysseyRunningTurnRampFastDivisor);

inline constexpr std::uint8_t kPivotWaitFrames = midpoint_u8(kGalaxyVanillaPivotWaitFrames, kOdysseyPivotWaitFrames);
inline constexpr std::uint8_t kPivotMaxFrames =
    midpoint_u8(kGalaxyVanillaStandingTurnFrames, kOdysseyPivotMaxFrames);
inline constexpr float kPivotAngularScale = midpoint(kGalaxyVanillaPivotAngularScale, kOdysseyPivotAngularScale);
inline constexpr float kPivotSnapThresholdDeg = kOdysseyPivotSnapThresholdDeg;
inline constexpr float kPivotEnterStickAngleDeg =
    midpoint(kGalaxyVanillaPivotEnterStickAngleDeg, kOdysseyPivotEnterStickAngleDeg);

inline constexpr float kMidairQuickTurnStickAngleDeg = kOdysseyMidairQuickTurnStickAngleDeg;
inline constexpr float kMidairSoftCapStickScale = kOdysseyMidairSoftCapStickScale;
inline constexpr float kMidairSoftCapDegMin = kOdysseyMidairSoftCapDegMin;
inline constexpr float kMidairSoftCapDegMax = midpoint(kGalaxyMidairSoftCapDegMax, kOdysseyMidairSoftCapDegMax);
inline constexpr float kMidairRampDivisor = kOdysseyMidairRampDivisor;
inline constexpr float kMidairDecayDegPerFrameSq = kOdysseyMidairDecayDegPerFrameSq;
inline constexpr float kMidairNeutralDecayDegPerFrame = kOdysseyMidairNeutralDecayDegPerFrame;
inline constexpr float kMidairNeutralStickDeadzoneDeg = kOdysseyMidairNeutralStickDeadzoneDeg;

inline constexpr float kAirAccelRatioForward = midpoint(kGalaxyVanillaAirAccelRatioUnified, kOdysseyAirAccelRatioForward);
inline constexpr float kAirAccelRatioBackward =
    midpoint(kGalaxyVanillaAirAccelRatioUnified, kOdysseyAirAccelRatioBackward);
inline constexpr float kAirAccelRatioSideways =
    midpoint(kGalaxyVanillaAirAccelRatioUnified, kOdysseyAirAccelRatioSideways);

// Galaxy horizontal speed at full run uses mWalkSpeed (ratio) * mWalkSpeed table (13 u/fr) ≈ Odyssey 14 u/fr at stick 1.
inline constexpr float kGalaxyFullRunSpeedUfr = 13.0f;
inline constexpr float kGalaxyOdysseySpeedScale = kGalaxyFullRunSpeedUfr / kRunningTurnOdysseySpeedLowUfr;

// Landing recovery: Odyssey has no published value — keep vanilla Galaxy land timer (30 frames).
inline constexpr std::uint16_t kGalaxyVanillaLandingRecoveryLandTimerMax = 30u;

inline float normalize_deg(float degrees) {
    while (degrees > 180.0f) {
        degrees -= 360.0f;
    }
    while (degrees < -180.0f) {
        degrees += 360.0f;
    }
    return degrees;
}

inline float shortest_delta_deg(float from_deg, float to_deg) {
    return normalize_deg(to_deg - from_deg);
}

inline float abs_deg(float degrees) {
    return std::fabs(degrees);
}

inline float decay_angular_speed_toward_zero(float angular_speed_deg, float decay_amount) {
    if (angular_speed_deg == 0.0f || decay_amount <= 0.0f) {
        return angular_speed_deg;
    }
    const float sign = angular_speed_deg >= 0.0f ? 1.0f : -1.0f;
    const float next_magnitude = std::max(0.0f, abs_deg(angular_speed_deg) - decay_amount);
    return sign * next_magnitude;
}

// Odyssey: cap = clamp(22.5 - odyssey_forward_ufr, 6.5, 8.5); slower run caps higher (smo.wiki/Running).
inline float running_turn_cap_deg_from_forward_ufr(float forward_ufr) {
    const float odyssey_speed = forward_ufr / kGalaxyOdysseySpeedScale;
    return std::clamp(kRunningTurnOdysseyCapLerpPivot - odyssey_speed, kRunningTurnCapDegMin, kRunningTurnCapDegMax);
}

// Walk ratio low→high maps to cap 8.5°/fr→6.5°/fr (same slow-fast curve as Odyssey 14→16 u/fr).
inline float running_turn_cap_deg_from_walk_ratio(float walk_ratio, float walk_ratio_low, float walk_ratio_high) {
    if (walk_ratio_low >= walk_ratio_high) {
        return kRunningTurnCapDegMax;
    }
    const float t = std::clamp((walk_ratio - walk_ratio_low) / (walk_ratio_high - walk_ratio_low), 0.0f, 1.0f);
    return kRunningTurnCapDegMax - t * (kRunningTurnCapDegMax - kRunningTurnCapDegMin);
}

inline float running_turn_ramp_rate_deg_per_frame_sq(float cap_deg, float stick_off_facing_deg) {
    if (stick_off_facing_deg < kRunningTurnStickAlignDeadzoneDeg) {
        return 0.0f;
    }
    if (stick_off_facing_deg < kRunningTurnRampZone1MaxDeg) {
        return cap_deg / kRunningTurnRampSlowDivisor;
    }
    if (stick_off_facing_deg < kRunningTurnRampZone2MaxDeg) {
        return cap_deg / kRunningTurnRampFastDivisor;
    }
    return cap_deg / kRunningTurnRampFastDivisor;
}

struct RunningTurnState {
    float angular_speed_deg = 0.0f;
    float prev_stick_angle_deg = 0.0f;
    bool has_prev_stick_angle = false;
};

inline void reset_running_turn_state(RunningTurnState& state) {
    state.angular_speed_deg = 0.0f;
    state.prev_stick_angle_deg = 0.0f;
    state.has_prev_stick_angle = false;
}

struct RunningTurnStep {
    float applied_rotation_deg = 0.0f;
    float new_angular_speed_deg = 0.0f;
};

// stick_off_facing_deg: angle between facing and stick (degrees, unsigned).
// turn_sign: +1 for clockwise toward stick, -1 for counter-clockwise (shortest path).
inline RunningTurnStep step_running_turn(RunningTurnState& state, float stick_angle_deg, float stick_off_facing_deg,
                                         float turn_sign, float forward_ufr) {
    RunningTurnStep result{};
    if (stick_off_facing_deg < kRunningTurnStickAlignDeadzoneDeg) {
        state.angular_speed_deg = 0.0f;
        result.new_angular_speed_deg = 0.0f;
        state.prev_stick_angle_deg = stick_angle_deg;
        state.has_prev_stick_angle = true;
        return result;
    }

    float angular_speed = state.angular_speed_deg;
    if (state.has_prev_stick_angle) {
        const float stick_delta = shortest_delta_deg(state.prev_stick_angle_deg, stick_angle_deg);
        const float turn_dir = angular_speed >= 0.0f ? 1.0f : -1.0f;
        if (angular_speed != 0.0f && stick_delta != 0.0f && (stick_delta * turn_dir) < 0.0f) {
            const float reduce = std::min(abs_deg(angular_speed), abs_deg(stick_delta));
            angular_speed -= turn_dir * reduce;
        }
    }

    const float cap = running_turn_cap_deg_from_forward_ufr(forward_ufr);
    const float ramp = running_turn_ramp_rate_deg_per_frame_sq(cap, stick_off_facing_deg);
    angular_speed += turn_sign * ramp;
    angular_speed = std::clamp(angular_speed, -cap, cap);

    const float applied = std::min(abs_deg(angular_speed), stick_off_facing_deg);
    result.applied_rotation_deg = (angular_speed >= 0.0f ? 1.0f : -1.0f) * applied;
    result.new_angular_speed_deg = angular_speed;
    state.angular_speed_deg = angular_speed;
    state.prev_stick_angle_deg = stick_angle_deg;
    state.has_prev_stick_angle = true;
    return result;
}

struct PivotState {
    bool active = false;
    std::uint8_t wait_frames = 0u;
    std::uint8_t pivot_frame = 0u;
    // Signed stick-vs-facing angle captured when the pivot begins; constant per pivot gesture.
    float latched_angle_diff_deg = 0.0f;
};

inline void reset_pivot_state(PivotState& state) {
    state.active = false;
    state.wait_frames = 0u;
    state.pivot_frame = 0u;
    state.latched_angle_diff_deg = 0.0f;
}

struct PivotStep {
    float rotation_deg = 0.0f;
    bool snapped = false;
    bool finished = false;
};

inline PivotStep step_pivot(PivotState& state, float angle_diff_deg) {
    PivotStep step{};
    if (!state.active) {
        return step;
    }

    if (state.wait_frames > 0u) {
        state.wait_frames--;
        return step;
    }

    const float abs_diff = abs_deg(angle_diff_deg);
    if (abs_diff <= kPivotSnapThresholdDeg) {
        step.rotation_deg = angle_diff_deg;
        step.snapped = true;
        step.finished = true;
        reset_pivot_state(state);
        return step;
    }

    if (state.latched_angle_diff_deg == 0.0f) {
        state.latched_angle_diff_deg = angle_diff_deg;
    }

    if (state.pivot_frame >= kPivotMaxFrames) {
        step.rotation_deg = angle_diff_deg;
        step.snapped = true;
        step.finished = true;
        reset_pivot_state(state);
        return step;
    }

    state.pivot_frame = static_cast<std::uint8_t>(state.pivot_frame + 1u);

    // Odyssey pivot advances at kPivotAngularScale * latchedAngle per frame; apply that increment only (not cumulative
    // total), so rotating the facing vector each frame cannot overshoot and flip the signed angle.
    const float frame_step_deg = kPivotAngularScale * state.latched_angle_diff_deg;
    const float cumulative_after_deg = static_cast<float>(state.pivot_frame) * frame_step_deg;
    const float latched_abs = abs_deg(state.latched_angle_diff_deg);
    const float remaining_latched =
        latched_abs - abs_deg(cumulative_after_deg - frame_step_deg);

    if (remaining_latched <= kPivotSnapThresholdDeg ||
        abs_deg(cumulative_after_deg) >= latched_abs - kPivotSnapThresholdDeg) {
        step.rotation_deg = angle_diff_deg;
        step.snapped = true;
        step.finished = true;
        reset_pivot_state(state);
        return step;
    }

    const float max_step_this_frame =
        std::max(kPivotSnapThresholdDeg, std::min(abs_deg(frame_step_deg), abs_diff));
    step.rotation_deg = (frame_step_deg >= 0.0f ? 1.0f : -1.0f) * max_step_this_frame;

    return step;
}

inline void begin_pivot(PivotState& state, float angle_diff_deg) {
    state.active = true;
    state.wait_frames = kPivotWaitFrames;
    state.pivot_frame = 0u;
    state.latched_angle_diff_deg = angle_diff_deg;
}

struct MidairFacingState {
    float angular_speed_deg = 0.0f;
    float prev_stick_angle_deg = 0.0f;
    bool has_prev_stick_angle = false;
};

inline void reset_midair_facing_state(MidairFacingState& state) {
    state.angular_speed_deg = 0.0f;
    state.prev_stick_angle_deg = 0.0f;
    state.has_prev_stick_angle = false;
}

inline float midair_soft_cap_deg(float stick_radius) {
    const float raw = kMidairSoftCapStickScale * stick_radius;
    return std::clamp(raw, kMidairSoftCapDegMin, kMidairSoftCapDegMax);
}

struct MidairFacingStep {
    float applied_rotation_deg = 0.0f;
    float new_angular_speed_deg = 0.0f;
};

inline MidairFacingStep step_midair_facing(MidairFacingState& state, float stick_angle_deg, float stick_off_facing_deg,
                                         float turn_sign, float stick_radius, bool stick_neutral) {
    MidairFacingStep result{};
    if (stick_neutral) {
        state.angular_speed_deg =
            decay_angular_speed_toward_zero(state.angular_speed_deg, kMidairNeutralDecayDegPerFrame);
        result.new_angular_speed_deg = state.angular_speed_deg;
        return result;
    }

    if (stick_off_facing_deg >= kMidairQuickTurnStickAngleDeg) {
        return result;
    }

    float angular_speed = state.angular_speed_deg;
    if (state.has_prev_stick_angle) {
        const float stick_delta = shortest_delta_deg(state.prev_stick_angle_deg, stick_angle_deg);
        const float turn_dir = angular_speed >= 0.0f ? 1.0f : -1.0f;
        if (angular_speed != 0.0f && stick_delta != 0.0f && (stick_delta * turn_dir) < 0.0f) {
            const float reduce = std::min(abs_deg(angular_speed), abs_deg(stick_delta));
            angular_speed -= turn_dir * reduce;
        }
    }

    const float cap = midair_soft_cap_deg(stick_radius);
    if (stick_off_facing_deg <= kMidairNeutralStickDeadzoneDeg) {
        angular_speed = decay_angular_speed_toward_zero(angular_speed, kMidairNeutralDecayDegPerFrame);
    } else if (abs_deg(angular_speed) < cap) {
        angular_speed += turn_sign * (cap / kMidairRampDivisor);
    } else {
        const float decay_sign = angular_speed >= 0.0f ? 1.0f : -1.0f;
        angular_speed -= decay_sign * kMidairDecayDegPerFrameSq;
    }

    float applied = std::min(abs_deg(angular_speed), stick_off_facing_deg);
    result.applied_rotation_deg = (angular_speed >= 0.0f ? 1.0f : -1.0f) * applied;
    result.new_angular_speed_deg = angular_speed;
    state.angular_speed_deg = angular_speed;
    state.prev_stick_angle_deg = stick_angle_deg;
    state.has_prev_stick_angle = true;
    return result;
}

inline float classify_air_accel_ratio(float along_initial, float sideways) {
    const float abs_along = std::fabs(along_initial);
    const float abs_side = std::fabs(sideways);
    if (abs_along >= abs_side) {
        return along_initial >= 0.0f ? kAirAccelRatioForward : kAirAccelRatioBackward;
    }
    return kAirAccelRatioSideways;
}

inline float scale_air_walk_accel_magnitude(float base_magnitude, float along_initial, float sideways) {
    return base_magnitude * classify_air_accel_ratio(along_initial, sideways);
}

}  // namespace galaxy::modernized::smo