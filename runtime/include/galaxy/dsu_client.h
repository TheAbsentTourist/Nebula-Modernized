// SPDX-License-Identifier: GPL-3.0-only
#pragma once

// Motion from a cemuhook DSU server (dsu_protocol.h), such as SC2DSU for the Steam Controllers. One worker thread
// subscribes to the server over UDP, renews the subscription every second, and runs the chosen slot's samples through
// the same motion filter the HID controllers use (switch_controller.h SwitchMotion: gyro bias at rest, gravity, shake,
// world-space pointer). The input consumer copies the result and attaches it to the controller in use when that
// controller has no motion sensors of its own (host_input.cpp), so Steam Input's virtual Xbox controller points,
// shakes and tilts with the Steam Controller's gyro while its buttons and sticks still arrive through XInput.
//
// Settings: dsu.ini in Nebula's data folder (%LOCALAPPDATA%\Nebula), written with the defaults when missing and read
// again when it changes. NEBULA_DSU=0 turns the client off; NEBULA_DSU_SERVER=host[:port] overrides the server.

#include "galaxy/dsu_protocol.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace galaxy::host {

struct DsuMotionState {
    bool live = false;
    std::uint8_t server_slot = 0;
    float gyro_x = 0.0f;
    float gyro_y = 0.0f;
    std::uint64_t shake_until_us = 0;
    std::array<float, 3> gravity{0.0f, 1.0f, 0.0f};
    bool gravity_valid = false;
    bool gyro_pointer = true;
    bool tilt = true;
    input::dsu::ShakeTarget shake = input::dsu::ShakeTarget::Remote;
};

// One pad the DSU consumer may attach motion to (no native IMU).
struct DsuMotionAttachCandidate {
    bool connected = false;
    bool has_native_imu = false;
    bool has_input = false;
    bool is_xbox = false;
    std::uint64_t pad_key = 0;
};

// The pad index that should receive DSU motion, if any. Updates `sticky_target_key` when a sensorless pad has input.
[[nodiscard]] std::optional<std::size_t> pick_dsu_motion_pad(std::span<const DsuMotionAttachCandidate> pads,
                                                             std::uint64_t& sticky_target_key) noexcept;

void ensure_dsu_client_started() noexcept;
void shutdown_dsu_client() noexcept;
bool read_dsu_motion(DsuMotionState& out, bool consume) noexcept;

}  // namespace galaxy::host