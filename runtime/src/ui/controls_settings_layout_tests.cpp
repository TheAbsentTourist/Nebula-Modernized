// CONTROLS page layout helpers and settings right-stick scroll rates.
#include "galaxy/native_settings_pad.h"
#include "galaxy/ui/controls_settings_layout.h"
#include "galaxy/ui/home_menu_model.h"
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

void list_scrollbar() {
    namespace scroll = galaxy::ui::settings_list_scroll;
    const scroll::Metrics bar = scroll::metrics(100.0f, 0.0f, 200.0f, 400.0f, 0.0f, false);
    check(bar.visible, "overflowing list shows a scrollbar");
    check(bar.track_x == 212.0f, "track sits inset from the list right edge");
    check(bar.thumb_height == 25.0f, "thumb height matches content proportion");
    check(bar.thumb_center_y == 87.5f, "scroll zero pins the thumb to the top");
    check(scroll::scroll_for_thumb_center_y(bar.thumb_center_y, bar) == 0.0f, "top thumb is scroll zero");
    const scroll::Metrics mid = scroll::metrics(100.0f, 0.0f, 200.0f, 400.0f, 150.0f, false);
    check(scroll::scroll_for_thumb_center_y(mid.thumb_center_y, mid) == 150.0f, "thumb center matches its scroll");
    check(scroll::hit_test(mid.track_x, mid.thumb_center_y, mid) == scroll::Hit::Thumb, "pointer over thumb hits thumb");
    check(scroll::hit_test(mid.track_x, mid.list_top, mid) == scroll::Hit::Track, "pointer above thumb hits track");
    check(scroll::hit_test(mid.track_x + 20.0f, mid.thumb_center_y, mid) == scroll::Hit::None,
          "wide hit test still misses far from the track");
    check(scroll::scroll_from_thumb_drag(80.0f, 40.0f, 150.0f, mid) == 300.0f,
          "dragging the thumb down doubles scroll at half travel");
}

void right_stick_scroll() {
    namespace scroll = galaxy::ui::settings_pad_scroll;
    std::uint64_t last = 0u;
    check(scroll::right_stick_wheel_delta(0.0f, 100u, last) == 0.0f, "neutral stick scrolls nothing");
    check(scroll::right_stick_wheel_delta(0.1f, 200u, last) == 0.0f, "inside deadzone scrolls nothing");
    const float down = scroll::right_stick_wheel_delta(-1.0f, 300u, last);
    check(down < 0.0f, "stick down yields negative wheel (mScrollTarget -= wheel scrolls down)");
    const float up = scroll::right_stick_wheel_delta(1.0f, 400u, last);
    check(up > 0.0f, "stick up yields positive wheel (mScrollTarget -= wheel scrolls up)");
    const float rate = scroll::right_stick_wheel_delta(-1.0f, 500u, last);
    check(std::fabs(rate - down) < 0.01f, "full deflection scroll rate is stable over time");
    const std::uint64_t t0 = 600u;
    last = t0;
    (void)scroll::right_stick_wheel_delta(-1.0f, t0 + 100u, last);
    const float per_100ms = scroll::right_stick_wheel_delta(-1.0f, t0 + 200u, last);
    check(std::fabs(per_100ms + scroll::kWheelPerSecond * 0.1f) < 0.01f,
          "full deflection wheel delta matches kWheelPerSecond");
}

void settings_list_whole_row_count_matches_menu() {
    namespace list = galaxy::ui::settings_list_scroll;
    check(list::settings_list_whole_row_count(100.0f, 100.0f - list::kMenuRowHeightLayout * 7.0f) == 7u,
          "seven row-heights yield seven whole rows");
    check(list::settings_list_whole_row_count(50.0f, 10.0f) == 1u, "tiny list room still counts one row");
}

void settings_menu_wheel_layout_height_matches_read_pointer() {
    namespace scroll = galaxy::ui::settings_pad_scroll;
    check(scroll::settings_menu_wheel_layout_height(16.0 / 9.0) == scroll::kAuthoredScreenLines,
          "16:9 wheel height is NEBULA_AUTHORED_LINES layout units");
    check(std::fabs(scroll::settings_menu_wheel_layout_height(4.0 / 3.0) - scroll::kAuthoredScreenLines * (4.0f / 3.0f)) <
              0.01f,
          "4:3 wheel height scales with layout vertical_fit");
}

