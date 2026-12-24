#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace galaxy::modernized {

// Super Mario Odyssey spin validation (smo.wiki/Spinning).
inline constexpr std::uint8_t kCircleSpinMinWindowFrames = 31u;
inline constexpr std::uint8_t kCircleSpinMaxWindowFrames = 70u;
inline constexpr std::uint8_t kCircleSpinHistoryCapacity = kCircleSpinMaxWindowFrames;
inline constexpr float kCircleSpinMinSignedArea = 5.0f;
inline constexpr float kCircleSpinEndpointDotMin = 0.7f;
inline constexpr std::uint8_t kCircleSpinOverrideBufferFrames = 30u;
// Galaxy: movement context gate (unchanged from prior modernized spin hook).
inline constexpr float kCircleSpinMinStickMagnitude = 0.38f;
// Partial |signed area| before full SMO validation — suppresses quick-turn skid mid-swirl only.
inline constexpr float kCircleSpinQuickTurnSuppressMinSignedArea = 2.4f;
inline constexpr std::uint8_t kCircleSpinQuickTurnSuppressMinSamples = 3u;

struct CircleSpinAccumulatorState {
    float historyX[kCircleSpinHistoryCapacity]{};
    float historyY[kCircleSpinHistoryCapacity]{};
    std::uint8_t historyCount = 0u;
    std::uint8_t historyStart = 0u;
    std::uint8_t spinOverrideBufferFrames = 0u;
};

inline bool circle_spin_stick_sample_nonzero(float x, float y) noexcept {
    return x != 0.0f || y != 0.0f;
}

inline void circle_spin_history_get(const CircleSpinAccumulatorState& state, std::uint8_t indexFromOldest,
                                    float& outX, float& outY) noexcept {
    const std::uint8_t idx =
        static_cast<std::uint8_t>((state.historyStart + indexFromOldest) % kCircleSpinHistoryCapacity);
    outX = state.historyX[idx];
    outY = state.historyY[idx];
}

inline void circle_spin_history_push(CircleSpinAccumulatorState& state, float x, float y) noexcept {
    if (state.historyCount < kCircleSpinHistoryCapacity) {
        const std::uint8_t idx =
            static_cast<std::uint8_t>((state.historyStart + state.historyCount) % kCircleSpinHistoryCapacity);
        state.historyX[idx] = x;
        state.historyY[idx] = y;
        state.historyCount = static_cast<std::uint8_t>(state.historyCount + 1u);
        return;
    }

    state.historyX[state.historyStart] = x;
    state.historyY[state.historyStart] = y;
    state.historyStart = static_cast<std::uint8_t>((state.historyStart + 1u) % kCircleSpinHistoryCapacity);
}

inline void circle_spin_history_retain_newest(CircleSpinAccumulatorState& state, std::uint8_t retainCount) noexcept {
    if (retainCount >= state.historyCount) {
        return;
    }

    const std::uint8_t drop = static_cast<std::uint8_t>(state.historyCount - retainCount);
    state.historyStart = static_cast<std::uint8_t>((state.historyStart + drop) % kCircleSpinHistoryCapacity);
    state.historyCount = retainCount;
}

inline float circle_spin_pair_triangle_area(float x0, float y0, float x1, float y1) noexcept {
    return 0.5f * (x0 * y1 - y0 * x1);
}

inline float circle_spin_window_signed_area(const CircleSpinAccumulatorState& state, std::uint8_t windowLength) noexcept {
    if (windowLength < 2u || state.historyCount < windowLength) {
        return 0.0f;
    }

    const std::uint8_t oldestInWindow = static_cast<std::uint8_t>(state.historyCount - windowLength);
    float total = 0.0f;
    for (std::uint8_t step = 0u; step < windowLength - 1u; ++step) {
        float x0 = 0.0f;
        float y0 = 0.0f;
        float x1 = 0.0f;
        float y1 = 0.0f;
        circle_spin_history_get(state, static_cast<std::uint8_t>(oldestInWindow + step), x0, y0);
        circle_spin_history_get(state, static_cast<std::uint8_t>(oldestInWindow + step + 1u), x1, y1);
        if (!circle_spin_stick_sample_nonzero(x0, y0) || !circle_spin_stick_sample_nonzero(x1, y1)) {
            continue;
        }
        total += circle_spin_pair_triangle_area(x0, y0, x1, y1);
    }
    return total;
}

