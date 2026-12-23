// Host ↔ game orbit camera state (atomics): menu pointer context from the host each frame; play
// inject and look mode from the game each update. Linked in the game module and nebula_native_host.
#pragma once

#include <atomic>
#include <cstdint>

namespace galaxy::orbit_camera {

struct OrbitHostFrame {
    bool window_focused = true;
    bool host_menu_open = false;
    std::int32_t star_pointer_mode = 25;
    std::uint32_t mouse_buttons = 0u;
};

struct OrbitGameBridge {
    bool enabled = false;
    bool input_active = false;
    bool look_on = false;
    float look_scale = 0.4f;
    bool game_view = false;
    bool menu_inject = false;
    float pointer_x = 0.0f;
    float pointer_y = 0.0f;
    bool play_aiming = false;
    bool play_bits = false;
    bool menu_was = false;
    bool menu_left_was = false;
    bool menu_click_blocked = false;
    bool game_menu_active = false;
};

void set_orbit_host_frame(const OrbitHostFrame& frame) noexcept;
[[nodiscard]] OrbitHostFrame orbit_host_frame() noexcept;

void publish_orbit_game_bridge(const OrbitGameBridge& bridge) noexcept;
[[nodiscard]] OrbitGameBridge orbit_game_bridge() noexcept;

struct OrbitGameLook {
    bool on = false;
    float yaw = 0.0f;
    float pitch = 0.0f;
};

void publish_orbit_game_look(const OrbitGameLook& look) noexcept;
[[nodiscard]] OrbitGameLook orbit_game_look() noexcept;

}  // namespace galaxy::orbit_camera