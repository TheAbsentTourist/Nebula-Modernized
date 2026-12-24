// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/orbit_camera/orbit_host_bridge.h"
#include "luma_input.h"

#include <iostream>
#include <stdexcept>

namespace {
void check(bool ok, const char* message) {
    if (!ok) {
        throw std::runtime_error(message);
    }
}

void pad_mouse_clears_on_release() {
    galaxy::orbit_camera::OrbitHostFrame frame{};
    frame.mouse_buttons = 0u;
    galaxy::orbit_camera::set_orbit_host_frame(frame);
    galaxy::orbit_camera::set_orbit_host_pad_mouse_buttons(LUMA_INPUT_MOUSE_RIGHT);
    check((galaxy::orbit_camera::orbit_host_frame().mouse_buttons & LUMA_INPUT_MOUSE_RIGHT) != 0u,
          "pad L1 sets mouse right for orbit");
    galaxy::orbit_camera::set_orbit_host_pad_mouse_buttons(0u);
    check((galaxy::orbit_camera::orbit_host_frame().mouse_buttons & LUMA_INPUT_MOUSE_RIGHT) == 0u,
          "releasing pad chord clears mouse right");
}

void pad_mouse_merges_with_physical_mouse() {
    galaxy::orbit_camera::OrbitHostFrame frame{};
    frame.mouse_buttons = LUMA_INPUT_MOUSE_LEFT;
    galaxy::orbit_camera::set_orbit_host_frame(frame);
    galaxy::orbit_camera::set_orbit_host_pad_mouse_buttons(LUMA_INPUT_MOUSE_RIGHT);
    const std::uint32_t buttons = galaxy::orbit_camera::orbit_host_frame().mouse_buttons;
    check((buttons & LUMA_INPUT_MOUSE_LEFT) != 0u && (buttons & LUMA_INPUT_MOUSE_RIGHT) != 0u,
          "host mouse and pad chords merge");
    galaxy::orbit_camera::set_orbit_host_pad_mouse_buttons(0u);
    check((galaxy::orbit_camera::orbit_host_frame().mouse_buttons & LUMA_INPUT_MOUSE_LEFT) != 0u &&
              (galaxy::orbit_camera::orbit_host_frame().mouse_buttons & LUMA_INPUT_MOUSE_RIGHT) == 0u,
          "clearing pad chord leaves physical mouse buttons");
}
}  // namespace

int main() {
    try {
        pad_mouse_clears_on_release();
        pad_mouse_merges_with_physical_mouse();
        std::cout << "orbit host pad mouse bridge tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}