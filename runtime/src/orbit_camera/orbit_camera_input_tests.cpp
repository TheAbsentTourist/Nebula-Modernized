// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/orbit_camera/orbit_camera_input.hpp"
#include "galaxy/orbit_camera/orbit_host_bridge.h"
#include "galaxy/orbit_camera/orbit_input_modes.hpp"
#include "galaxy/native_input.h"

#include <cmath>
#include <iostream>
#include <stdexcept>

namespace galaxy::orbit_camera {
OrbitHostFrame g_test_host_frame{};
OrbitHostFrame orbit_host_frame() noexcept {
    return g_test_host_frame;
}
}  // namespace galaxy::orbit_camera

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
    GameControls bits_raw{};
    bits_raw.buttons = galaxy::input::kButtonA;
    GameControls starred = injectGame(bits_raw, bits);
    check((starred.buttons & galaxy::input::kButtonB) != 0, "bits maps to B");
    check((starred.buttons & galaxy::input::kButtonA) == 0, "bits strips A");
    check(starred.shake == 0, "bits clears shake");
    check(starred.pointer_on == 1, "bits turns pointer on");
}

void inject_aim_keeps_host_pointer_for_pad() {
    GameControls raw{};
    raw.pointer_on = 1;
    raw.pointer_x = 0.42f;
    raw.pointer_y = -0.18f;
    OrbitPlayInject play{};
    play.aiming = true;
    play.use_host_pointer = false;
    play.steam_touch_pointer = false;
    play.pointer_x = 0.55f;
    play.pointer_y = -0.33f;
    GameControls out = injectGame(raw, play);
    check(out.pointer_on == 1, "pad aim turns pointer on");
    check(std::fabs(out.pointer_x - 0.42f) < 1e-5f, "pad aim keeps live-controls pointer x");
    check(std::fabs(out.pointer_y + 0.18f) < 1e-5f, "pad aim keeps live-controls pointer y");
}

void inject_bits_without_aim() {
    GameControls raw{};
    raw.buttons = 0;
    OrbitPlayInject play{};
    play.bits = true;
    play.aiming = false;
    GameControls out = injectGame(raw, play);
    check((out.buttons & galaxy::input::kButtonB) != 0, "R1/bits maps to B without L1 aim");
    check(out.pointer_on == 1, "bits turns pointer on without aim");
}

void inject_crouch_keeps_star_bits_chord() {
    // Crouch (Z) and a held star-bit chord are independent: shooting while crouched keeps both.
    GameControls raw{};
    raw.buttons = galaxy::input::kButtonZ;
    OrbitPlayInject play{};
    play.bits = true;
    GameControls out = injectGame(raw, play);
    check((out.buttons & galaxy::input::kButtonZ) != 0, "crouch stays while star bits fire");
    check((out.buttons & galaxy::input::kButtonB) != 0, "star-bit chord still fires B while crouched");
    check(out.pointer_on == 1, "star bits arm the pointer while crouched");
}

void inject_steam_touch_pointer() {
    GameControls raw{};
    raw.pointer_on = 1;
    raw.pointer_x = 0.35f;
    raw.pointer_y = -0.2f;
    OrbitPlayInject play{};
    play.steam_touch_pointer = true;
    GameControls out = injectGame(raw, play);
    check(out.pointer_on == 1, "steam touch keeps pointer on without aim");
    check(std::fabs(out.pointer_x - 0.35f) < 1e-5f, "steam touch keeps host pointer x");
    check(std::fabs(out.pointer_y + 0.2f) < 1e-5f, "steam touch keeps host pointer y");
    play.steam_touch_pointer = false;
    out = injectGame(raw, play);
    check(out.pointer_on == 0, "touch pointer off without steam_touch_pointer flag");
}

