// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/orbit_camera/orbit_host_bridge.h"

#include <nebula_game_api.h>

#include <atomic>
#include <cstring>

namespace galaxy::orbit_camera {
namespace {

std::atomic<std::uint32_t> g_host_packed{0u};
std::atomic<std::int32_t> g_host_star_mode{25};
std::atomic<std::uint32_t> g_host_mouse{0u};
std::atomic<std::uint32_t> g_host_pad_mouse{0u};
std::atomic<std::uint32_t> g_host_pointer_x_bits{0u};
std::atomic<std::uint32_t> g_host_pointer_y_bits{0u};

std::atomic<bool> g_game_enabled{false};
std::atomic<bool> g_game_input_active{false};
std::atomic<bool> g_game_look_on{false};
std::atomic<std::uint32_t> g_game_look_scale_bits{0u};
std::atomic<bool> g_game_game_view{false};
std::atomic<bool> g_game_menu_inject{false};
std::atomic<std::uint32_t> g_game_pointer_x_bits{0u};
std::atomic<std::uint32_t> g_game_pointer_y_bits{0u};
std::atomic<bool> g_game_play_aiming{false};
std::atomic<bool> g_game_play_bits{false};
std::atomic<bool> g_game_menu_click_blocked{false};
std::atomic<bool> g_game_menu_active{false};
std::atomic<bool> g_game_holds_player{false};
std::atomic<std::uint32_t> g_game_bridge_seq{0u};

std::atomic<bool> g_game_frame_look_on{false};
std::atomic<std::uint8_t> g_game_frame_look_device{0u};
std::atomic<std::uint32_t> g_game_frame_look_yaw_bits{0u};
std::atomic<std::uint32_t> g_game_frame_look_pitch_bits{0u};
std::atomic<std::uint32_t> g_game_look_seq{0u};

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
    std::uint32_t bits = 0u;
    std::memcpy(&bits, &v, sizeof(bits));
    return bits;
}

float bits_float(std::uint32_t v) noexcept {
    float f = 0.0f;
    std::memcpy(&f, &v, sizeof(f));
    return f;
}

OrbitGameBridge load_game_bridge() noexcept {
    OrbitGameBridge out{};
    for (;;) {
        const std::uint32_t seq1 = g_game_bridge_seq.load(std::memory_order_acquire);
        if ((seq1 & 1u) != 0u) {
            continue;
        }
        out.enabled = g_game_enabled.load(std::memory_order_relaxed);
        out.input_active = g_game_input_active.load(std::memory_order_relaxed);
        out.look_on = g_game_look_on.load(std::memory_order_relaxed);
        out.look_scale = bits_float(g_game_look_scale_bits.load(std::memory_order_relaxed));
        out.game_view = g_game_game_view.load(std::memory_order_relaxed);
        out.menu_inject = g_game_menu_inject.load(std::memory_order_relaxed);
        out.pointer_x = bits_float(g_game_pointer_x_bits.load(std::memory_order_relaxed));
        out.pointer_y = bits_float(g_game_pointer_y_bits.load(std::memory_order_relaxed));
        out.play_aiming = g_game_play_aiming.load(std::memory_order_relaxed);
        out.play_bits = g_game_play_bits.load(std::memory_order_relaxed);
        out.menu_click_blocked = g_game_menu_click_blocked.load(std::memory_order_relaxed);
        out.game_menu_active = g_game_menu_active.load(std::memory_order_relaxed);
        out.holds_player = g_game_holds_player.load(std::memory_order_relaxed);
        std::atomic_thread_fence(std::memory_order_acquire);
        const std::uint32_t seq2 = g_game_bridge_seq.load(std::memory_order_relaxed);
        if (seq1 == seq2) {
            return out;
        }
    }
}

void store_game_bridge(const OrbitGameBridge& bridge) noexcept {
    g_game_bridge_seq.fetch_add(1u, std::memory_order_relaxed);
    std::atomic_thread_fence(std::memory_order_release);
    g_game_enabled.store(bridge.enabled, std::memory_order_relaxed);
    g_game_input_active.store(bridge.input_active, std::memory_order_relaxed);
    g_game_look_on.store(bridge.look_on, std::memory_order_relaxed);
    g_game_look_scale_bits.store(float_bits(bridge.look_scale), std::memory_order_relaxed);
    g_game_game_view.store(bridge.game_view, std::memory_order_relaxed);
    g_game_menu_inject.store(bridge.menu_inject, std::memory_order_relaxed);
    g_game_pointer_x_bits.store(float_bits(bridge.pointer_x), std::memory_order_relaxed);
    g_game_pointer_y_bits.store(float_bits(bridge.pointer_y), std::memory_order_relaxed);
    g_game_play_aiming.store(bridge.play_aiming, std::memory_order_relaxed);
    g_game_play_bits.store(bridge.play_bits, std::memory_order_relaxed);
    g_game_menu_click_blocked.store(bridge.menu_click_blocked, std::memory_order_relaxed);
    g_game_menu_active.store(bridge.game_menu_active, std::memory_order_relaxed);
    g_game_holds_player.store(bridge.holds_player, std::memory_order_relaxed);
    g_game_bridge_seq.fetch_add(1u, std::memory_order_release);
}

}  // namespace

