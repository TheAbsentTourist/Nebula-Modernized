// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <cstdint>

namespace galaxy::preview_scene_pose {

struct Pose {
    std::uint32_t flags = 0u;
    float mario_x = 0.0f;
    float mario_y = 0.0f;
    float mario_z = 0.0f;
    float mario_front_x = 0.0f;
    float mario_front_y = 0.0f;
    float mario_front_z = 1.0f;
    float cam_eye_x = 0.0f;
    float cam_eye_y = 0.0f;
    float cam_eye_z = 0.0f;
    float cam_forward_x = 0.0f;
    float cam_forward_y = 0.0f;
    float cam_forward_z = 1.0f;
    float cam_up_x = 0.0f;
    float cam_up_y = 1.0f;
    float cam_up_z = 0.0f;
    float orbit_yaw = 0.0f;
    float orbit_pitch = 0.0f;
};

inline constexpr std::uint32_t kApplyMario = 1u;
inline constexpr std::uint32_t kApplyCamera = 2u;
inline constexpr std::uint32_t kHasOrbit = 4u;

void request_apply(const Pose& pose) noexcept;
[[nodiscard]] bool take_apply(Pose& out) noexcept;
void request_read() noexcept;
[[nodiscard]] bool read_wanted() noexcept;
void submit_read(const Pose& pose) noexcept;
[[nodiscard]] bool take_read_result(Pose& out) noexcept;
void request_release_camera() noexcept;
[[nodiscard]] bool take_release_camera() noexcept;
void clear() noexcept;

}  // namespace galaxy::preview_scene_pose