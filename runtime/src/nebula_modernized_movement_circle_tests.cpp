#include "galaxy/circle_spin_accumulator.h"

#include <cmath>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
using galaxy::modernized::CircleSpinAccumulatorState;
using galaxy::modernized::circle_spin_consume_override_buffer;
using galaxy::modernized::circle_spin_gesture_has_progress;
using galaxy::modernized::circle_spin_override_buffer_active;
using galaxy::modernized::circle_spin_pair_triangle_area;
using galaxy::modernized::circle_spin_should_trigger_buffered_spin;
using galaxy::modernized::circle_spin_suppresses_quick_turn;
using galaxy::modernized::circle_spin_window_endpoints_within_arc;
using galaxy::modernized::circle_spin_window_signed_area;
using galaxy::modernized::kCircleSpinEndpointDotMin;
using galaxy::modernized::kCircleSpinMinSignedArea;
using galaxy::modernized::kCircleSpinMinWindowFrames;
using galaxy::modernized::kCircleSpinOverrideBufferFrames;
using galaxy::modernized::circle_spin_history_push;
using galaxy::modernized::reset_circle_spin_accumulator;
using galaxy::modernized::step_circle_spin_accumulator;

constexpr float kTwoPi = 6.283185307f;
constexpr float kPi = 3.14159265f;

void check(bool ok, const char* message) {
    if (!ok) {
        throw std::runtime_error(message);
    }
}

void push_xy(CircleSpinAccumulatorState& state, float x, float y, bool movementActive = true) {
    (void)step_circle_spin_accumulator(state, x, y, movementActive);
}

void push_angle(CircleSpinAccumulatorState& state, float angle, float magnitude, bool movementActive = true) {
    push_xy(state, magnitude * std::cos(angle), magnitude * std::sin(angle), movementActive);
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

bool run_analog_rotation(int frames, float radiansPerFrame, float magnitude, CircleSpinAccumulatorState* endState = nullptr) {
    CircleSpinAccumulatorState state{};
    float angle = 0.0f;
    bool validated = false;
    for (int i = 0; i < frames; ++i) {
        if (i > 0) {
            angle = wrap_pi(angle + radiansPerFrame);
        }
        if (step_circle_spin_accumulator(state, magnitude * std::cos(angle), magnitude * std::sin(angle), true)) {
            validated = true;
        }
    }
    if (endState != nullptr) {
        *endState = state;
    }
    return validated;
}

bool run_wasd_octagon(int framesPerKey, float magnitude, int laps) {
    static const float dirs[8][2] = {
        {1.0f, 0.0f},
        {0.70710678f, 0.70710678f},
        {0.0f, 1.0f},
        {-0.70710678f, 0.70710678f},
        {-1.0f, 0.0f},
        {-0.70710678f, -0.70710678f},
        {0.0f, -1.0f},
        {0.70710678f, -0.70710678f},
    };

    CircleSpinAccumulatorState state{};
    bool validated = false;
    for (int lap = 0; lap < laps; ++lap) {
        for (int key = 0; key < 8; ++key) {
            for (int hold = 0; hold < framesPerKey; ++hold) {
                if (step_circle_spin_accumulator(state, dirs[key][0] * magnitude, dirs[key][1] * magnitude, true)) {
                    validated = true;
                }
            }
        }
    }
    return validated;
}

int count_buffered_triggers(int bufferFrames, const std::vector<bool>& eligibleFrames) {
    CircleSpinAccumulatorState state{};
    state.spinOverrideBufferFrames = static_cast<std::uint8_t>(bufferFrames);
    int triggers = 0;
    for (bool eligible : eligibleFrames) {
        if (circle_spin_should_trigger_buffered_spin(state, eligible)) {
            triggers++;
        }
        if (state.spinOverrideBufferFrames > 0u) {
            state.spinOverrideBufferFrames = static_cast<std::uint8_t>(state.spinOverrideBufferFrames - 1u);
        }
    }
    return triggers;
}
}  // namespace

