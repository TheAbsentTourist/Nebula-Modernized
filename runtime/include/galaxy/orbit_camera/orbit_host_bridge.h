// Host ↔ game orbit camera state: storage in the host (orbit_host_bridge.cpp); the game module
// forwards through NebulaHostServices (orbit_host_bridge_game.cpp).
#pragma once

#include "galaxy/runtime_settings.h"

#include <cstdint>

struct NebulaOrbitGameBridge;
struct NebulaOrbitGameLook;
struct NebulaOrbitHostFrame;

#ifdef __cplusplus
extern "C" {
#endif
void nebula_orbit_publish_game_bridge(void* user, const NebulaOrbitGameBridge* bridge);
void nebula_orbit_publish_game_look(void* user, const NebulaOrbitGameLook* look);
void nebula_orbit_game_bridge(void* user, NebulaOrbitGameBridge* out);
void nebula_orbit_host_frame(void* user, NebulaOrbitHostFrame* out);
void nebula_orbit_game_look(void* user, NebulaOrbitGameLook* out);
#ifdef __cplusplus
}
#endif

namespace galaxy::orbit_camera {

struct OrbitHostFrame {
    bool window_focused = true;
    bool host_menu_open = false;
    std::int32_t star_pointer_mode = 25;
    std::uint32_t mouse_buttons = 0u;
    float pointer_x = 0.0f;
    float pointer_y = 0.0f;
};

struct OrbitGameBridge {
    bool enabled = false;
    bool input_active = false;
    bool look_on = false;
    float look_scale = 0.4f;
    bool game_view = false;
    bool menu_inject = false;
    bool holds_player = false;
    float pointer_x = 0.0f;
    float pointer_y = 0.0f;
    bool play_aiming = false;
    bool play_bits = false;
    bool menu_click_blocked = false;
    bool game_menu_active = false;
};

void set_orbit_host_frame(const OrbitHostFrame& frame) noexcept;
// Controller orbit chords (PointerRecenter / B as mouse right / left) merged in orbit_host_frame(); cleared each sample.
void set_orbit_host_pad_mouse_buttons(std::uint32_t buttons) noexcept;
void set_orbit_host_pointer_sample(float x, float y) noexcept;
[[nodiscard]] OrbitHostFrame orbit_host_frame() noexcept;

void publish_orbit_game_bridge(const OrbitGameBridge& bridge) noexcept;
[[nodiscard]] OrbitGameBridge orbit_game_bridge() noexcept;

struct OrbitGameLook {
    bool on = false;
    std::uint8_t device = 0u;  // LUMA_INPUT_DEVICE_* that produced the last look delta
    float yaw = 0.0f;
    float pitch = 0.0f;
};

void publish_orbit_game_look(const OrbitGameLook& look) noexcept;
[[nodiscard]] OrbitGameLook orbit_game_look() noexcept;

// Cannon / launcher aiming yields look_on. ABI 183 has no extra flag, so the game encodes confine as
// game_view && play_aiming && !look_on while the window is focused and no host menu is open.
[[nodiscard]] inline bool cannon_cursor_confine(const OrbitGameBridge& bridge, const OrbitHostFrame& host) noexcept {
    return bridge.enabled && bridge.game_view && bridge.play_aiming && !bridge.look_on && host.window_focused &&
           !host.host_menu_open;
}

// While native orbit zoom is on in play, the game reads pointer_wheel for zoom; wheel notches are not control bindings.
[[nodiscard]] inline bool orbit_reserves_mouse_wheel(const OrbitGameBridge& bridge) noexcept {
    if (!bridge.enabled || !galaxy::get_runtime_settings().orbit_camera.zoom) {
        return false;
    }
    return bridge.input_active && bridge.holds_player && !bridge.game_menu_active;
}

}  // namespace galaxy::orbit_camera