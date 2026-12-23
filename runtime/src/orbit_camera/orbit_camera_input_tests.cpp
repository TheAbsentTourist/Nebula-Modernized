// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/orbit_camera/orbit_camera_input.hpp"
#include "galaxy/orbit_camera/orbit_input_modes.hpp"
#include "galaxy/native_input.h"

#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using galaxy::orbit_camera::GameControls;
using galaxy::orbit_camera::MenuInjectState;
using galaxy::orbit_camera::OrbitPlayInject;
using galaxy::orbit_camera::PointerContextQuery;
using galaxy::orbit_camera::injectGame;
using galaxy::orbit_camera::injectMenuOrRaw;
using galaxy::orbit_camera::pointerMenuContext;
using galaxy::orbit_camera::pointerPlayContext;

void check(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}

void pointer_menu_modes() {
    check(orbit_input::pointerMenuMode(4), "mode 4 is menu pointer");
    check(orbit_input::pointerMenuMode(7), "mode 7 is menu pointer");
    check(!orbit_input::pointerMenuMode(25), "mode 25 is gameplay");
    check(orbit_input::pointerMenuMode(16), "mode 16 is menu pointer");
    check(!orbit_input::pointerMenuMode(-1), "negative mode is not menu");
}

void menu_click_held_into_menu() {
    MenuInjectState state{};
    PointerContextQuery query{};
    query.menu_active = true;
    GameControls raw{};

    GameControls out = injectMenuOrRaw(state, query, false, true, raw);
    check((out.buttons & galaxy::input::kButtonA) == 0, "held click entering menu does not select yet");

    out = injectMenuOrRaw(state, query, false, false, raw);
    out = injectMenuOrRaw(state, query, false, true, raw);
    check((out.buttons & galaxy::input::kButtonA) != 0, "select after release and new press");
}

void pointer_play_context_warp() {
    PointerContextQuery query{};
    query.holds_player = true;
    query.star_pointer_mode = 25;
    check(!pointerPlayContext(query, false), "pointer off during normal play with no aim");
    check(pointerPlayContext(query, true), "pointer on while aiming");

    query.menu_active = true;
    check(pointerPlayContext(query, false), "menu keeps pointer play context");
    query.menu_active = false;
    query.star_piece_target = true;
    check(pointerPlayContext(query, false), "launch star target keeps pointer");
}

void inject_star_bits_and_aim() {
    GameControls raw{};
    raw.buttons = galaxy::input::kButtonA | galaxy::input::kButtonZ;
    raw.shake = 3;

    OrbitPlayInject aim{};
    aim.aiming = true;
    GameControls aimed = injectGame(raw, aim);
    check((aimed.buttons & galaxy::input::kButtonA) == 0, "aiming strips A");
    check((aimed.buttons & galaxy::input::kButtonZ) == 0, "aiming strips Z");
    check(aimed.pointer_on == 1, "aiming turns pointer on");

    OrbitPlayInject bits{};
    bits.bits = true;
    GameControls starred = injectGame(raw, bits);
    check((starred.buttons & galaxy::input::kButtonB) != 0, "bits maps to B");
    check((starred.buttons & galaxy::input::kButtonA) == 0, "bits strips A");
    check(starred.shake == 0, "bits clears shake");
    check(starred.pointer_on == 1, "bits turns pointer on");
}

void inject_menu_pointer_on() {
    PointerContextQuery query{};
    query.menu_active = true;
    MenuInjectState state{};
    GameControls raw{};
    raw.pointer_on = 1;
    GameControls out = injectMenuOrRaw(state, query, false, false, raw);
    check(out.pointer_on == 1, "menu keeps raw pointer_on in play context");

    query.menu_active = false;
    query.holds_player = true;
    query.star_pointer_mode = 25;
    out = injectMenuOrRaw(state, query, false, false, raw);
    check(out.pointer_on == 0, "gameplay without aim clears injected pointer_on");
}

void unfocused_not_menu() {
    PointerContextQuery query{};
    query.window_focused = false;
    check(!pointerMenuContext(query), "unfocused window is not menu pointer context");
}

void file_select_menu_inject_pointer_on() {
    PointerContextQuery query{};
    query.menu_inject = true;
    query.holds_player = false;
    query.star_pointer_mode = -1;
    MenuInjectState state{};
    GameControls raw{};
    raw.pointer_on = 1;
    raw.pointer_x = 0.42f;
    raw.pointer_y = -0.18f;
    GameControls out = injectMenuOrRaw(state, query, false, false, raw);
    check(out.pointer_on == 1, "menu_inject keeps pointer_on when star mode is unset");
    check(std::fabs(out.pointer_x - 0.42f) < 1e-5f, "menu_inject keeps pointer x");
    check(std::fabs(out.pointer_y + 0.18f) < 1e-5f, "menu_inject keeps pointer y");
}

void after_dialogue_play_pointer_off() {
    GameControls raw{};
    raw.pointer_on = 1;
    OrbitPlayInject play{};
    check(injectGame(raw, play).pointer_on == 0, "no aim after dialogue keeps pointer off");
}
}  // namespace

int main() {
    try {
        pointer_menu_modes();
        menu_click_held_into_menu();
        pointer_play_context_warp();
        inject_star_bits_and_aim();
        inject_menu_pointer_on();
        file_select_menu_inject_pointer_on();
        unfocused_not_menu();
        after_dialogue_play_pointer_off();
        std::cout << "galaxy_orbit_camera_input_tests: pass\n";
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "galaxy_orbit_camera_input_tests: " << ex.what() << '\n';
        return 1;
    }
}