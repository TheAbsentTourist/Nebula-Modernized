// SPDX-License-Identifier: GPL-3.0-only
// Eased recenter adapted from keepvaibin/NebulaFreeCam (GPL-3.0), camera.c (start_ease / ease_step).

#pragma once

#include <nebula_geometry.hpp>

namespace NebulaOrbit {

constexpr f32 kRecenterEaseSeconds = 0.28f;

struct RecenterEase {
    bool active = false;
    f32 time = 0.0f;
    f32 length = 0.0f;
    Vec3f target_dir{};
    f32 target_pitch = 0.0f;
    bool yaw = false;
};

RecenterEase recenterEaseIdle();
RecenterEase recenterEaseBegin(const Vec3f& target_dir, f32 target_pitch, f32 length_seconds);
struct RecenterEaseStep {
    Vec3f dir{};
    bool done = true;
    RecenterEase ease{};
};
RecenterEaseStep recenterEaseStep(const RecenterEase& ease, const Vec3f& dir, const Vec3f& up);

}  // namespace NebulaOrbit