// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/input/key_codes.h"
#include "galaxy/input/live_controls_engine.h"
#include "galaxy/luma_input_service.h"
#include "galaxy/runtime_settings.h"

#if defined(_WINDOWS_) || defined(_INC_WINDOWS)
#error Live controls tests must not include Windows.h
#endif

#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace galaxy::input;
using namespace galaxy::host::controls;
void check(bool value, const char* message) { if (!value) throw std::runtime_error(message); }
bool near(float a, float b) { return std::fabs(a - b) < 0.00001f; }
struct Host final : LiveControlsHost {
    std::uint64_t clock = 1'000'000;
    PointerSample state{};
    NativeMousePointerProjection fallback{};
    bool injected_move = false, injected_button = false;
    int looks = 0;  // look() calls
    std::uint64_t now_ms() override { return clock / 1000; }
    std::uint64_t now_us() override { return clock; }
    bool injected(bool button) override { return button ? injected_button : injected_move; }
    PointerSample pointer(bool buttons_allowed, bool) override {
        auto sample = state;
        if (!buttons_allowed) { sample.left_button = sample.right_button = sample.deliver_buttons = false; }
        return sample;
    }
    NativeMousePointerProjection cursor() override { return fallback; }
    LookSample look() override { ++looks; return {}; }
    void advance(std::uint64_t us = 16'667) { clock += us; }
};

void families_and_keyboard() {
    auto config = default_controls_config();
    for (const auto scheme : {ControlScheme::Xbox, ControlScheme::SwitchPro, ControlScheme::SwitchPro2,
                              ControlScheme::PlayStation, ControlScheme::Steam, ControlScheme::Generic}) {
        LiveControlsEngine engine; Host host;
        LivePad pad; pad.sample.connected = true; pad.sample.scheme = scheme; pad.device_slot = 2;
        const bool nintendo = scheme == ControlScheme::SwitchPro || scheme == ControlScheme::SwitchPro2;
        pad.sample.buttons = pad::bit(nintendo ? pad::kEastBit : pad::kSouthBit);
        pad.sample.axes[0] = 0.6f;
        LiveControlsFrame frame{config}; frame.pads = std::span(&pad, 1);
        frame.use_pads = true; frame.window_focused = true;
        auto result = engine.sample(frame, host);
        check(result.input.buttons.a && result.input.stick_x == nunchuk_stick(0.6f, 0).x, "family buttons and stick");
        check(result.rumble.device == DeviceKey{scheme, 2} && result.rumble.focused, "rumble follows active family/slot");
        frame.use_keyboard = true; frame.keyboard_levels.set_position('D', true);
        frame.keyboard_levels.set_key(0x20, true);
        host.advance(); result = engine.sample(frame, host);
        check(result.input.buttons.a && result.input.stick_x == 1.0f && !result.rumble.device,
              "keyboard merges controls and takes motor ownership");
        frame.script.has_stick = true; frame.script.stick_x = -0.5f;
        frame.script.buttons.z = true; frame.script.shake = true;
        host.advance(); result = engine.sample(frame, host);
        check(result.input.buttons.z && result.input.shake && result.input.stick_x == nunchuk_stick(-0.5f, 0).x,
              "script override after live mapping");
    }
}

void mouse_samples() {
    auto config = default_controls_config();
    LiveControlsEngine engine; Host host;
    LiveControlsFrame frame{config}; frame.use_keyboard = true; frame.allow_absolute_pointer = true;
    host.state.polled = true; host.state.absolute_valid = true; host.state.inside_client = true;
    host.state.left_button = true; host.state.deliver_buttons = true; host.state.absolute_sequence = 1;
    host.state.projected.visible = true; host.state.projected.x = 0.3f; host.state.projected.y = -0.4f;
    auto result = engine.sample(frame, host);
    check(result.input.buttons.a && result.input.pointer_on && result.input.pointer_x == 0.3f,
          "acquired client mouse can click without focus");
    host.state.left_button = host.state.deliver_buttons = false;
    host.state.absolute_valid = false; host.state.projected.visible = false;
    host.advance(100'000); result = engine.sample(frame, host);
    check(result.input.pointer_on && result.input.pointer_y == -0.4f, "bounded invalid sample hold");
    host.advance(500'000); result = engine.sample(frame, host);
    check(!result.input.pointer_on && !result.input.buttons.a, "invalid sample hold expires and button releases");
    host.state.absolute_valid = true; host.state.projected.visible = true;
    host.state.has_transition_coordinates = true; host.state.transition_sequence = 1;
    host.advance(); result = engine.sample(frame, host);
    check(result.input.pointer_on, "queued button coordinates renew mouse acquisition");
    host.state.inside_client = false; host.state.projected.visible = false;
    host.advance(); result = engine.sample(frame, host);
    check(!result.input.pointer_on, "known outside never holds invalid-sample visibility");

    LiveControlsEngine priority;
    host.state.inside_client = true; host.state.projected.visible = true;
    host.state.has_transition_coordinates = false; ++host.state.absolute_sequence;
    frame.script.has_pointer = true; frame.script.pointer_x = -0.8f;
    result = priority.sample(frame, host);
    check(result.input.pointer_x == 0.3f, "fresh physical mouse wins over nonforced script");
    frame.script_pointer_force = true;
    host.advance(); result = priority.sample(frame, host);
    check(result.input.pointer_x == -0.8f, "forced script takes pointer");

    LiveControlsEngine raw_priority;
    frame.script_pointer_force = false;
    host.state.raw_motion = false;
    (void)raw_priority.sample(frame, host);
    host.advance(500'000); result = raw_priority.sample(frame, host);
    check(result.input.pointer_x == -0.8f, "stationary absolute sample expires script grace");
    host.state.raw_motion = true;
    host.advance(); result = raw_priority.sample(frame, host);
    check(result.input.pointer_x == 0.3f && result.input.pointer_y == -0.4f,
          "opposing raw movement renews activity without integrating pointer coordinates");
    host.state.raw_motion = false;
    host.advance(500'000); result = raw_priority.sample(frame, host);
    check(result.input.pointer_x == -0.8f, "consumed raw activity cannot latch permanently");
}

void motion_context_and_instances() {
    auto config = default_controls_config();
    const auto scheme = ControlScheme::SwitchPro;
    config.tune(scheme).gyro_pointer = true;
    config.tune(scheme).pointer_hide_seconds = 0;
    config.table(scheme)[GameInput::PointerRecenter] = {InputSource{SourceKind::Button, pad::kRightShoulderBit}};
    LivePad pad; pad.sample.connected = true; pad.sample.scheme = scheme; pad.device_slot = 0;
    pad.imu_live = true; pad.gyro_x = 0.1f;
    LiveControlsFrame frame{config}; frame.use_pads = true; frame.window_focused = true;
    frame.pads = std::span(&pad, 1);
    LiveControlsEngine first, second; Host host;
    (void)first.sample(frame, host); host.advance();
    auto result = first.sample(frame, host);
    check(result.input.pointer_on && result.input.pointer_x > 0.05f, "native gyro moves pointer");
    const auto separate = second.sample(frame, host);
    check(near(separate.input.pointer_x, 0), "engine instances have independent pointer history");
    pad.sample.buttons = pad::bit(pad::kRightShoulderBit);
    host.advance(); result = first.sample(frame, host);
    check(result.input.pointer_on && near(result.input.pointer_x, 0), "recenter holds against gyro movement");
    // A tilt section takes the hold as its neutral and then reads the tilt from it; the gyro pointer stays on.
    pad.gravity_valid = true;
    for (const auto section : {tilt::Section::StarBall, tilt::Section::Ray}) {
        frame.tilt_section = section;
        pad.gravity = {0.0f, 1.0f, 0.0f};
        host.advance(); result = first.sample(frame, host);
        check(result.input.pointer_on && result.input.lean == Lean{0.0f, 0.0f, 1.0f},
              "the hold is the tilt section's neutral and the gyro pointer stays on");
        pad.gravity = tilt::up_from_angles(15.0f, 0.0f);
        host.advance(); result = first.sample(frame, host);
        check(result.input.pointer_on && result.input.lean[0] > 0.25f && result.input.lean[2] > 0.95f &&
                  !result.input.has_roll && !result.input.has_distance,
              "native tilt leans right; no controller measures the pointer's roll or distance");
    }

    config.table(scheme)[GameInput::A] = {};
    config.table(scheme)[GameInput::B] = {};
    config.table(scheme)[GameInput::JumpBack] = {InputSource{SourceKind::Button, pad::kEastBit}};
    pad.sample.buttons = pad::bit(pad::kEastBit); frame.tilt_section = tilt::Section::None;
    LiveControlsEngine context;
    frame.context = PlayContext::Play; result = context.sample(frame, host);
    check(result.input.buttons.a && !result.input.buttons.b, "jump/back press in play jumps");
    frame.context = PlayContext::Menu; host.advance(); result = context.sample(frame, host);
    check(result.input.buttons.a && !result.input.buttons.b, "held jump does not become menu back");
    pad.sample.buttons = 0; host.advance(); (void)context.sample(frame, host);
    pad.sample.buttons = pad::bit(pad::kEastBit); host.advance(); result = context.sample(frame, host);
    check(!result.input.buttons.a && result.input.buttons.b, "fresh menu press goes back");
}

// The SDL hosts' inputs: on-screen controls, the device's own sensors, the finger as the mouse, the default R recenter.
void host_controls_and_device_motion() {
    auto config = default_controls_config();
    LiveControlsEngine engine; Host host;
    LiveControlsFrame frame{config}; frame.window_focused = true;
    frame.extra.pressed = game_input_bit(GameInput::A); frame.extra.stick_x = 0.5f;
    auto result = engine.sample(frame, host);
    check(result.input.buttons.a && result.input.stick_x == nunchuk_stick(0.5f, 0).x, "on-screen controls merge");
    frame.extra = {};
    frame.device_shake = true;
    const tilt::Vec3 up{0.0f, 1.0f, 0.0f};
    frame.device_up = &up; frame.tilt_section = tilt::Section::StarBall;
    host.advance(); result = engine.sample(frame, host);
    const tilt::Vec3 turned = tilt::up_from_angles(0.0f, 15.0f);
    frame.device_up = &turned;
    host.advance(); result = engine.sample(frame, host);
    check(result.input.shake && result.input.lean[1] > 0.25f, "device sensors shake and steer without a controller");

    // A mouse pointer and a stick's stay on in a tilt section.
    for (const auto section : {tilt::Section::StarBall, tilt::Section::Ray}) {
        LiveControlsEngine pointing; Host mouse;
        LiveControlsFrame at{config}; at.window_focused = true; at.use_keyboard = true; at.allow_absolute_pointer = true;
        at.tilt_section = section;
        mouse.state.polled = true; mouse.state.absolute_valid = true; mouse.state.inside_client = true;
        mouse.state.raw_motion = true; mouse.state.projected = {0.4f, 0.2f, true};
        result = pointing.sample(at, mouse);
        check(result.input.pointer_on && result.input.pointer_x == 0.4f, "a mouse pointer stays on in a tilt section");

        LiveControlsEngine aiming; Host clock;
        LivePad stick; stick.sample.connected = true; stick.sample.scheme = ControlScheme::Xbox; stick.device_slot = 0;
        stick.sample.axes[2] = 0.8f;
        LiveControlsFrame held{config}; held.window_focused = true; held.use_pads = true; held.pads = std::span(&stick, 1);
        held.tilt_section = section;
        (void)aiming.sample(held, clock);
        for (int i = 0; i < 5; ++i) { clock.advance(); result = aiming.sample(held, clock); }
        check(result.pointer_owner == PointerSource::Stick && result.input.pointer_on && result.input.pointer_x > 0.0f,
              "a stick pointer stays on in a tilt section");
    }

    const auto scheme = ControlScheme::SwitchPro;
    config.tune(scheme).gyro_pointer = true;
    config.tune(scheme).pointer_hide_seconds = 0;
    LiveControlsEngine shared; Host finger;
    LivePad pad; pad.sample.connected = true; pad.sample.scheme = scheme; pad.device_slot = 0; pad.imu_live = true;
    LiveControlsFrame pads{config}; pads.use_pads = true; pads.window_focused = true; pads.allow_absolute_pointer = true;
    pads.pads = std::span(&pad, 1);
    finger.state.polled = true; finger.state.absolute_valid = true; finger.state.inside_client = true;
    finger.state.raw_motion = true; finger.state.projected = {0.4f, 0.2f, true};
    result = shared.sample(pads, finger);
    check(result.pointer_owner == PointerSource::Mouse && result.input.pointer_x == 0.4f, "finger owns the pointer");
    finger.state.raw_motion = false; finger.state.inside_client = false; finger.state.projected.visible = false;
    pad.gyro_x = 0.1f;
    for (int i = 0; i < 20; ++i) { finger.advance(); result = shared.sample(pads, finger); }
    check(result.pointer_owner == PointerSource::Gyro && result.input.pointer_x > 0.4f,
          "gyro takes the pointer from where the finger left it");
    pad.sample.buttons = pad::bit(pad::kRightShoulderBit);
    finger.advance(); result = shared.sample(pads, finger);
    check(result.input.pointer_on && near(result.input.pointer_x, 0) && near(result.input.pointer_y, 0),
          "R recenters by default");

    // A controller held while the mouse aims: its hand tremor (about 10 degrees a second) never takes the pointer.
    LiveControlsEngine aim; Host mouse;
    pad.sample.buttons = 0;
    pad.gyro_x = 0.5f * 0.016667f;
    mouse.state = finger.state;
    mouse.state.raw_motion = true; mouse.state.inside_client = true; mouse.state.projected = {-0.3f, 0.1f, true};
    result = aim.sample(pads, mouse);
    mouse.state.raw_motion = false;
    for (int i = 0; i < 60; ++i) { mouse.advance(); result = aim.sample(pads, mouse); }
    check(result.pointer_owner == PointerSource::Mouse && result.input.pointer_x == -0.3f,
          "a resting mouse keeps the pointer from a hand-held gyro");

    // Turned half a picture past the top and back, the pointer comes back where it was: the hand and the pointer stay
    // together.
    LiveControlsEngine turn; Host clock;
    pad.gyro_x = 0.0f;
    pad.gyro_y = 0.0f;
    (void)turn.sample(pads, clock);
    pad.gyro_y = 0.1f;
    for (int i = 0; i < 15; ++i) { clock.advance(); result = turn.sample(pads, clock); }
    check(!result.input.pointer_on, "pointed past the top the pointer hides");
    pad.gyro_y = -0.1f;
    for (int i = 0; i < 15; ++i) { clock.advance(); result = turn.sample(pads, clock); }
    check(result.input.pointer_on && std::fabs(result.input.pointer_y) < 0.001f,
          "turned back, the pointer is where the controller points");
}
}
// A resting mouse pointer hides in play after kMouseHideSeconds, and never over the host's menus: the game under them may
// report no mode (-1, read as play), and the player points at the menu with it.
void controller_stick_hides_after_idle(bool menu, std::int32_t star_pointer_mode) {
    auto config = default_controls_config();
    LiveControlsEngine engine;
    Host host;
    LivePad pad;
    pad.sample.connected = true;
    pad.sample.scheme = ControlScheme::Xbox;
    pad.device_slot = 0;
    pad.sample.axes[2] = 0.85f;
    LiveControlsFrame frame{config};
    frame.window_focused = true;
    frame.use_pads = true;
    frame.pads = std::span(&pad, 1);
    frame.context = menu ? PlayContext::Menu : PlayContext::Play;
    frame.star_pointer_mode = star_pointer_mode;
    host.advance();
    auto result = engine.sample(frame, host);
    check(result.input.pointer_on, menu ? "file select stick pointer starts visible"
                                        : "play stick pointer starts visible");
    pad.sample.axes[2] = 0.0f;
    pad.sample.axes[3] = 0.0f;
    for (int i = 0; i < 70; ++i) {
        host.advance();
        result = engine.sample(frame, host);
    }
    check(!result.input.pointer_on, menu ? "file select stick pointer hides after one second idle"
                                           : "play stick pointer hides after one second idle");
    pad.sample.axes[2] = 0.7f;
    host.advance();
    result = engine.sample(frame, host);
    check(result.input.pointer_on, "moving the stick shows the pointer again");
}

void file_select_stick_hides_after_idle() {
    controller_stick_hides_after_idle(true, kStarPointerModeFileSelect);
}

void play_stick_hides_after_idle() {
    controller_stick_hides_after_idle(false, 25);
}

void controller_idle_rest_fades_visually() {
    auto config = default_controls_config();
    LiveControlsEngine engine;
    Host host;
    LivePad pad;
    pad.sample.connected = true;
    pad.sample.scheme = ControlScheme::Xbox;
    pad.device_slot = 0;
    pad.sample.axes[2] = 0.85f;
    LiveControlsFrame frame{config};
    frame.window_focused = true;
    frame.use_pads = true;
    frame.pads = std::span(&pad, 1);
    frame.context = PlayContext::Play;
    host.advance();
    (void)engine.sample(frame, host);
    pad.sample.axes[2] = 0.0f;
    LiveControlsResult result{};
    for (int i = 0; i < 200; ++i) {
        host.advance();
        result = engine.sample(frame, host);
        if (!result.input.pointer_on) {
            break;
        }
    }
    check(!result.input.pointer_on, "idle still turns pointer off");
    const float fading = result.pointer_rest_present;
    for (int i = 0; i < 5; ++i) {
        host.advance();
        result = engine.sample(frame, host);
    }
    check(result.pointer_rest_present < fading && result.pointer_rest_present > 0.0f,
          "rest-hide shrinks and fades the pointer after idle");
    for (int i = 0; i < 20; ++i) {
        host.advance();
        result = engine.sample(frame, host);
        if (result.pointer_rest_present == 0.0f) {
            break;
        }
    }
    check(result.pointer_rest_present == 0.0f, "rest-hide fade-out reaches zero");
    pad.sample.axes[2] = 0.9f;
    for (int i = 0; i < 8; ++i) {
        host.advance();
        result = engine.sample(frame, host);
    }
    check(result.input.pointer_on && near(result.pointer_rest_present, 1.0f),
          "stick input restores the pointer and full strength");
}

void file_select_stick_idle_clears_menu_inject_cursor() {
    auto config = default_controls_config();
    LiveControlsEngine engine;
    Host host;
    LivePad pad;
    pad.sample.connected = true;
    pad.sample.scheme = ControlScheme::Xbox;
    pad.device_slot = 0;
    pad.sample.axes[2] = 0.85f;
    LiveControlsFrame frame{config};
    frame.window_focused = true;
    frame.use_pads = true;
    frame.pads = std::span(&pad, 1);
    frame.context = PlayContext::Menu;
    frame.star_pointer_mode = kStarPointerModeFileSelect;
    host.advance();
    auto result = engine.sample(frame, host);
    check(result.menu_pointer_cursor, "file select stick keeps menu inject eligible while moving");
    pad.sample.axes[2] = 0.0f;
    pad.sample.axes[3] = 0.0f;
    for (int i = 0; i < 70; ++i) {
        host.advance();
        result = engine.sample(frame, host);
    }
    check(!result.input.pointer_on && !result.menu_pointer_cursor,
          "file select idle hide turns off pointer and orbit menu inject cursor");
}

void gyro_idle_hides_over_orbit_look() {
    galaxy::luma_input::native_orbit_set_look(true, 1.0f);
    struct OrbitLookGuard {
        ~OrbitLookGuard() { galaxy::luma_input::native_orbit_set_look(false, 1.0f); }
    } guard;
    auto config = default_controls_config();
    config.tune(ControlScheme::SwitchPro).gyro_pointer = true;
    LiveControlsEngine engine;
    Host host;
    LivePad pad;
    pad.sample.connected = true;
    pad.sample.scheme = ControlScheme::SwitchPro;
    pad.device_slot = 2;
    pad.imu_live = true;
    pad.gyro_x = 0.15f;
    LiveControlsFrame frame{config};
    frame.window_focused = true;
    frame.use_pads = true;
    frame.context = PlayContext::Play;
    frame.pads = std::span(&pad, 1);
    host.advance();
    (void)engine.sample(frame, host);
    pad.gyro_x = 0.0f;
    pad.gyro_y = 0.0f;
    LiveControlsResult result{};
    for (int i = 0; i < 70; ++i) {
        host.advance();
        result = engine.sample(frame, host);
    }
    check(!result.input.pointer_on,
          "gyro pointer hides after idle even while orbit look pins coordinates to center");
}

void file_select_stick_keeps_pointer_after_pad_button() {
    auto config = default_controls_config();
    LiveControlsEngine engine;
    Host host;
    LivePad pad;
    pad.sample.connected = true;
    pad.sample.scheme = ControlScheme::Xbox;
    pad.device_slot = 0;
    pad.sample.axes[2] = 0.85f;
    LiveControlsFrame frame{config};
    frame.window_focused = true;
    frame.use_pads = true;
    frame.pads = std::span(&pad, 1);
    frame.context = PlayContext::Menu;
    frame.star_pointer_mode = kStarPointerModeFileSelect;
    host.advance();
    auto result = engine.sample(frame, host);
    check(result.input.pointer_on && result.pointer_owner == PointerSource::Stick && result.menu_pointer_cursor,
          "file select shows the stick-owned Star Pointer");
    pad.sample.buttons = pad::bit(pad::kSouthBit);
    host.advance();
    result = engine.sample(frame, host);
    pad.sample.buttons = 0u;
    host.advance();
    result = engine.sample(frame, host);
    check(result.input.pointer_on && result.pointer_owner == PointerSource::Stick,
          "after A/B and D-pad, file select stick still moves the pointer");
}

void menu_controller_hides_pointer() {
    auto config = default_controls_config();
    LiveControlsEngine engine;
    Host host;
    LivePad pad;
    pad.sample.connected = true;
    pad.sample.scheme = ControlScheme::Xbox;
    pad.device_slot = 0;
    pad.sample.axes[2] = 0.85f;
    LiveControlsFrame frame{config};
    frame.window_focused = true;
    frame.use_pads = true;
    frame.pads = std::span(&pad, 1);
    frame.host_menu = true;
    for (int i = 0; i < 8; ++i) {
        host.advance();
        auto result = engine.sample(frame, host);
        check(!result.input.pointer_on, i == 0 ? "controller navigation hides the host menu pointer at once"
                                               : "host menu pointer stays off on controller");
    }
    frame.host_menu = false;
    frame.context = PlayContext::Menu;
    host.advance();
    auto result = engine.sample(frame, host);
    check(!result.input.pointer_on && result.pointer_owner == PointerSource::Stick,
          "in-game menus hide the stick-owned menu pointer too");
}

void menu_mouse_keeps_pointer() {
    auto config = default_controls_config();
    LiveControlsEngine engine;
    Host host;
    LiveControlsFrame frame{config};
    frame.window_focused = true;
    frame.use_keyboard = true;
    frame.allow_absolute_pointer = true;
    frame.host_menu = true;
    host.state.polled = true;
    host.state.absolute_valid = true;
    host.state.inside_client = true;
    host.state.raw_motion = true;
    host.state.projected = {0.15f, -0.1f, true};
    auto result = engine.sample(frame, host);
    check(result.input.pointer_on && result.pointer_owner == PointerSource::Mouse,
          "mouse keeps the menu pointer over host menus");
}

void menu_mouse_then_pad_button_hides_pointer() {
    auto config = default_controls_config();
    LiveControlsEngine engine;
    Host host;
    LivePad pad;
    pad.sample.connected = true;
    pad.sample.scheme = ControlScheme::Xbox;
    pad.device_slot = 0;
    LiveControlsFrame frame{config};
    frame.window_focused = true;
    frame.use_keyboard = true;
    frame.use_pads = true;
    frame.allow_absolute_pointer = true;
    frame.host_menu = true;
    frame.pads = std::span(&pad, 1);
    host.state.polled = true;
    host.state.absolute_valid = true;
    host.state.inside_client = true;
    host.state.raw_motion = true;
    host.state.projected = {0.2f, 0.05f, true};
    auto result = engine.sample(frame, host);
    check(result.input.pointer_on && result.pointer_owner == PointerSource::Mouse, "mouse move shows the menu pointer");
    host.state.raw_motion = false;
    host.advance();
    result = engine.sample(frame, host);
    check(result.input.pointer_on, "resting mouse keeps the menu pointer before pad input");
    pad.sample.buttons = pad::bit(pad::kSouthBit);
    host.advance();
    result = engine.sample(frame, host);
    check(!result.input.pointer_on, "a pad button hides the menu pointer while the mouse rests");
    pad.sample.buttons = 0u;
    host.advance();
    result = engine.sample(frame, host);
    check(!result.input.pointer_on, "releasing the pad button keeps the menu pointer hidden");
    host.state.raw_motion = true;
    host.advance();
    result = engine.sample(frame, host);
    check(result.input.pointer_on && result.pointer_owner == PointerSource::Mouse,
          "moving the mouse again shows the menu pointer");
}

void resting_mouse_over_host_menu() {
    auto config = default_controls_config();
    for (const bool menu : {false, true}) {
        LiveControlsEngine engine; Host host;
        LiveControlsFrame frame{config}; frame.use_keyboard = true; frame.allow_absolute_pointer = true;
        frame.window_focused = true; frame.host_menu = menu;
        host.state.polled = true; host.state.absolute_valid = true; host.state.inside_client = true;
        host.state.raw_motion = true; host.state.projected = {0.2f, 0.1f, true};
        auto result = engine.sample(frame, host);
        check(result.input.pointer_on && result.pointer_owner == PointerSource::Mouse, "the moved mouse has the pointer");
        host.state.raw_motion = false;
        for (int i = 0; i < 6 * 60; ++i) { host.advance(); result = engine.sample(frame, host); }
        check(result.input.pointer_on == menu,
              menu ? "a resting mouse pointer stays over the host's menu" : "a resting mouse pointer hides in play");
    }
}
// No mod's look, no host look work (M-069): the host's look motion is never asked (on Windows it took the raw mouse's
// lock; on SDL hosts it projected the finger), however many reads.
class RuntimeSettingsRestore final {
public:
    RuntimeSettingsRestore() : saved_(galaxy::get_runtime_settings()) {}
    ~RuntimeSettingsRestore() { galaxy::set_runtime_settings(saved_); }
private:
    galaxy::RuntimeSettings saved_;
};

void steam_trackpad_shoulder_buttons() {
    RuntimeSettingsRestore guard;
    auto config = default_controls_config();
    LiveControlsEngine engine;
    Host host;
    LivePad pad;
    pad.sample.connected = true;
    pad.sample.scheme = ControlScheme::Steam;
    pad.device_slot = 0;
    LiveControlsFrame frame{config};
    frame.window_focused = true;
    frame.use_pads = true;
    frame.context = PlayContext::Play;
    frame.pads = std::span(&pad, 1);

    galaxy::RuntimeSettings settings = galaxy::get_runtime_settings();
    settings.steam_controller.trackpad_touch_cursor = true;
    galaxy::set_runtime_settings(settings);

    pad.sample.buttons = pad::bit(pad::kLeftShoulderBit);
    host.advance();
    auto result = engine.sample(frame, host);
    check(result.orbit_pad_mouse_left && !result.orbit_pad_mouse_right,
          "trackpad mode: L1 fires Star Bits, not aim");
    check(result.input.buttons.b, "trackpad mode: L1 maps to Wii B");

    pad.sample.buttons = pad::bit(pad::kRightShoulderBit);
    host.advance();
    result = engine.sample(frame, host);
    check(result.orbit_pad_mouse_left && !result.orbit_pad_mouse_right,
          "trackpad mode: R1 still fires Star Bits");

    settings.steam_controller.trackpad_touch_cursor = false;
    galaxy::set_runtime_settings(settings);
    LiveControlsEngine legacy;
    pad.sample.buttons = pad::bit(pad::kLeftShoulderBit);
    host.advance();
    result = legacy.sample(frame, host);
    check(result.orbit_pad_mouse_right && !result.orbit_pad_mouse_left,
          "trackpad off: L1 aims (pointer recenter), not Star Bits");
    check(!result.input.buttons.b, "trackpad off: L1 is not Wii B");

    pad.sample.buttons = pad::bit(pad::kRightShoulderBit);
    host.advance();
    result = legacy.sample(frame, host);
    check(result.orbit_pad_mouse_left && !result.orbit_pad_mouse_right,
          "trackpad off: R1 fires Star Bits");
}

void no_look_no_host_work() {
    auto config = default_controls_config();
    LiveControlsEngine engine; Host host;
    LiveControlsFrame frame{config}; frame.window_focused = true; frame.use_keyboard = true;
    frame.allow_absolute_pointer = true;
    for (int i = 0; i < 10; ++i) { host.advance(); (void)engine.sample(frame, host); }
    check(host.looks == 0, "with no look, the host's look motion is never asked");
}

void keyboard_menu_back_escape() {
    auto config = default_controls_config();
    LiveControlsEngine engine;
    Host host;
    LiveControlsFrame frame{config};
    frame.use_keyboard = true;
    frame.window_focused = true;
    frame.context = PlayContext::Menu;
    constexpr std::uint8_t kEscape = 0x1Bu;
    frame.keyboard_levels.set_key(kEscape, true);
    auto result = engine.sample(frame, host);
    check(result.input.buttons.b, "Menu + Escape -> buttons.b");
    frame.keyboard_levels.set_key(kEscape, false);
    frame.keyboard_levels.set_key(static_cast<std::uint8_t>(keys::LSHIFT), true);
    host.advance();
    result = engine.sample(frame, host);
    check(!result.input.buttons.b, "Menu + LShift -> buttons.b false");
    frame.keyboard_levels.set_key(static_cast<std::uint8_t>(keys::LSHIFT), false);
    frame.keyboard_levels.mouse = 1u << static_cast<unsigned>(MouseButton::Right);
    host.advance();
    result = engine.sample(frame, host);
    check(result.input.buttons.b, "Menu + right mouse (bound to B) -> buttons.b");
    frame.keyboard_levels.mouse = 0;
    frame.context = PlayContext::Play;
    frame.keyboard_levels.set_key(kEscape, true);
    host.advance();
    result = engine.sample(frame, host);
    check(!result.input.buttons.a && !result.input.buttons.b, "Play + Escape -> no jump and no back");
    frame.keyboard_levels.set_key(kEscape, false);
    frame.keyboard_levels.set_key(static_cast<std::uint8_t>(keys::LSHIFT), true);
    host.advance();
    result = engine.sample(frame, host);
    check(result.input.buttons.b, "Play + LShift -> buttons.b (Star Bits)");
}

int main() {
    try {
        families_and_keyboard(); mouse_samples(); motion_context_and_instances(); host_controls_and_device_motion();
        steam_trackpad_shoulder_buttons();
        no_look_no_host_work();
        keyboard_menu_back_escape();
        file_select_stick_hides_after_idle();
        play_stick_hides_after_idle();
        controller_idle_rest_fades_visually();
        file_select_stick_idle_clears_menu_inject_cursor();
        gyro_idle_hides_over_orbit_look();
        file_select_stick_keeps_pointer_after_pad_button();
        menu_controller_hides_pointer();
        menu_mouse_keeps_pointer();
        menu_mouse_then_pad_button_hides_pointer();
        resting_mouse_over_host_menu();
        std::cout << "live controls families, mouse, motion, context, host controls and independent state passed\n";
        return 0;
    } catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
