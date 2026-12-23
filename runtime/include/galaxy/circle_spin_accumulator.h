#pragma once

#include <cmath>
#include <cstdint>

namespace galaxy::modernized {

// Active rotation steps must finish within this many frames (analog ~0.6s at 60 Hz).
inline constexpr std::uint8_t kCircleSpinWindowFrames = 36u;
// ~300° — just under a full revolution so a clean circle fires without sloppy drift.
inline constexpr float kCircleSpinRequiredRadians = 5.24f;
inline constexpr float kCircleSpinMinStickMagnitude = 0.38f;
inline constexpr float kCircleSpinMinStepRadians = 0.07f;
inline constexpr std::uint8_t kCircleSpinPostTriggerCooldownFrames = 20u;

struct CircleSpinAccumulatorState {
    float accumulatedRadians = 0.0f;
    float prevSampleAngle = 0.0f;
    std::uint8_t windowFrames = 0u;
    std::int8_t windingSign = 0;
    std::uint8_t cooldownFrames = 0u;
    bool hasPrevAngle = false;
};

inline void reset_circle_spin_accumulator(CircleSpinAccumulatorState& state) {
    state.accumulatedRadians = 0.0f;
    state.windowFrames = 0u;
    state.windingSign = 0;
    state.hasPrevAngle = false;
}

inline bool step_circle_spin_accumulator(CircleSpinAccumulatorState& state, float curAngle, float stickMagnitude,
                                         bool movementActive) {
    if (state.cooldownFrames > 0u) {
        state.cooldownFrames--;
    }

    if (!movementActive || stickMagnitude < kCircleSpinMinStickMagnitude) {
        reset_circle_spin_accumulator(state);
        return false;
    }

    if (!state.hasPrevAngle) {
        state.prevSampleAngle = curAngle;
        state.hasPrevAngle = true;
        return false;
    }

    float delta = curAngle - state.prevSampleAngle;
    constexpr float kTwoPi = 6.283185307f;
    constexpr float kPi = 3.14159265f;
    while (delta > kPi) {
        delta -= kTwoPi;
    }
    while (delta < -kPi) {
        delta += kTwoPi;
    }

    // Holding a fixed stick/keyboard direction: do not advance the step window (WASD holds were
    // consuming the old 18-frame budget before the gesture could reach kCircleSpinRequiredRadians).
    if (std::fabs(delta) < kCircleSpinMinStepRadians) {
        return false;
    }

    const int stepWinding = delta > 0.0f ? 1 : -1;
    if (state.windingSign == 0) {
        state.windingSign = static_cast<std::int8_t>(stepWinding);
    } else if (state.windingSign != stepWinding) {
        reset_circle_spin_accumulator(state);
        state.windingSign = static_cast<std::int8_t>(stepWinding);
    }

    state.windowFrames = state.windowFrames == 0u ? 1u : static_cast<std::uint8_t>(state.windowFrames + 1u);
    state.accumulatedRadians += std::fabs(delta);
    if (state.windowFrames > kCircleSpinWindowFrames) {
        reset_circle_spin_accumulator(state);
        return false;
    }

    if (state.accumulatedRadians >= kCircleSpinRequiredRadians && state.cooldownFrames == 0u) {
        reset_circle_spin_accumulator(state);
        state.cooldownFrames = kCircleSpinPostTriggerCooldownFrames;
        state.prevSampleAngle = curAngle;
        state.hasPrevAngle = true;
        return true;
    }

    state.prevSampleAngle = curAngle;
    return false;
}

}  // namespace galaxy::modernized