// SPDX-FileCopyrightText: 2026 keepvaibin
// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/input/controls_engine.h"
#include "galaxy/host_extension.h"
#include "galaxy/pointer_control.h"
#include "galaxy/preview_recorder_run.h"

namespace galaxy::host::controls {

// In a tilt section (tilt.h) the lean is the controller's tilt or the stick's; elsewhere the player is at the neutral.
// The pointer is not the section's: it stays as its source left it.
void apply_tilt(galaxy::input::PlayerInput& input,
                galaxy::input::tilt::Tilt& state,
                galaxy::input::tilt::Section section,
                const galaxy::input::tilt::Vec3* controller_up,
                float stick_x,
                float stick_y,
                bool recenter) {
    const galaxy::input::tilt::Tilt::Output tilt =
        state.update(section, controller_up, stick_x, stick_y, recenter);
    if (tilt.active) {
        input.lean = tilt.lean;
    }
}

NativeInputScriptOverlay merge_overlay(NativeInputScriptOverlay base, const NativeInputScriptOverlay& add) {
    if (add.has_stick) {
        base.has_stick = true;
        base.stick_x = add.stick_x;
        base.stick_y = add.stick_y;
    }
    if (add.buttons.a) base.buttons.a = true;
    if (add.buttons.b) base.buttons.b = true;
    if (add.buttons.one) base.buttons.one = true;
    if (add.buttons.two) base.buttons.two = true;
    if (add.buttons.plus) base.buttons.plus = true;
    if (add.buttons.minus) base.buttons.minus = true;
    if (add.buttons.home) base.buttons.home = true;
    if (add.buttons.up) base.buttons.up = true;
    if (add.buttons.down) base.buttons.down = true;
    if (add.buttons.left) base.buttons.left = true;
    if (add.buttons.right) base.buttons.right = true;
    if (add.buttons.c) base.buttons.c = true;
    if (add.buttons.z) base.buttons.z = true;
    if (add.shake) base.shake = true;
    return base;
}

NativeInputScriptOverlay extension_controls(std::uint64_t frame) {
    NativeInputScriptOverlay overlay = galaxy::preview_rec::controls(frame);
    NebulaExtensionControls given{};
    if (!galaxy::extensions::controls(NebulaExtensionFrame{frame}, given)) {
        return overlay;
    }
    NativeInputScriptOverlay from_ext{};
    const auto held = [&given](std::uint32_t button) { return (given.buttons & button) != 0u; };
    from_ext.buttons.a = held(NEBULA_EXT_BUTTON_A);
    from_ext.buttons.b = held(NEBULA_EXT_BUTTON_B);
    from_ext.buttons.one = held(NEBULA_EXT_BUTTON_ONE);
    from_ext.buttons.two = held(NEBULA_EXT_BUTTON_TWO);
    from_ext.buttons.plus = held(NEBULA_EXT_BUTTON_PLUS);
    from_ext.buttons.minus = held(NEBULA_EXT_BUTTON_MINUS);
    from_ext.buttons.home = held(NEBULA_EXT_BUTTON_HOME);
    from_ext.buttons.up = held(NEBULA_EXT_BUTTON_UP);
    from_ext.buttons.down = held(NEBULA_EXT_BUTTON_DOWN);
    from_ext.buttons.left = held(NEBULA_EXT_BUTTON_LEFT);
    from_ext.buttons.right = held(NEBULA_EXT_BUTTON_RIGHT);
    from_ext.buttons.c = held(NEBULA_EXT_BUTTON_C);
    from_ext.buttons.z = held(NEBULA_EXT_BUTTON_Z);
    from_ext.shake = given.shake != 0u;
    from_ext.has_stick = given.has_stick != 0u;
    from_ext.stick_x = given.stick_x;
    from_ext.stick_y = given.stick_y;
    from_ext.has_pointer = given.has_pointer != 0u;
    from_ext.pointer_x = given.pointer_x;
    from_ext.pointer_y = given.pointer_y;
    from_ext.has_look = given.has_look != 0u;
    from_ext.look_x = given.look_x;
    from_ext.look_y = given.look_y;
    return merge_overlay(overlay, from_ext);
}

}  // namespace galaxy::host::controls