void pad_scroll_viewport_indices_near_top() {
    namespace scroll = galaxy::ui::settings_pad_scroll;
    constexpr unsigned kVisible = 7u;
    constexpr unsigned kCount = 30u;
    const float near_top[] = {0.0f, 0.2f, 0.5f};
    for (const float first : near_top) {
        const auto [lo, hi] = scroll::pad_fully_visible_row_indices(first, kCount, kVisible);
        check(lo <= hi && lo < kCount && hi < kCount,
              "viewport indices stay in range at low fractional scroll");
        check(lo == 0u, "low fractional scroll does not underflow the first row index");
    }
}

void pad_scroll_keeps_selection_in_view() {
    namespace scroll = galaxy::ui::settings_pad_scroll;
    constexpr unsigned kVisible = 9u;
    constexpr unsigned kCount = 20u;
    const float kScreen = scroll::settings_menu_wheel_layout_height(16.0 / 9.0);
    const auto is_heading = [](unsigned row) { return row == 5u || row == 15u; };
    float first = 0.0f;
    constexpr unsigned kSelected = 2u;
    const float row_delta = scroll::wheel_turn_to_row_scroll(-1200.0f, kScreen);
    first = scroll::advance_first_visible_row(first, row_delta, kCount, kVisible);
    check(first > static_cast<float>(kSelected), "stick down scrolls the list down (larger first row)");
    const unsigned clamped =
        scroll::clamp_selected_to_pad_visible_window(kSelected, first, kCount, kVisible, is_heading);
    const auto [win_first, win_last] = scroll::pad_fully_visible_row_indices(first, kCount, kVisible);
    check(clamped >= win_first && clamped <= win_last, "selection moves into the fully visible window");
    check(!is_heading(clamped), "clamped selection skips headings");
    const unsigned unchanged = scroll::clamp_selected_to_pad_visible_window(9u, 1.0f, kCount, kVisible, is_heading);
    check(unchanged == 9u, "selection inside the window is unchanged");
}

void pad_scroll_fractional_view_bounds() {
    namespace scroll = galaxy::ui::settings_pad_scroll;
    constexpr unsigned kCount = 30u;
    const auto not_heading = [](unsigned) { return false; };
    const unsigned visible_counts[] = {3u, 7u, 9u, 11u};
    for (const unsigned visible_rows : visible_counts) {
        for (unsigned step = 0u; step <= 100u; ++step) {
            const float first = static_cast<float>(step) * 0.1f;
            const auto [win_first, win_last] = scroll::pad_fully_visible_row_indices(first, kCount, visible_rows);
            check(win_last >= win_first, "fully visible window is never empty");
            check(win_last - win_first + 1u <= visible_rows + 2u,
                  "scroll-margin window exceeds the viewport by at most one margin row on each side");
            if (first > 0.5f) {
                const unsigned below = win_first > 0u ? win_first - 1u : 0u;
                const unsigned clamped_below = scroll::clamp_selected_to_pad_visible_window(below, first, kCount,
                                                                                            visible_rows, not_heading);
                check(clamped_below >= win_first && clamped_below <= win_last,
                      "selection below the window clamps into fully visible rows");
            }
            const unsigned above = win_last + 1u < kCount ? win_last + 1u : kCount - 1u;
            const unsigned clamped_above = scroll::clamp_selected_to_pad_visible_window(above, first, kCount,
                                                                                          visible_rows, not_heading);
            check(clamped_above >= win_first && clamped_above <= win_last,
                  "selection above the window clamps into fully visible rows");
        }
    }
    constexpr unsigned kSevenVisible = 7u;
    const auto [lo, hi] = scroll::pad_fully_visible_row_indices(9.5f, kCount, kSevenVisible);
    check(lo <= 9u && hi >= 9u, "fractional scroll keeps the selection row inside the margin window");
    check(scroll::clamp_selected_to_pad_visible_window(9u, 9.5f, kCount, kSevenVisible, not_heading) == 9u,
          "selection is not clamped ahead of the eased list at fractional scroll");
    (void)hi;
}

