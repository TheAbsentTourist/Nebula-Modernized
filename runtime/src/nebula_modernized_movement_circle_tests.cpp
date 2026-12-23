#include "galaxy/circle_spin_accumulator.h"

#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using galaxy::modernized::CircleSpinAccumulatorState;
using galaxy::modernized::kCircleSpinPostTriggerCooldownFrames;
using galaxy::modernized::kCircleSpinRequiredRadians;
using galaxy::modernized::reset_circle_spin_accumulator;
using galaxy::modernized::step_circle_spin_accumulator;

constexpr float kTwoPi = 6.283185307f;
constexpr float kPi = 3.14159265f;

void check(bool ok, const char* message) {
    if (!ok) {
        throw std::runtime_error(message);
    }
}

void advance_angle(float& angle, float step) { angle += step; }

bool simulate_circle(CircleSpinAccumulatorState& state, float startAngle, int steps, float stepRadians, float magnitude) {
    float angle = startAngle;
    for (int i = 0; i < steps; ++i) {
        advance_angle(angle, stepRadians);
        if (step_circle_spin_accumulator(state, angle, magnitude, true)) {
            return true;
        }
    }
    return false;
}
}  // namespace

int main() {
    try {
        CircleSpinAccumulatorState state{};
        constexpr float magnitude = 0.9f;
        const float gentleStep = 0.25f;
        float angle = 0.0f;
        for (int i = 0; i < 20; ++i) {
            advance_angle(angle, gentleStep);
            check(!step_circle_spin_accumulator(state, angle, magnitude, true), "slow partial arc does not trigger");
        }

        reset_circle_spin_accumulator(state);
        check(!step_circle_spin_accumulator(state, kPi, magnitude, true), "snap from neutral seeds without accumulating");
        check(state.accumulatedRadians == 0.0f && state.hasPrevAngle, "neutral-to-pi is a seed frame only");

        reset_circle_spin_accumulator(state);
        const float fastStep = kTwoPi / 16.0f;
        int triggers = 0;
        angle = 0.0f;
        for (int i = 0; i < 17; ++i) {
            advance_angle(angle, fastStep);
            triggers += step_circle_spin_accumulator(state, angle, magnitude, true) ? 1 : 0;
        }
        check(triggers == 1, "fast full circle triggers exactly once");

        reset_circle_spin_accumulator(state);
        angle = 0.0f;
        for (int i = 0; i < 8; ++i) {
            advance_angle(angle, fastStep);
            (void)step_circle_spin_accumulator(state, angle, magnitude, true);
        }
        check(state.accumulatedRadians > 0.0f && state.windowFrames > 0u, "partial circle accumulates");
        for (int i = 0; i < 3; ++i) {
            advance_angle(angle, -fastStep);
            step_circle_spin_accumulator(state, angle, magnitude, true);
        }
        check(state.windingSign == -1 && state.accumulatedRadians < kCircleSpinRequiredRadians,
              "reversal clears prior winding progress");

        reset_circle_spin_accumulator(state);
        check(simulate_circle(state, 0.0f, 16, fastStep, 0.0f) == false && state.accumulatedRadians == 0.0f,
              "neutral stick magnitude resets");

        reset_circle_spin_accumulator(state);
        simulate_circle(state, 0.0f, 17, fastStep, magnitude);
        check(state.cooldownFrames == kCircleSpinPostTriggerCooldownFrames, "trigger starts cooldown");
        triggers = 0;
        angle = 0.0f;
        for (int i = 0; i < 17; ++i) {
            advance_angle(angle, fastStep);
            triggers += step_circle_spin_accumulator(state, angle, magnitude, true) ? 1 : 0;
        }
        check(triggers == 0, "cooldown blocks immediate retrigger");
        while (state.cooldownFrames > 0u) {
            step_circle_spin_accumulator(state, angle, magnitude, false);
        }
        triggers = 0;
        for (int i = 0; i < 17; ++i) {
            advance_angle(angle, fastStep);
            triggers += step_circle_spin_accumulator(state, angle, magnitude, true) ? 1 : 0;
        }
        check(triggers == 1 && state.accumulatedRadians < kCircleSpinRequiredRadians, "after cooldown a new circle can fire");

        std::cout << "nebula_modernized_movement_circle_tests: passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}