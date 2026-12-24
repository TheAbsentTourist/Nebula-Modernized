#include "galaxy/odyssey_quick_turnaround.h"
#include "galaxy/smo_snappier_movement.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using galaxy::modernized::galaxy_turnaround_duration_frames;
using galaxy::modernized::kGalaxyVanillaTurnReadyFrames;
using galaxy::modernized::kGalaxyVanillaTurnSlipFrames;
using galaxy::modernized::kQuickTurnaroundDurationScale;
using galaxy::modernized::midair_reverse_turn_deg_per_frame;
using galaxy::modernized::scale_turnaround_frames;
using galaxy::modernized::stabilize_signed_near_pi_deg;
using galaxy::modernized::standstill_residual_blocks_turnaround;
using galaxy::modernized::turn_ready_frames;
using galaxy::modernized::turn_slip_frames;
using galaxy::modernized::turnaround_anim_speed;
using galaxy::modernized::smo::PivotState;
using galaxy::modernized::smo::begin_pivot;
using galaxy::modernized::smo::step_pivot;

void check(bool ok, const char* message) {
    if (!ok) {
        throw std::runtime_error(message);
    }
}

void test_off_keeps_vanilla_galaxy_duration() {
    check(turn_ready_frames(10u, false) == 10u, "OFF keeps vanilla turn ready frames");
    check(turn_slip_frames(6u, false) == 6u, "OFF keeps vanilla turn slip frames");
    check(galaxy_turnaround_duration_frames(false) == 16u, "OFF duration is vanilla ready+slip");
    check(std::fabs(midair_reverse_turn_deg_per_frame(false) - 8.59f) < 1.0e-5f, "OFF midair reverse rate is vanilla");
}

void test_on_is_forty_percent_shorter_galaxy_turnaround() {
    check(std::fabs(kQuickTurnaroundDurationScale - 0.6f) < 1.0e-6f, "ON duration scale is 60% of Galaxy");
    check(scale_turnaround_frames(10u) == 6u, "ready frames 10 -> 6");
    check(scale_turnaround_frames(6u) == 4u, "slip frames 6 -> 4");
    check(turn_ready_frames(10u, true) == 6u, "ON ready frames shortened");
    check(turn_slip_frames(6u, true) == 4u, "ON slip frames shortened");

    const float vanilla = static_cast<float>(galaxy_turnaround_duration_frames(false));
    const float shorter = static_cast<float>(galaxy_turnaround_duration_frames(true));
    check(std::fabs(shorter / vanilla - 0.6f) < 0.05f, "ON turnaround duration is about 60% of Galaxy");
    check(std::fabs(turnaround_anim_speed() - (1.0f / 0.6f)) < 1.0e-5f, "ON skid animation plays 1/0.6 faster");
    check(midair_reverse_turn_deg_per_frame(true) > midair_reverse_turn_deg_per_frame(false),
          "ON midair reverse turn is faster than vanilla");
    check(midair_reverse_turn_deg_per_frame(true) < 180.0f, "ON midair reverse is a smooth step, not a 180 snap");
}

void test_no_instant_180_snap_in_short_turnaround() {
    const float max_step = midair_reverse_turn_deg_per_frame(true);
    float remaining = 180.0f;
    int frames = 0;
    while (remaining > 0.5f && frames < 64) {
        const float step = std::min(max_step, remaining);
        check(step < 90.0f, "each reverse step stays well below a 180 snap");
        remaining -= step;
        ++frames;
    }
    const int vanilla_frames = static_cast<int>(std::ceil(180.0f / midair_reverse_turn_deg_per_frame(false)));
    check(frames < vanilla_frames, "ON midair reverse finishes in fewer frames than vanilla");
    check(std::fabs(static_cast<float>(frames) / static_cast<float>(vanilla_frames) - 0.6f) < 0.12f,
          "ON midair reverse duration is about 60% of vanilla");
}

bool galaxy_turn_slip_can_arm(float walk_speed, float slip_speed, bool turn_brake) {
    return !turn_brake && walk_speed > slip_speed;
}

