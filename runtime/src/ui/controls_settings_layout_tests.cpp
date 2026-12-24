// CONTROLS page layout helpers and settings right-stick scroll rates.
#include "galaxy/ui/controls_settings_layout.h"
#include "galaxy/ui/settings_model.h"

#include <cmath>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
using galaxy::input::ControlScheme;
using galaxy::ui::SettingsRow;
void check(bool value, const char* message) {
    if (!value) {
        throw std::runtime_error(message);
    }
}

void steam_visibility() {
    check(!galaxy::ui::controls_steam_settings_visible(ControlScheme::Xbox), "Xbox device hides Steam settings");
    check(!galaxy::ui::controls_steam_settings_visible(ControlScheme::PlayStation), "PlayStation hides Steam settings");
    check(galaxy::ui::controls_steam_settings_visible(ControlScheme::Steam), "Steam device shows Steam settings");
}

void prune_empty_steam_subheading() {
    std::vector<SettingsRow> rows;
    rows.push_back(SettingsRow{"INPUT", {}, nullptr, {}, true});
    rows.push_back(SettingsRow{"INPUT MODE", "AUTO", nullptr, {}, false});
    rows.push_back(galaxy::ui::settings_subheading("STEAM"));
    galaxy::ui::prune_empty_settings_headers(rows);
    check(rows.size() == 2u && rows[1].label == "INPUT MODE", "empty Steam subheading is pruned; Input rows stay");
}

void right_stick_scroll() {
    namespace scroll = galaxy::ui::settings_pad_scroll;
    std::uint64_t last = 0u;
    check(scroll::right_stick_wheel_delta(0.0f, 100u, last) == 0.0f, "neutral stick scrolls nothing");
    check(scroll::right_stick_wheel_delta(0.1f, 200u, last) == 0.0f, "inside deadzone scrolls nothing");
    const float down = scroll::right_stick_wheel_delta(-1.0f, 300u, last);
    check(down > 0.0f, "stick down scrolls the list down");
    const float up = scroll::right_stick_wheel_delta(1.0f, 400u, last);
    check(up < 0.0f, "stick up scrolls the list up");
    const float rate = scroll::right_stick_wheel_delta(-1.0f, 500u, last);
    check(std::fabs(rate - down) < 0.01f, "full deflection scroll rate is stable over time");
}
}  // namespace

int main() {
    try {
        steam_visibility();
        prune_empty_steam_subheading();
        right_stick_scroll();
    } catch (const std::exception& ex) {
        std::cerr << "controls_settings_layout_tests FAILED: " << ex.what() << '\n';
        return 1;
    }
    std::cout << "controls_settings_layout_tests: every case holds\n";
    return 0;
}