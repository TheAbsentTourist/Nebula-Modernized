#include "galaxy/circle_spin_accumulator.h"

#include <cmath>
#include <iostream>
#include <stdexcept>
#include <vector>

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

float wrap_pi(float angle) {
    while (angle > kPi) {
        angle -= kTwoPi;
    }
    while (angle < -kPi) {
        angle += kTwoPi;
    }
    return angle;
}

bool run_analog_circle(int frames, float windingSign, float magnitude) {
    CircleSpinAccumulatorState state{};
    const float step = (kTwoPi * windingSign) / static_cast<float>(frames);
    float angle = 0.0f;
    bool triggered = false;
    for (int i = 0; i < frames; ++i) {
        if (i > 0) {
            angle = wrap_pi(angle + step);
        }
        if (step_circle_spin_accumulator(state, angle, magnitude, true)) {
            if (triggered) {
                return false;
            }
            triggered = true;
        }
    }
    return triggered;
}

bool run_wasd_circle(int framesPerStep, int windingSign, float magnitude) {
    static const float dirs[8][2] = {
        {1.0f, 0.0f},
        {1.0f, 1.0f},
        {0.0f, 1.0f},
        {-1.0f, 1.0f},
        {-1.0f, 0.0f},
        {-1.0f, -1.0f},
        {0.0f, -1.0f},
        {1.0f, -1.0f},
    };

    CircleSpinAccumulatorState state{};
    bool triggered = false;
    for (int step = 0; step < 8; ++step) {
        const int idx = windingSign > 0 ? step : (8 - step) % 8;
        const float stickX = dirs[idx][0];
        const float stickY = dirs[idx][1];
        const float angle = std::atan2(stickY, stickX);
        for (int hold = 0; hold < framesPerStep; ++hold) {
            if (step_circle_spin_accumulator(state, angle, magnitude, true)) {
                if (triggered) {
                    return false;
                }
                triggered = true;
            }
        }
    }
    return triggered;
}

int simulate_steps(const std::vector<float>& angles, float magnitude, bool movementActive = true) {
    CircleSpinAccumulatorState state{};
    int triggers = 0;
    for (float angle : angles) {
        triggers += step_circle_spin_accumulator(state, angle, magnitude, movementActive) ? 1 : 0;
    }
    return triggers;
}

std::vector<float> straight_line_angles(int frames, float start, float end) {
    std::vector<float> out;
    out.reserve(static_cast<std::size_t>(frames));
    for (int i = 0; i < frames; ++i) {
        const float t = frames > 1 ? static_cast<float>(i) / static_cast<float>(frames - 1) : 0.0f;
        out.push_back(start + t * (end - start));
    }
    return out;
}

bool simulate_uniform_circle(int steps, float stepRadians, float magnitude) {
    CircleSpinAccumulatorState state{};
    float angle = 0.0f;
    for (int i = 0; i < steps; ++i) {
        if (i > 0) {
            angle = wrap_pi(angle + stepRadians);
        }
        if (step_circle_spin_accumulator(state, angle, magnitude, true)) {
            return true;
        }
    }
    return false;
}
}  // namespace