void file_select_menu_stick_pointer() {
    PointerContextQuery query{};
    query.holds_player = false;
    query.star_pointer_mode = orbit_input::kStarPointerModeFileSelect;
    query.menu_pointer_cursor = true;
    MenuInjectState state{};
    GameControls raw{};
    raw.pointer_on = 1;
    raw.pointer_x = 0.1f;
    GameControls out = injectMenuOrRaw(state, query, false, false, raw);
    check(out.pointer_on == 1, "file select menu inject keeps stick pointer on");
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

void file_select_no_player_pointer_on() {
    PointerContextQuery query{};
    query.holds_player = false;
    query.star_pointer_mode = -1;
    MenuInjectState state{};
    GameControls raw{};
    raw.pointer_on = 1;
    raw.pointer_x = 0.42f;
    raw.pointer_y = -0.18f;
    GameControls out = injectMenuOrRaw(state, query, false, false, raw);
    check(out.pointer_on == 1, "no player keeps pointer_on when star mode is unset");
    check(std::fabs(out.pointer_x - 0.42f) < 1e-5f, "no player keeps pointer x");
    check(std::fabs(out.pointer_y + 0.18f) < 1e-5f, "no player keeps pointer y");
}

void pause_menu_pointer_on_without_raw_on() {
    PointerContextQuery query{};
    query.holds_player = true;
    query.menu_active = true;
    query.star_pointer_mode = 2;
    query.menu_pointer_cursor = true;
    MenuInjectState state{};
    GameControls raw{};
    raw.pointer_on = 0;
    raw.pointer_x = 0.3f;
    raw.pointer_y = -0.2f;
    GameControls out = injectMenuOrRaw(state, query, false, false, raw);
    check(out.pointer_on == 1, "pause menu forces pointer on for mouse and keyboard");
}

void file_select_idle_inject_respects_hidden_cursor() {
    PointerContextQuery query{};
    query.holds_player = false;
    query.star_pointer_mode = orbit_input::kStarPointerModeFileSelect;
    query.menu_pointer_cursor = false;
    MenuInjectState state{};
    GameControls raw{};
    raw.pointer_on = 0;
    raw.pointer_x = 0.42f;
    GameControls out = injectMenuOrRaw(state, query, false, false, raw);
    check(out.pointer_on == 0, "file select idle keeps pointer off when menu inject cursor is cleared");
}

void pause_menu_controller_hides_pointer_without_raw_on() {
    PointerContextQuery query{};
    query.holds_player = true;
    query.menu_active = true;
    query.star_pointer_mode = 2;
    query.menu_pointer_cursor = false;
    MenuInjectState state{};
    GameControls raw{};
    raw.pointer_on = 0;
    GameControls out = injectMenuOrRaw(state, query, false, false, raw);
    check(out.pointer_on == 0, "pause menu hides pointer for controller navigation");
}

void pause_menu_controller_then_mouse_pointer() {
    PointerContextQuery query{};
    query.holds_player = true;
    query.menu_active = true;
    query.star_pointer_mode = 2;
    MenuInjectState state{};
    GameControls raw{};
    raw.pointer_on = 0;
    query.menu_pointer_cursor = false;
    check(injectMenuOrRaw(state, query, false, false, raw).pointer_on == 0,
          "switching to controller hides the injected menu pointer");
    raw.pointer_on = 1;
    query.menu_pointer_cursor = true;
    check(injectMenuOrRaw(state, query, false, false, raw).pointer_on == 1,
          "switching back to mouse shows the menu pointer");
}

void aim_uses_integrated_pointer_not_host_pin() {
    GameControls raw{};
    raw.pointer_x = 0.0f;
    raw.pointer_y = 0.0f;
    OrbitPlayInject play{};
    play.aiming = true;
    play.use_host_pointer = false;
    play.pointer_x = 0.55f;
    play.pointer_y = -0.33f;
    GameControls out = injectGame(raw, play);
    check(std::fabs(out.pointer_x - 0.55f) < 1e-5f, "aim inject uses integrated pointer x");
    check(std::fabs(out.pointer_y + 0.33f) < 1e-5f, "aim inject uses integrated pointer y");
    check(std::fabs(out.pointer_x) > 1e-3f, "aim pointer is not locked to host center");
}

void pause_menu_forces_pointer_with_menu_active() {
    PointerContextQuery query{};
    query.holds_player = true;
    query.menu_active = true;
    query.star_pointer_mode = 25;
    query.menu_pointer_cursor = true;
    MenuInjectState state{};
    GameControls raw{};
    raw.pointer_on = 0;
    check(pointerMenuContext(query), "pause menu_active is menu pointer context");
    GameControls out = injectMenuOrRaw(state, query, false, false, raw);
    check(out.pointer_on == 1, "pause menu forces pointer on without gameplay star mode");
}

void after_dialogue_play_pointer_off() {
    GameControls raw{};
    raw.pointer_on = 1;
    OrbitPlayInject play{};
    check(injectGame(raw, play).pointer_on == 0, "no aim after dialogue keeps pointer off");
}

void inject_grab_star_uses_a() {
    GameControls raw{};
    raw.buttons = galaxy::input::kButtonA;
    OrbitPlayInject bits{};
    bits.bits = true;
    bits.grab = true;
    GameControls grabbed = injectGame(raw, bits);
    check((grabbed.buttons & galaxy::input::kButtonA) != 0, "grab target left click holds A");
    check((grabbed.buttons & galaxy::input::kButtonB) == 0, "grab target left click does not shoot bits");
    check(grabbed.pointer_on == 1, "grab target keeps pointer on");

    galaxy::orbit_camera::g_test_host_frame.star_pointer_mode = orbit_input::kStarPointerModeBlueStarReady;
    bits.grab = false;
    grabbed = injectGame(raw, bits);
    check((grabbed.buttons & galaxy::input::kButtonA) != 0, "BlueStarReady host mode maps left click to A");
    check((grabbed.buttons & galaxy::input::kButtonB) == 0, "BlueStarReady host mode does not shoot bits");

    galaxy::orbit_camera::g_test_host_frame.star_pointer_mode = orbit_input::kStarPointerModeBlueStar;
    grabbed = injectGame(raw, bits);
    check((grabbed.buttons & galaxy::input::kButtonA) != 0, "BlueStar host mode keeps left click on A");
    check((grabbed.buttons & galaxy::input::kButtonB) == 0, "BlueStar host mode does not switch to bits");
    galaxy::orbit_camera::g_test_host_frame.star_pointer_mode = 25;

    PointerContextQuery query{};
    query.window_focused = true;
    query.holds_player = true;
    query.star_pointer_mode = orbit_input::kStarPointerModeBlueStarReady;
    check(pointerMenuContext(query), "BlueStarReady is a pointer select context");
    query.star_pointer_mode = orbit_input::kStarPointerModeBlueStar;
    check(pointerMenuContext(query), "BlueStar is a pointer select context");
}

void sphere_selector_modes_are_menu_pointer() {
    check(orbit_input::pointerMenuMode(16), "mode 16 is sphere selector menu pointer");
    check(orbit_input::pointerMenuMode(17), "mode 17 is sphere selector finger menu pointer");
    check(!orbit_input::pointerMenuMode(20), "BlueStar grab is not a menu pointer mode");
    check(!orbit_input::pointerMenuMode(21), "BlueStarReady grab is not a menu pointer mode");
}

void sphere_selector_pointer_when_focused() {
    PointerContextQuery query{};
    query.window_focused = true;
    query.holds_player = true;
    query.star_pointer_mode = 16;
    check(pointerMenuContext(query), "Terrace Dome selector is menu pointer context when focused");
    MenuInjectState state{};
    GameControls raw{};
    raw.pointer_on = 1;
    GameControls out = injectMenuOrRaw(state, query, false, false, raw);
    check(out.pointer_on == 1, "focused dome selector keeps pointer on");
}

void sphere_selector_aim_pointer_held() {
    PointerContextQuery query{};
    query.window_focused = true;
    query.holds_player = true;
    query.star_pointer_mode = 17;
    MenuInjectState state{};
    GameControls raw{};
    raw.pointer_on = 0;
    GameControls out = injectMenuOrRaw(state, query, true, false, raw);
    check(out.pointer_on == 1, "right-click held forces pointer on menu inject path");
}

void dome_mode_unfocused_suppresses_pointer() {
    PointerContextQuery query{};
    query.window_focused = false;
    query.holds_player = true;
    query.star_pointer_mode = 16;
    MenuInjectState state{};
    GameControls raw{};
    raw.pointer_on = 1;
    GameControls out = injectMenuOrRaw(state, query, false, false, raw);
    check(out.pointer_on == 0, "unfocused dome selector hides pointer");
}

void blue_star_pull_room_default_pointer() {
    PointerContextQuery query{};
    query.window_focused = true;
    query.holds_player = true;
    query.star_pointer_mode = 25;
    query.menu_active = true;
    MenuInjectState state{};
    GameControls raw{};
    raw.pointer_on = 0;
    GameControls out = injectMenuOrRaw(state, query, false, false, raw);
    check(out.pointer_on == 1, "BlueStarGuidanceCube host flag forces pointer on while mode is Game");
    out = injectMenuOrRaw(state, query, false, false, raw);
    out = injectMenuOrRaw(state, query, false, true, raw);
    check((out.buttons & galaxy::input::kButtonA) != 0, "left click still selects in pull-star pointer scene");
}

void blue_star_pull_client_confine() {
    galaxy::orbit_camera::OrbitGameBridge bridge{};
    galaxy::orbit_camera::OrbitHostFrame host{};
    bridge.enabled = true;
    bridge.game_view = true;
    bridge.play_aiming = true;
    bridge.look_on = false;
    host.window_focused = true;
    host.host_menu_open = false;
    check(galaxy::orbit_camera::cannon_cursor_confine(bridge, host),
          "pull-star room encodes full-client cursor confine like cannon aim");
}

void cannon_confine_encoding() {
    galaxy::orbit_camera::OrbitGameBridge bridge{};
    galaxy::orbit_camera::OrbitHostFrame host{};
    bridge.enabled = true;
    bridge.game_view = true;
    bridge.play_aiming = true;
    bridge.look_on = false;
    host.window_focused = true;
    host.host_menu_open = false;
    check(galaxy::orbit_camera::cannon_cursor_confine(bridge, host), "cannon view encodes cursor confine");
    host.host_menu_open = true;
    check(!galaxy::orbit_camera::cannon_cursor_confine(bridge, host), "settings overlay releases cannon confine");
    host.host_menu_open = false;
    host.window_focused = false;
    check(!galaxy::orbit_camera::cannon_cursor_confine(bridge, host), "focus loss releases cannon confine");
}
}  // namespace