int main() {
    try {
        check(circle_spin_pair_triangle_area(1.0f, 0.0f, 0.0f, 1.0f) >= kCircleSpinMinSignedArea * 0.1f - 0.01f,
              "90 degree unit cross area is 0.5");

        {
            CircleSpinAccumulatorState state{};
            float angle = 0.0f;
            for (int i = 0; i < 11; ++i) {
                push_angle(state, angle, 1.0f);
                angle += kPi / 2.0f;
            }
            check(state.historyCount == 11u, "eleven samples for 90-degree ladder");
            const float area11 = circle_spin_window_signed_area(state, 11u);
            check(area11 >= kCircleSpinMinSignedArea, "ten 90-degree transitions reach signed area 5");

            CircleSpinAccumulatorState closed{};
            constexpr int kSteps = 32;
            for (int i = 0; i < kSteps; ++i) {
                const float a = (kTwoPi * 2.0f * static_cast<float>(i)) / static_cast<float>(kSteps);
                circle_spin_history_push(closed, std::cos(a), std::sin(a));
            }
            check(closed.historyCount == static_cast<std::uint8_t>(kSteps), "closed double rotation length");
            check(circle_spin_window_endpoints_within_arc(closed, closed.historyCount),
                  "endpoint dot passes when path returns near start");
            check(std::fabs(circle_spin_window_signed_area(closed, closed.historyCount)) >= kCircleSpinMinSignedArea,
                  "closed double rotation meets signed area threshold");
        }

        {
            CircleSpinAccumulatorState state{};
            push_xy(state, 1.0f, 0.0f);
            push_xy(state, -1.0f, 0.0f);
            const float area = circle_spin_window_signed_area(state, state.historyCount);
            check(std::fabs(area) < kCircleSpinMinSignedArea, "W to S line reversal stays under area threshold");
            check(!circle_spin_suppresses_quick_turn(state), "W to S does not suppress quick turn");
        }

        {
            CircleSpinAccumulatorState state{};
            push_xy(state, 1.0f, 0.0f);
            push_xy(state, std::cos(2.5f), std::sin(2.5f));
            if (state.historyCount >= 2u) {
                const float dot = (1.0f * std::cos(2.5f)) / std::sqrt(std::cos(2.5f) * std::cos(2.5f) + std::sin(2.5f) * std::sin(2.5f));
                check((dot >= kCircleSpinEndpointDotMin) == circle_spin_window_endpoints_within_arc(state, 2u),
                      "endpoint dot threshold matches helper");
            }
        }

        {
            CircleSpinAccumulatorState state{};
            push_xy(state, 0.05f, 0.0f);
            push_xy(state, 0.0f, 0.05f);
            const float area = circle_spin_window_signed_area(state, 2u);
            check(area != 0.0f, "sub-dead-zone non-zero samples contribute area");
        }

        {
            CircleSpinAccumulatorState state{};
            constexpr float rate = kTwoPi * 2.2f / 65.0f;
            bool validated = false;
            for (int i = 0; i < 65; ++i) {
                push_angle(state, rate * static_cast<float>(i), 1.0f);
                if (circle_spin_override_buffer_active(state)) {
                    validated = true;
                    break;
                }
            }
            check(validated, "long continuous rotation validates with SMO area rule");
            check(state.historyCount == 1u, "pre-validation history is trimmed after validate");
            check(state.spinOverrideBufferFrames == kCircleSpinOverrideBufferFrames,
                  "validation arms 30-frame override buffer");
        }

        {
            CircleSpinAccumulatorState first{};
            constexpr float rate = kTwoPi * 2.2f / 65.0f;
            bool validated = false;
            for (int i = 0; i < 65; ++i) {
                push_angle(first, rate * static_cast<float>(i), 1.0f);
                if (circle_spin_override_buffer_active(first)) {
                    validated = true;
                    break;
                }
            }
            check(validated, "first gesture validates");
            const std::uint8_t afterFirst = first.historyCount;
            check(afterFirst == 1u, "post-validation history retains only validation frame");
            for (int i = 0; i < 40; ++i) {
                push_angle(first, rate * static_cast<float>(i), 1.0f);
            }
            check(first.historyCount == static_cast<std::uint8_t>(afterFirst + 40u),
                  "history only grows from validation frame onward");
        }

        {
            std::vector<bool> eligible(35, false);
            eligible[2] = true;
            eligible[10] = true;
            eligible[20] = true;
            check(count_buffered_triggers(30, eligible) == 3, "buffer fires on eligible running/brake frames");
            std::vector<bool> none(35, false);
            check(count_buffered_triggers(30, none) == 0, "buffer expires without eligible movement");
            std::vector<bool> all(40, true);
            check(count_buffered_triggers(30, all) == 30, "buffer lasts 30 frames");
        }

        {
            CircleSpinAccumulatorState state{};
            state.spinOverrideBufferFrames = kCircleSpinOverrideBufferFrames;
            check(circle_spin_should_trigger_buffered_spin(state, true), "armed buffer fires when eligible");
            circle_spin_consume_override_buffer(state);
            check(!circle_spin_should_trigger_buffered_spin(state, true),
                  "consumed buffer does not fire again on later eligible frames");
            check(!circle_spin_override_buffer_active(state), "consume clears override buffer");
        }

        check(run_wasd_octagon(4, 1.0f, 2), "WASD double octagon (4 frames/key) satisfies area and 31-frame window");
        check(!run_wasd_octagon(2, 1.0f, 1), "WASD single octagon at 2 frames/key is under 31-frame minimum");

        {
            CircleSpinAccumulatorState shortTap{};
            const int wds[] = {0, 2, 4};
            for (int oct : wds) {
                push_angle(shortTap, kPi / 4.0f * static_cast<float>(oct * 2), 1.0f);
            }
            check(!circle_spin_suppresses_quick_turn(shortTap), "three-tap WASD without length does not suppress");

            CircleSpinAccumulatorState swirl{};
            for (int oct = 0; oct < 8; ++oct) {
                for (int hold = 0; hold < 3; ++hold) {
                    push_angle(swirl, kPi / 4.0f * static_cast<float>(oct), 1.0f);
                }
            }
            check(circle_spin_suppresses_quick_turn(swirl), "long WASD swirl suppresses turnaround mid-gesture");
        }

        {
            CircleSpinAccumulatorState state{};
            constexpr float mag = 1.0f;
            constexpr float rate = kTwoPi * 2.0f / 62.0f;
            bool saw = false;
            for (int i = 0; i < 62; ++i) {
                const float angle = rate * static_cast<float>(i);
                if (step_circle_spin_accumulator(state, mag * std::cos(angle), mag * std::sin(angle), true)) {
                    saw = true;
                    break;
                }
            }
            check(saw, "two rotations in 62 frames reaches area threshold within window");
        }

        {
            CircleSpinAccumulatorState state{};
            constexpr float rate = kTwoPi * 2.2f / 65.0f;
            for (int i = 0; i < 65; ++i) {
                push_angle(state, rate * static_cast<float>(i), 1.0f);
                if (circle_spin_override_buffer_active(state)) {
                    break;
                }
            }
            check(circle_spin_override_buffer_active(state), "rotation run validates");
            check(state.historyCount == 1u, "validation clears reusable pre-validation history");
        }

        check(run_analog_rotation(18, kTwoPi / 18.0f, 1.0f) == false,
              "single rotation in 18 frames cannot satisfy 31-frame minimum");

        std::cout << "nebula_modernized_movement_circle_tests: passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}