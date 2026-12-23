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
// Consecutive hold frames (same stick direction) before partial progress is discarded.
inline constexpr std::uint8_t kCircleSpinMaxStallFrames = 12u;
// Total frames from first rotation step through holds (covers slow WASD octagons).
// Eight octants at six hold frames each (48) plus rotation steps (~8).
inline constexpr std::uint8_t kCircleSpinMaxGestureFrames = 56u;
// Quick-turnaround is suppressed during a multi-step curved gesture once the stick has swept
// ~180° with consistent winding (W->D->S mid-spin must not fire a skid before the circle completes).
// A single-frame ~180° snap stays eligible for intentional turnaround skid.
inline constexpr float kCircleSpinQuickTurnSuppressMinRadians = 3.0f;
inline constexpr std::uint8_t kCircleSpinQuickTurnSuppressMinSteps = 2u;

struct CircleSpinAccumulatorState {
    float accumulatedRadians = 0.0f;
    float prevSampleAngle = 0.0f;
    std::uint8_t windowFrames = 0u;
    std::int8_t windingSign = 0;
    std::uint8_t cooldownFrames = 0u;
    std::uint8_t stallFrames = 0u;
    std::uint8_t gestureFrames = 0u;
    bool hasPrevAngle = false;
};

inline bool circle_spin_gesture_has_progress(const CircleSpinAccumulatorState& state) {
    return state.accumulatedRadians > 0.0f || state.windowFrames > 0u;
}

inline bool circle_spin_suppresses_quick_turn(const CircleSpinAccumulatorState& state) {
    return state.windowFrames >= kCircleSpinQuickTurnSuppressMinSteps &&
           state.accumulatedRadians >= kCircleSpinQuickTurnSuppressMinRadians;
}

inline void reset_circle_spin_accumulator(CircleSpinAccumulatorState& state) {
    state.accumulatedRadians = 0.0f;
    state.windowFrames = 0u;
    state.windingSign = 0;
    state.stallFrames = 0u;
    state.gestureFrames = 0u;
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

    if (circle_spin_gesture_has_progress(state)) {
        state.gestureFrames = static_cast<std::uint8_t>(state.gestureFrames + 1u);
        if (state.gestureFrames > kCircleSpinMaxGestureFrames) {
            reset_circle_spin_accumulator(state);
            return false;
        }
    }

    // Holding a fixed stick/keyboard direction: do not advance the step window (WASD holds were
    // consuming the old 18-frame budget before the gesture could reach kCircleSpinRequiredRadians).
    if (std::fabs(delta) < kCircleSpinMinStepRadians) {
        if (circle_spin_gesture_has_progress(state)) {
            state.stallFrames = static_cast<std::uint8_t>(state.stallFrames + 1u);
            if (state.stallFrames > kCircleSpinMaxStallFrames) {
                reset_circle_spin_accumulator(state);
            }
        }
        return false;
    }

    state.stallFrames = 0u;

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