void test_standstill_residual_near_pi_does_not_reenter() {
    constexpr float kSlip = 0.25f;
    check(!galaxy_turn_slip_can_arm(0.0f, kSlip, false), "full stop cannot arm Galaxy turn-slip");
    check(!galaxy_turn_slip_can_arm(0.20f, kSlip, false), "residual speed below slip cannot arm turn-slip");
    check(!galaxy_turn_slip_can_arm(0.25f, kSlip, false), "speed at slip threshold cannot arm turn-slip");
    check(galaxy_turn_slip_can_arm(0.80f, kSlip, false), "running reverse above slip speed can still arm");

    check(standstill_residual_blocks_turnaround(0.0f, 180.0f, false, kSlip),
          "full stop with released stick blocks reverse re-entry");
    check(standstill_residual_blocks_turnaround(0.20f, 179.0f, true, kSlip),
          "residual speed below slip with near-pi angle blocks reverse re-entry");
    check(standstill_residual_blocks_turnaround(0.25f, -179.0f, true, kSlip),
          "speed at slip threshold with near -pi angle blocks reverse re-entry");
    check(!standstill_residual_blocks_turnaround(0.80f, 175.0f, true, kSlip),
          "running reverse above slip speed is still allowed");

    bool turn_brake = false;
    int brake_entries = 0;
    int facing_flips = 0;
    float facing = 0.0f;
    float walk = 0.20f;
    for (int frame = 0; frame < 120; ++frame) {
        const float stick_vs = (frame % 2 == 0) ? 179.0f : 181.0f;
        const float wrapped = stick_vs > 180.0f ? 360.0f - stick_vs : stick_vs;
        if (galaxy_turn_slip_can_arm(walk, kSlip, turn_brake) && wrapped >= 170.0f) {
            turn_brake = true;
            ++brake_entries;
            facing = facing == 0.0f ? 180.0f : 0.0f;
            ++facing_flips;
        }
        if (turn_brake) {
            turn_brake = false;
        }
        walk = std::max(0.0f, walk - 0.02f);
    }
    check(brake_entries == 0, "standstill residual near +/-pi does not re-enter brake");
    check(facing_flips == 0, "standstill residual near +/-pi does not flip facing");
}

void test_near_pi_signed_angle_does_not_oscillate() {
    float facing = 0.0f;
    const float stick = 180.0f;
    float latched = 0.0f;
    int sign_flips = 0;
    PivotState pivot{};
    begin_pivot(pivot, 180.0f);
    latched = pivot.latched_angle_diff_deg;
    for (int frame = 0; frame < 24; ++frame) {
        float raw = stick - facing;
        while (raw > 180.0f) {
            raw -= 360.0f;
        }
        while (raw < -180.0f) {
            raw += 360.0f;
        }
        if (std::fabs(std::fabs(raw) - 180.0f) < 0.5f) {
            raw = (frame % 2 == 0) ? 180.0f : -180.0f;
        }
        const float signed_deg = stabilize_signed_near_pi_deg(raw, latched);
        if (latched != 0.0f && latched * signed_deg < 0.0f) {
            ++sign_flips;
        }
        latched = signed_deg;
        const auto step = step_pivot(pivot, signed_deg);
        facing += step.rotation_deg;
        check(std::fabs(step.rotation_deg) < 90.0f, "standstill pivot never snaps 180 in one frame");
        if (step.finished) {
            break;
        }
    }
    check(sign_flips == 0, "near +/-pi signed angle keeps a stable turn sign");
    check(std::fabs(std::fabs(facing) - 180.0f) < 6.0f, "stabilized pivot still completes the reverse");
}

}  // namespace

int main() {
    try {
        test_off_keeps_vanilla_galaxy_duration();
        test_on_is_forty_percent_shorter_galaxy_turnaround();
        test_no_instant_180_snap_in_short_turnaround();
        test_standstill_residual_near_pi_does_not_reenter();
        test_near_pi_signed_angle_does_not_oscillate();
        std::cout << "nebula_modernized_odyssey_quick_turnaround_tests: passed\n";
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "nebula_modernized_odyssey_quick_turnaround_tests: " << ex.what() << '\n';
        return 1;
    }
}