void pad_scroll_selection_tracks_layout_scroll_not_scroll_target() {
    namespace scroll = galaxy::ui::settings_pad_scroll;
    namespace list = galaxy::ui::settings_list_scroll;
    constexpr unsigned kVisible = 7u;
    constexpr unsigned kCount = 30u;
    const auto not_heading = [](unsigned) { return false; };
    const float kScreen = scroll::settings_menu_wheel_layout_height(16.0 / 9.0);
    constexpr float kPerFrame = scroll::kWheelPerSecond * 0.016f;  // one 60 Hz frame at full tilt
    const float row_per_frame = scroll::wheel_turn_to_row_scroll(-kPerFrame, kScreen);
    float scroll_target_rows = 0.0f;
    float scroll_layout = 0.0f;
    unsigned selected = 2u;
    for (unsigned frame = 0u; frame < 240u; ++frame) {
        scroll_target_rows =
            scroll::advance_first_visible_row(scroll_target_rows, row_per_frame, kCount, kVisible);
        const float target_layout = scroll_target_rows * list::kMenuRowHeightLayout;
        // NebulaSettingsMenu::placeRows eases mScroll toward mScrollTarget at 0.5 per frame.
        scroll_layout = scroll::ease_list_scroll_layout(scroll_layout, target_layout);
        const float visual_first = scroll_layout / list::kMenuRowHeightLayout;
        const unsigned clamped =
            scroll::clamp_selected_to_pad_visible_window(selected, visual_first, kCount, kVisible, not_heading);
        if (clamped == selected) {
            continue;
        }
        const auto [win_first, win_last] = scroll::pad_fully_visible_row_indices(visual_first, kCount, kVisible);
        check(selected < win_first || selected > win_last,
              "selection moves only after it leaves the eased list viewport");
        selected = clamped;
    }
}

void pad_scroll_max_first_tracks_visible_rows() {
    namespace scroll = galaxy::ui::settings_pad_scroll;
    constexpr unsigned kCount = 40u;
    const unsigned visible_counts[] = {3u, 7u, 9u, 11u};
    for (const unsigned visible_rows : visible_counts) {
        float first = 0.0f;
        // Stick down: negative row_delta increases first_visible toward the list bottom.
        for (unsigned i = 0u; i < 50u; ++i) {
            first = scroll::advance_first_visible_row(first, -1.0f, kCount, visible_rows);
        }
        check(first == static_cast<float>(kCount - visible_rows), "scroll clamp matches the live visible row count");
    }
}

void home_menu_escape_back_closes() {
    using galaxy::ui::HomeAction;
    using galaxy::ui::HomeMenuModel;
    galaxy::input::NativeSettingsPadState pad{};
    constexpr auto step = [](galaxy::input::NativeSettingsPadState& state, std::uint16_t buttons) {
        return galaxy::input::native_settings_pad_step(state, buttons, 0.0f, 0.0f, true, 100u);
    };
    const auto only_key = [](const galaxy::input::NativeSettingsPadStep& s, std::uint8_t key) {
        return s.key_count == 1u && s.keys[0] == key;
    };
    HomeMenuModel menu;
    menu.open();
    const auto pad_close = step(pad, galaxy::input::settings_pad::kB);
    check(only_key(pad_close, galaxy::input::settings_pad::kKeyClose), "pad B emits VK_ESCAPE for host menus");
    menu.key(HomeAction::Back, false);
    check(menu.poll() == 0 && !menu.visible.load(), "HOME menu root treats Escape/Back as return to game");
}
}  // namespace

int main() {
    try {
        steam_visibility();
        prune_empty_steam_subheading();
        list_scrollbar();
        right_stick_scroll();
        settings_list_whole_row_count_matches_menu();
        settings_menu_wheel_layout_height_matches_read_pointer();
        pad_scroll_viewport_indices_near_top();
        pad_scroll_keeps_selection_in_view();
        pad_scroll_fractional_view_bounds();
        pad_scroll_selection_tracks_layout_scroll_not_scroll_target();
        pad_scroll_max_first_tracks_visible_rows();
        home_menu_escape_back_closes();
    } catch (const std::exception& ex) {
        std::cerr << "controls_settings_layout_tests FAILED: " << ex.what() << '\n';
        return 1;
    }
    std::cout << "controls_settings_layout_tests: every case holds\n";
    return 0;
}