inline bool circle_spin_window_endpoints_within_arc(const CircleSpinAccumulatorState& state,
                                                    std::uint8_t windowLength) noexcept {
    if (windowLength < 2u || state.historyCount < windowLength) {
        return false;
    }

    const std::uint8_t oldestInWindow = static_cast<std::uint8_t>(state.historyCount - windowLength);
    float x0 = 0.0f;
    float y0 = 0.0f;
    float x1 = 0.0f;
    float y1 = 0.0f;
    circle_spin_history_get(state, oldestInWindow, x0, y0);
    circle_spin_history_get(state, static_cast<std::uint8_t>(state.historyCount - 1u), x1, y1);
    if (!circle_spin_stick_sample_nonzero(x0, y0) || !circle_spin_stick_sample_nonzero(x1, y1)) {
        return false;
    }

    const float r0 = std::sqrt(x0 * x0 + y0 * y0);
    const float r1 = std::sqrt(x1 * x1 + y1 * y1);
    if (r0 <= 0.0f || r1 <= 0.0f) {
        return false;
    }

    const float dot = (x0 * x1 + y0 * y1) / (r0 * r1);
    return dot >= kCircleSpinEndpointDotMin;
}

inline bool circle_spin_window_validates(const CircleSpinAccumulatorState& state, std::uint8_t windowLength) noexcept {
    if (windowLength < kCircleSpinMinWindowFrames || windowLength > kCircleSpinMaxWindowFrames) {
        return false;
    }
    if (!circle_spin_window_endpoints_within_arc(state, windowLength)) {
        return false;
    }

    const float signedArea = circle_spin_window_signed_area(state, windowLength);
    return signedArea >= kCircleSpinMinSignedArea || signedArea <= -kCircleSpinMinSignedArea;
}

inline bool circle_spin_try_validate_history(CircleSpinAccumulatorState& state) noexcept {
    if (state.historyCount < kCircleSpinMinWindowFrames) {
        return false;
    }

    const std::uint8_t maxLength = std::min(state.historyCount, kCircleSpinMaxWindowFrames);
    for (std::uint8_t windowLength = kCircleSpinMinWindowFrames; windowLength <= maxLength; ++windowLength) {
        if (circle_spin_window_validates(state, windowLength)) {
            circle_spin_history_retain_newest(state, 1u);
            state.spinOverrideBufferFrames = kCircleSpinOverrideBufferFrames;
            return true;
        }
    }
    return false;
}

inline bool circle_spin_gesture_has_progress(const CircleSpinAccumulatorState& state) noexcept {
    return state.historyCount > 0u;
}

inline bool circle_spin_override_buffer_active(const CircleSpinAccumulatorState& state) noexcept {
    return state.spinOverrideBufferFrames > 0u;
}

inline bool circle_spin_suppresses_quick_turn(const CircleSpinAccumulatorState& state) noexcept {
    if (circle_spin_override_buffer_active(state)) {
        return true;
    }
    if (state.historyCount < kCircleSpinQuickTurnSuppressMinSamples) {
        return false;
    }

    const float signedArea = circle_spin_window_signed_area(state, state.historyCount);
    return std::fabs(signedArea) >= kCircleSpinQuickTurnSuppressMinSignedArea;
}

inline void reset_circle_spin_accumulator(CircleSpinAccumulatorState& state) noexcept {
    state.historyCount = 0u;
    state.historyStart = 0u;
}

inline void reset_circle_spin_history_only(CircleSpinAccumulatorState& state) noexcept {
    reset_circle_spin_accumulator(state);
}

// Records one frame of raw stick (SMO counts any radius > 0; neutral is exact zero). Returns true when the
// Odyssey validator accepts a window this frame (starts the 30-frame override buffer, clears older history).
inline bool step_circle_spin_accumulator(CircleSpinAccumulatorState& state, float stickX, float stickY,
                                         bool movementActive) noexcept {
    if (state.spinOverrideBufferFrames > 0u) {
        state.spinOverrideBufferFrames = static_cast<std::uint8_t>(state.spinOverrideBufferFrames - 1u);
    }

    if (!movementActive) {
        reset_circle_spin_history_only(state);
        return false;
    }

    circle_spin_history_push(state, stickX, stickY);
    return circle_spin_try_validate_history(state);
}

// First frame Mario would run / brake / turn / pivot while the post-validation buffer is active.
inline bool circle_spin_should_trigger_buffered_spin(const CircleSpinAccumulatorState& state,
                                                     bool eligibleMovementState) noexcept {
    return circle_spin_override_buffer_active(state) && eligibleMovementState;
}

inline void circle_spin_consume_override_buffer(CircleSpinAccumulatorState& state) noexcept {
    state.spinOverrideBufferFrames = 0u;
}

}  // namespace galaxy::modernized