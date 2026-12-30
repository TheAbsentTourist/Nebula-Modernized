#pragma once

// Quick turnaround: Super Mario Galaxy turn-slip / reverse, 40% shorter when enabled.
// Setting key remains movement.quick_turnaround. OFF keeps vanilla Galaxy timers.

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace galaxy::modernized {

inline constexpr float kQuickTurnaroundDurationScale = 0.6f;  // 40% shorter than vanilla Galaxy
inline constexpr float kGalaxyVanillaTurnReadyFrames = 10.0f;
inline constexpr float kGalaxyVanillaTurnSlipFrames = 6.0f;
inline constexpr float kGalaxyVanillaMidairReverseTurnDegPerFrame = 8.59f;  // ~mTurnAngleSpeed2
inline constexpr float kGalaxyMidairReverseAngleDeg = 135.0f;
inline constexpr float kStandstillResidualWalkSpeed = 0.25f;  // MarioConst mSlipSpeed
inline constexpr float kNearPiAngleDeg = 170.0f;

inline constexpr float kPi = 3.14159265f;
inline constexpr float kDegToRad = kPi / 180.0f;

inline std::uint16_t scale_turnaround_frames(std::uint16_t vanilla_frames) {
    const float scaled = static_cast<float>(vanilla_frames) * kQuickTurnaroundDurationScale;
    const auto rounded = static_cast<std::uint16_t>(scaled > 0.0f ? (scaled + 0.5f) : 0.0f);
    return rounded < 1u ? static_cast<std::uint16_t>(1u) : rounded;
}

inline float turnaround_anim_speed() {
    return 1.0f / kQuickTurnaroundDurationScale;
}

inline float midair_reverse_turn_deg_per_frame(bool quick_turnaround) {
    if (!quick_turnaround) {
        return kGalaxyVanillaMidairReverseTurnDegPerFrame;
    }
    return kGalaxyVanillaMidairReverseTurnDegPerFrame / kQuickTurnaroundDurationScale;
}

inline std::uint16_t turn_ready_frames(std::uint16_t vanilla_frames, bool quick_turnaround) {
    return quick_turnaround ? scale_turnaround_frames(vanilla_frames) : vanilla_frames;
}

inline std::uint16_t turn_slip_frames(std::uint16_t vanilla_frames, bool quick_turnaround) {
    return quick_turnaround ? scale_turnaround_frames(vanilla_frames) : vanilla_frames;
}

inline std::uint16_t galaxy_turnaround_duration_frames(bool quick_turnaround) {
    const std::uint16_t ready =
        turn_ready_frames(static_cast<std::uint16_t>(kGalaxyVanillaTurnReadyFrames), quick_turnaround);
    const std::uint16_t slip =
        turn_slip_frames(static_cast<std::uint16_t>(kGalaxyVanillaTurnSlipFrames), quick_turnaround);
    return static_cast<std::uint16_t>(ready + slip);
}

// Residual stop: tiny leftover speed plus a near-180° stick/facing disagreement must not
// re-arm a reverse/brake cycle. Vanilla Galaxy already requires walk speed above mSlipSpeed
// and a live opposite stick; keep that gate explicit for the shortened path too.
inline bool standstill_residual_blocks_turnaround(float walk_speed, float stick_vs_facing_deg, bool stick_active,
                                                  float slip_speed) {
    if (walk_speed > slip_speed) {
        return false;
    }
    if (!stick_active) {
        return true;
    }
    return stick_vs_facing_deg >= kNearPiAngleDeg || walk_speed <= kStandstillResidualWalkSpeed;
}

inline float stabilize_signed_near_pi_deg(float signed_deg, float previous_signed_deg) {
    const float abs_deg = std::fabs(signed_deg);
    if (abs_deg < kNearPiAngleDeg) {
        return signed_deg;
    }
    if (previous_signed_deg != 0.0f && (previous_signed_deg * signed_deg) < 0.0f &&
        std::fabs(previous_signed_deg) >= kNearPiAngleDeg) {
        return previous_signed_deg > 0.0f ? abs_deg : -abs_deg;
    }
    return signed_deg;
}

// Kept so leftover Odyssey brake state can be cleared without changing Mario layout.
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
    std::uint8_t postFlipLockoutFrames = 0u;
};

struct OdysseyMidairQuickturnState {
    std::int8_t rotation_sign = 0;
    float rotated_this_frame_deg = 0.0f;
};

inline void reset_odyssey_ground_brake(OdysseyGroundBrakeState& state) {
    state.phase = OdysseyGroundBrakePhase::Idle;
    state.phaseFrame = 0u;
    state.entrySpeed = 0.0f;
    state.turnResumeSpeed = 0.0f;
    state.postFlipLockoutFrames = 0u;
}

inline void reset_odyssey_midair_quickturn(OdysseyMidairQuickturnState& state) {
    state.rotation_sign = 0;
    state.rotated_this_frame_deg = 0.0f;
}

}  // namespace galaxy::modernized