void set_orbit_host_frame(const OrbitHostFrame& frame) noexcept {
    g_host_packed.store(pack_host_flags(frame.window_focused, frame.host_menu_open), std::memory_order_release);
    g_host_star_mode.store(frame.star_pointer_mode, std::memory_order_release);
    g_host_mouse.store(frame.mouse_buttons, std::memory_order_release);
}

void set_orbit_host_pad_mouse_buttons(std::uint32_t buttons) noexcept {
    g_host_pad_mouse.store(buttons & 0x1Fu, std::memory_order_release);
}

void set_orbit_host_pointer_sample(float x, float y) noexcept {
    g_host_pointer_x_bits.store(float_bits(x), std::memory_order_release);
    g_host_pointer_y_bits.store(float_bits(y), std::memory_order_release);
}

OrbitHostFrame orbit_host_frame() noexcept {
    OrbitHostFrame out{};
    const std::uint32_t packed = g_host_packed.load(std::memory_order_acquire);
    unpack_host_flags(packed, &out.window_focused, &out.host_menu_open);
    out.star_pointer_mode = g_host_star_mode.load(std::memory_order_acquire);
    out.mouse_buttons = g_host_mouse.load(std::memory_order_acquire) | g_host_pad_mouse.load(std::memory_order_acquire);
    out.pointer_x = bits_float(g_host_pointer_x_bits.load(std::memory_order_acquire));
    out.pointer_y = bits_float(g_host_pointer_y_bits.load(std::memory_order_acquire));
    return out;
}

void publish_orbit_game_bridge(const OrbitGameBridge& bridge) noexcept {
    store_game_bridge(bridge);
}

OrbitGameBridge orbit_game_bridge() noexcept {
    return load_game_bridge();
}

void publish_orbit_game_look(const OrbitGameLook& look) noexcept {
    g_game_look_seq.fetch_add(1u, std::memory_order_relaxed);
    std::atomic_thread_fence(std::memory_order_release);
    g_game_frame_look_on.store(look.on, std::memory_order_relaxed);
    g_game_frame_look_device.store(look.device, std::memory_order_relaxed);
    g_game_frame_look_yaw_bits.store(float_bits(look.yaw), std::memory_order_relaxed);
    g_game_frame_look_pitch_bits.store(float_bits(look.pitch), std::memory_order_relaxed);
    g_game_look_seq.fetch_add(1u, std::memory_order_release);
}