int main() {
    try {
        constexpr float magnitude = 0.9f;

        for (float winding : {1.0f, -1.0f}) {
            for (int frames : {18, 27, 36}) {
                check(run_analog_circle(frames, winding, magnitude), "analog circle at 60 Hz should trigger spin");
            }
        }

        for (int windingSign : {1, -1}) {
            for (int hold : {3, 4, 5, 6}) {
                check(run_wasd_circle(hold, windingSign, magnitude), "WASD octagon circle should trigger spin");
            }
        }

        constexpr float fastStep = kTwoPi / 16.0f;
        check(simulate_uniform_circle(17, fastStep, magnitude), "fast full circle triggers");
        {
            CircleSpinAccumulatorState state{};
            float angle = 0.0f;
            int triggers = 0;
            for (int i = 0; i < 17; ++i) {
                if (i > 0) {
                    angle = wrap_pi(angle + fastStep);
                }
                triggers += step_circle_spin_accumulator(state, angle, magnitude, true) ? 1 : 0;
            }
            check(triggers == 1, "fast full circle triggers exactly once");
        }

        check(simulate_steps(straight_line_angles(30, -0.1f, 0.1f), magnitude) == 0, "straight running never spins");
        check(simulate_steps(straight_line_angles(24, 0.0f, 0.55f), magnitude) == 0, "gentle curve never spins");

        std::vector<float> reversal;
        reversal.push_back(0.0f);
        for (int i = 0; i < 12; ++i) {
            reversal.push_back(0.35f);
        }
        for (int i = 0; i < 12; ++i) {
            reversal.push_back(-0.35f);
        }
        check(simulate_steps(reversal, magnitude) == 0, "single 180 reversal never spins");

        std::vector<float> wiggle;
        wiggle.push_back(0.0f);
        for (int i = 0; i < 20; ++i) {
            wiggle.push_back((i % 2 == 0) ? 0.5f : -0.5f);
        }
        check(simulate_steps(wiggle, magnitude) == 0, "left-right oscillation never spins");

        CircleSpinAccumulatorState state{};
        float angle = 0.0f;
        for (int i = 0; i < 20; ++i) {
            if (i > 0) {
                angle = wrap_pi(angle + 0.25f);
            }
            check(!step_circle_spin_accumulator(state, angle, magnitude, true), "slow partial arc does not trigger");
        }

        reset_circle_spin_accumulator(state);
        check(!step_circle_spin_accumulator(state, kPi, magnitude, true), "snap from neutral seeds without accumulating");
        check(state.accumulatedRadians == 0.0f && state.hasPrevAngle, "neutral-to-pi is a seed frame only");

        reset_circle_spin_accumulator(state);
        angle = 0.0f;
        bool sawTrigger = false;
        for (int i = 0; i < 17; ++i) {
            if (i > 0) {
                angle = wrap_pi(angle + fastStep);
            }
            if (step_circle_spin_accumulator(state, angle, magnitude, true)) {
                sawTrigger = true;
                break;
            }
        }
        check(sawTrigger, "full circle should trigger during cooldown seeding");
        check(state.cooldownFrames == kCircleSpinPostTriggerCooldownFrames, "trigger starts cooldown");

        int triggers = 0;
        angle = 0.0f;
        for (int i = 0; i < 17; ++i) {
            if (i > 0) {
                angle = wrap_pi(angle + fastStep);
            }
            triggers += step_circle_spin_accumulator(state, angle, magnitude, true) ? 1 : 0;
        }
        check(triggers == 0, "cooldown blocks immediate retrigger");
        while (state.cooldownFrames > 0u) {
            step_circle_spin_accumulator(state, angle, magnitude, false);
        }
        triggers = 0;
        for (int i = 0; i < 17; ++i) {
            if (i > 0) {
                angle = wrap_pi(angle + fastStep);
            }
            triggers += step_circle_spin_accumulator(state, angle, magnitude, true) ? 1 : 0;
        }
        check(triggers == 1 && state.accumulatedRadians < kCircleSpinRequiredRadians, "after cooldown a new circle can fire");

        {
            CircleSpinAccumulatorState neutralState{};
            float neutralAngle = 0.0f;
            for (int i = 0; i < 16; ++i) {
                if (i > 0) {
                    neutralAngle = wrap_pi(neutralAngle + fastStep);
                }
                check(!step_circle_spin_accumulator(neutralState, neutralAngle, 0.0f, true),
                      "neutral stick magnitude does not trigger");
            }
            check(neutralState.accumulatedRadians == 0.0f, "neutral stick magnitude resets progress");
        }

        std::cout << "nebula_modernized_movement_circle_tests: passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}