int main() {
    try {
        pointer_menu_modes();
        menu_click_held_into_menu();
        pointer_play_context_warp();
        inject_star_bits_and_aim();
        inject_aim_keeps_host_pointer_for_pad();
        inject_bits_without_aim();
        inject_crouch_keeps_star_bits_chord();
        inject_steam_touch_pointer();
        inject_menu_pointer_on();
        file_select_menu_stick_pointer();
        file_select_no_player_pointer_on();
        file_select_idle_inject_respects_hidden_cursor();
        pause_menu_pointer_on_without_raw_on();
        pause_menu_controller_hides_pointer_without_raw_on();
        pause_menu_controller_then_mouse_pointer();
        aim_uses_integrated_pointer_not_host_pin();
        pause_menu_forces_pointer_with_menu_active();
        unfocused_not_menu();
        after_dialogue_play_pointer_off();
        inject_grab_star_uses_a();
        sphere_selector_modes_are_menu_pointer();
        sphere_selector_pointer_when_focused();
        sphere_selector_aim_pointer_held();
        dome_mode_unfocused_suppresses_pointer();
        blue_star_pull_room_default_pointer();
        blue_star_pull_client_confine();
        cannon_confine_encoding();
        std::cout << "galaxy_orbit_camera_input_tests: pass\n";
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "galaxy_orbit_camera_input_tests: " << ex.what() << '\n';
        return 1;
    }
}