OrbitGameLook orbit_game_look() noexcept {
    OrbitGameLook out{};
    for (;;) {
        const std::uint32_t seq1 = g_game_look_seq.load(std::memory_order_acquire);
        if ((seq1 & 1u) != 0u) {
            continue;
        }
        out.on = g_game_frame_look_on.load(std::memory_order_relaxed);
        out.device = g_game_frame_look_device.load(std::memory_order_relaxed);
        out.yaw = bits_float(g_game_frame_look_yaw_bits.load(std::memory_order_relaxed));
        out.pitch = bits_float(g_game_frame_look_pitch_bits.load(std::memory_order_relaxed));
        std::atomic_thread_fence(std::memory_order_acquire);
        const std::uint32_t seq2 = g_game_look_seq.load(std::memory_order_relaxed);
        if (seq1 == seq2) {
            return out;
        }
    }
}

extern "C" void nebula_orbit_publish_game_bridge(void* user, const NebulaOrbitGameBridge* bridge) {
    static_cast<void>(user);
    if (bridge == nullptr) {
        return;
    }
    OrbitGameBridge out{};
    out.enabled = bridge->enabled != 0u;
    out.input_active = bridge->input_active != 0u;
    out.look_on = bridge->look_on != 0u;
    out.game_view = bridge->game_view != 0u;
    out.menu_inject = bridge->menu_inject != 0u;
    out.play_aiming = bridge->play_aiming != 0u;
    out.play_bits = bridge->play_bits != 0u;
    out.menu_click_blocked = bridge->menu_click_blocked != 0u;
    out.game_menu_active = bridge->game_menu_active != 0u;
    out.holds_player = bridge->holds_player != 0u;
    out.look_scale = bridge->look_scale;
    out.pointer_x = bridge->pointer_x;
    out.pointer_y = bridge->pointer_y;
    publish_orbit_game_bridge(out);
}

extern "C" void nebula_orbit_publish_game_look(void* user, const NebulaOrbitGameLook* look) {
    static_cast<void>(user);
    if (look == nullptr) {
        return;
    }
    OrbitGameLook out{};
    out.on = look->on != 0u;
    out.device = look->reserved[0];
    out.yaw = look->yaw;
    out.pitch = look->pitch;
    publish_orbit_game_look(out);
}

extern "C" void nebula_orbit_game_bridge(void* user, NebulaOrbitGameBridge* out) {
    static_cast<void>(user);
    if (out == nullptr) {
        return;
    }
    const OrbitGameBridge bridge = orbit_game_bridge();
    out->enabled = bridge.enabled ? 1u : 0u;
    out->input_active = bridge.input_active ? 1u : 0u;
    out->look_on = bridge.look_on ? 1u : 0u;
    out->game_view = bridge.game_view ? 1u : 0u;
    out->menu_inject = bridge.menu_inject ? 1u : 0u;
    out->play_aiming = bridge.play_aiming ? 1u : 0u;
    out->play_bits = bridge.play_bits ? 1u : 0u;
    out->menu_click_blocked = bridge.menu_click_blocked ? 1u : 0u;
    out->game_menu_active = bridge.game_menu_active ? 1u : 0u;
    out->holds_player = bridge.holds_player ? 1u : 0u;
    out->look_scale = bridge.look_scale;
    out->pointer_x = bridge.pointer_x;
    out->pointer_y = bridge.pointer_y;
}

extern "C" void nebula_orbit_host_frame(void* user, NebulaOrbitHostFrame* out) {
    static_cast<void>(user);
    if (out == nullptr) {
        return;
    }
    const OrbitHostFrame frame = orbit_host_frame();
    out->window_focused = frame.window_focused ? 1u : 0u;
    out->host_menu_open = frame.host_menu_open ? 1u : 0u;
    out->star_pointer_mode = frame.star_pointer_mode;
    out->mouse_buttons = frame.mouse_buttons;
    out->pointer_x = frame.pointer_x;
    out->pointer_y = frame.pointer_y;
}

extern "C" void nebula_orbit_game_look(void* user, NebulaOrbitGameLook* out) {
    static_cast<void>(user);
    if (out == nullptr) {
        return;
    }
    const OrbitGameLook look = orbit_game_look();
    out->on = look.on ? 1u : 0u;
    out->reserved[0] = look.device;
    out->reserved[1] = out->reserved[2] = 0u;
    out->yaw = look.yaw;
    out->pitch = look.pitch;
}

}  // namespace galaxy::orbit_camera