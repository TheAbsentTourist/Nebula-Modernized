// SPDX-License-Identifier: GPL-3.0-only
// Game module: forwards orbit bridge calls to the host (shared atomics live in the host only).

#include "galaxy/orbit_camera/orbit_host_bridge.h"

#include <nebula_game_api.h>

extern "C" const NebulaHostServices* nebula_host(void);

namespace galaxy::orbit_camera {
namespace {

NebulaOrbitGameBridge to_c(const OrbitGameBridge& bridge) noexcept {
    NebulaOrbitGameBridge out{};
    out.enabled = bridge.enabled ? 1u : 0u;
    out.input_active = bridge.input_active ? 1u : 0u;
    out.look_on = bridge.look_on ? 1u : 0u;
    out.game_view = bridge.game_view ? 1u : 0u;
    out.menu_inject = bridge.menu_inject ? 1u : 0u;
    out.play_aiming = bridge.play_aiming ? 1u : 0u;
    out.play_bits = bridge.play_bits ? 1u : 0u;
    out.menu_click_blocked = bridge.menu_click_blocked ? 1u : 0u;
    out.game_menu_active = bridge.game_menu_active ? 1u : 0u;
    out.holds_player = bridge.holds_player ? 1u : 0u;
    out.look_scale = bridge.look_scale;
    out.pointer_x = bridge.pointer_x;
    out.pointer_y = bridge.pointer_y;
    return out;
}

OrbitHostFrame from_c(const NebulaOrbitHostFrame& frame) noexcept {
    OrbitHostFrame out{};
    out.window_focused = frame.window_focused != 0u;
    out.host_menu_open = frame.host_menu_open != 0u;
    out.star_pointer_mode = frame.star_pointer_mode;
    out.mouse_buttons = frame.mouse_buttons;
    out.pointer_x = frame.pointer_x;
    out.pointer_y = frame.pointer_y;
    return out;
}

OrbitGameLook from_c_look(const NebulaOrbitGameLook& look) noexcept {
    OrbitGameLook out{};
    out.on = look.on != 0u;
    out.device = look.reserved[0];
    out.yaw = look.yaw;
    out.pitch = look.pitch;
    return out;
}

}  // namespace

void set_orbit_host_pointer_sample(float, float) noexcept {}

void set_orbit_host_frame(const OrbitHostFrame&) noexcept {}
void set_orbit_host_pad_mouse_buttons(std::uint32_t) noexcept {}

OrbitHostFrame orbit_host_frame() noexcept {
    OrbitHostFrame out{};
    const NebulaHostServices* host = nebula_host();
    if (host == nullptr || host->orbit_host_frame == nullptr) {
        return out;
    }
    NebulaOrbitHostFrame frame{};
    host->orbit_host_frame(host->user, &frame);
    return from_c(frame);
}

void publish_orbit_game_bridge(const OrbitGameBridge& bridge) noexcept {
    const NebulaHostServices* host = nebula_host();
    if (host == nullptr || host->orbit_publish_game_bridge == nullptr) {
        return;
    }
    const NebulaOrbitGameBridge wire = to_c(bridge);
    host->orbit_publish_game_bridge(host->user, &wire);
}

OrbitGameBridge orbit_game_bridge() noexcept {
    return OrbitGameBridge{};
}

void publish_orbit_game_look(const OrbitGameLook&) noexcept {}

OrbitGameLook orbit_game_look() noexcept {
    OrbitGameLook out{};
    const NebulaHostServices* host = nebula_host();
    if (host == nullptr || host->orbit_game_look == nullptr) {
        return out;
    }
    NebulaOrbitGameLook look{};
    host->orbit_game_look(host->user, &look);
    return from_c_look(look);
}

}  // namespace galaxy::orbit_camera