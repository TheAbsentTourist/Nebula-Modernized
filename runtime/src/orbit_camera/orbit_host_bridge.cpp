// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/orbit_camera/orbit_host_bridge.h"

#include <bit>

namespace galaxy::orbit_camera {
namespace {

std::atomic<std::uint32_t> g_host_packed{0u};
std::atomic<std::int32_t> g_host_star_mode{25};
std::atomic<std::uint32_t> g_host_mouse{0u};

std::atomic<bool> g_game_enabled{false};
std::atomic<bool> g_game_input_active{false};
std::atomic<bool> g_game_look_on{false};
std::atomic<std::uint32_t> g_game_look_scale_bits{0u};
std::atomic<bool> g_game_game_view{false};
std::atomic<bool> g_game_menu_inject{false};
std::atomic<std::uint32_t> g_game_pointer_x_bits{0u};
std::atomic<std::uint32_t> g_game_pointer_y_bits{0u};
std::atomic<std::uint32_t> g_game_play_flags{0u};
std::atomic<std::uint32_t> g_game_menu_flags{0u};

std::atomic<bool> g_game_frame_look_on{false};
std::atomic<std::uint32_t> g_game_frame_look_yaw_bits{0u};
std::atomic<std::uint32_t> g_game_frame_look_pitch_bits{0u};

std::uint32_t pack_host_flags(bool focused, bool menu_open) noexcept {
    std::uint32_t v = 0u;
    if (focused) {
        v |= 1u;
    }
    if (menu_open) {
        v |= 2u;
    }
    return v;
}

void unpack_host_flags(std::uint32_t v, bool* focused, bool* menu_open) noexcept {
    *focused = (v & 1u) != 0u;
    *menu_open = (v & 2u) != 0u;
}

std::uint32_t float_bits(float v) noexcept {
    return std::bit_cast< std::uint32_t >(v);
}

float bits_float(std::uint32_t v) noexcept {
    return std::bit_cast< float >(v);
}

}  // namespace

void set_orbit_host_frame(const OrbitHostFrame& frame) noexcept {
    g_host_packed.store(pack_host_flags(frame.window_focused, frame.host_menu_open), std::memory_order_release);
    g_host_star_mode.store(frame.star_pointer_mode, std::memory_order_release);
    g_host_mouse.store(frame.mouse_buttons, std::memory_order_release);
}

OrbitHostFrame orbit_host_frame() noexcept {
    OrbitHostFrame out{};
    const std::uint32_t packed = g_host_packed.load(std::memory_order_acquire);
    unpack_host_flags(packed, &out.window_focused, &out.host_menu_open);
    out.star_pointer_mode = g_host_star_mode.load(std::memory_order_acquire);
    out.mouse_buttons = g_host_mouse.load(std::memory_order_acquire);
    return out;
}

void publish_orbit_game_bridge(const OrbitGameBridge& bridge) noexcept {
    g_game_enabled.store(bridge.enabled, std::memory_order_release);
    g_game_input_active.store(bridge.input_active, std::memory_order_release);
    g_game_look_on.store(bridge.look_on, std::memory_order_release);
    g_game_look_scale_bits.store(float_bits(bridge.look_scale), std::memory_order_release);
    g_game_game_view.store(bridge.game_view, std::memory_order_release);
    g_game_menu_inject.store(bridge.menu_inject, std::memory_order_release);
    g_game_pointer_x_bits.store(float_bits(bridge.pointer_x), std::memory_order_release);
    g_game_pointer_y_bits.store(float_bits(bridge.pointer_y), std::memory_order_release);
    std::uint32_t play = 0u;
    if (bridge.play_aiming) {
        play |= 1u;
    }
    if (bridge.play_bits) {
        play |= 2u;
    }
    g_game_play_flags.store(play, std::memory_order_release);
    std::uint32_t menu = 0u;
    if (bridge.menu_was) {
        menu |= 1u;
    }
    if (bridge.menu_left_was) {
        menu |= 2u;
    }
    if (bridge.menu_click_blocked) {
        menu |= 4u;
    }
    g_game_menu_flags.store(menu, std::memory_order_release);
}

OrbitGameBridge orbit_game_bridge() noexcept {
    OrbitGameBridge out{};
    out.enabled = g_game_enabled.load(std::memory_order_acquire);
    out.input_active = g_game_input_active.load(std::memory_order_acquire);
    out.look_on = g_game_look_on.load(std::memory_order_acquire);
    out.look_scale = bits_float(g_game_look_scale_bits.load(std::memory_order_acquire));
    out.game_view = g_game_game_view.load(std::memory_order_acquire);
    out.menu_inject = g_game_menu_inject.load(std::memory_order_acquire);
    out.pointer_x = bits_float(g_game_pointer_x_bits.load(std::memory_order_acquire));
    out.pointer_y = bits_float(g_game_pointer_y_bits.load(std::memory_order_acquire));
    const std::uint32_t play = g_game_play_flags.load(std::memory_order_acquire);
    out.play_aiming = (play & 1u) != 0u;
    out.play_bits = (play & 2u) != 0u;
    const std::uint32_t menu = g_game_menu_flags.load(std::memory_order_acquire);
    out.menu_was = (menu & 1u) != 0u;
    out.menu_left_was = (menu & 2u) != 0u;
    out.menu_click_blocked = (menu & 4u) != 0u;
    return out;
}

void publish_orbit_game_look(const OrbitGameLook& look) noexcept {
    g_game_frame_look_on.store(look.on, std::memory_order_release);
    g_game_frame_look_yaw_bits.store(float_bits(look.yaw), std::memory_order_release);
    g_game_frame_look_pitch_bits.store(float_bits(look.pitch), std::memory_order_release);
}

OrbitGameLook orbit_game_look() noexcept {
    OrbitGameLook out{};
    out.on = g_game_frame_look_on.load(std::memory_order_acquire);
    out.yaw = bits_float(g_game_frame_look_yaw_bits.load(std::memory_order_acquire));
    out.pitch = bits_float(g_game_frame_look_pitch_bits.load(std::memory_order_acquire));
    return out;
}

}  // namespace galaxy::orbit_camera