#include "galaxy/main_menu.h"

#include <cmath>
#include <cstring>
#include <iostream>
#include <stdexcept>

namespace {
using galaxy::main_menu::MenuButton;
using galaxy::main_menu::PlayLabel;
using galaxy::main_menu::kTitleChordL1;
using galaxy::main_menu::kTitleChordR1;
using galaxy::main_menu::kTitleChordSpace;
using galaxy::main_menu::menu_neighbor;
using galaxy::main_menu::play_label;
using galaxy::main_menu::title_start_held;
using galaxy::main_menu::title_start_pressed;

void expect(const bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void test_play_label() {
    expect(play_label(false) == PlayLabel::NewGame, "no saves -> New Game");
    expect(play_label(true) == PlayLabel::Play, "any save -> Play");
}

void test_title_start() {
    expect(title_start_held(kTitleChordSpace, true), "keyboard: space held");
    expect(!title_start_held(kTitleChordL1 | kTitleChordR1, true), "keyboard ignores shoulders");
    expect(title_start_held(kTitleChordL1 | kTitleChordR1, false), "pad: L1 and R1");
    expect(!title_start_held(kTitleChordL1, false), "pad: L1 alone");
    expect(title_start_pressed(kTitleChordSpace, 0, true), "space edge");
    expect(!title_start_pressed(kTitleChordSpace, kTitleChordSpace, true), "space hold");
    expect(title_start_pressed(kTitleChordL1 | kTitleChordR1, 0, false), "shoulders edge");
}

void test_report_issue_url() {
    expect(std::strstr(galaxy::main_menu::kReportIssueUrl, "TheAbsentTourist/Nebula-Modernized/issues/new") != nullptr,
           "report issue URL");
}

void test_menu_navigation() {
    expect(menu_neighbor(MenuButton::Play, 1) == MenuButton::Settings, "down from play");
    expect(menu_neighbor(MenuButton::Settings, 1) == MenuButton::Quit, "down from settings");
    expect(menu_neighbor(MenuButton::Quit, 1) == MenuButton::GitHub, "down to github");
    expect(menu_neighbor(MenuButton::GitHub, -1) == MenuButton::Quit, "up from github");
    expect(menu_neighbor(MenuButton::Play, -1) == MenuButton::Play, "up from play stays");
}

void test_vertical_layout_common() {
    constexpr float kNominalPillHeight = 42.0f;
    constexpr float kNominalLogoArtHeight = 198.0f;
    constexpr float kScreenHalf = galaxy::main_menu::kAuthoredScreenLines * 0.5f;
    const float stack_gap = galaxy::main_menu::stack_gap_for_pill(kNominalPillHeight);

    auto assert_layout = [&](const galaxy::main_menu::VerticalLayout& layout, float screen_half, const char* label) {
        (void)label;
        expect(layout.logo_bottom_y > layout.play_top_y + galaxy::main_menu::kLogoGapAbovePlay - 1e-3f,
               "logo bottom clears play top");
        expect(layout.logo_top_y <= screen_half - galaxy::main_menu::kLogoTopMargin + 1e-3f,
               "logo top within top margin");
        expect(layout.quit_bottom_y >= -screen_half + galaxy::main_menu::kQuitBottomMargin - 1e-3f,
               "quit bottom within screen");
        expect(layout.play_center_y < 10.0f + 1e-3f, "play lowered from the old fixed y=10 slot");
    };

    galaxy::main_menu::VerticalLayoutInput input16{};
    input16.screen_half_height = kScreenHalf;
    input16.pill_height = kNominalPillHeight;
    input16.stack_gap = stack_gap;
    input16.logo_art_height = kNominalLogoArtHeight;
    const galaxy::main_menu::VerticalLayout layout16 = galaxy::main_menu::compute_vertical_layout(input16);
    assert_layout(layout16, kScreenHalf, "16:9");

    // 4:3: taller layout canvas (vertical_fit > 1) keeps the same gaps with more vertical room.
    constexpr float kFourThreeVerticalFit = 16.0f / 9.0f / (4.0f / 3.0f);
    galaxy::main_menu::VerticalLayoutInput input43 = input16;
    input43.screen_half_height = kScreenHalf * kFourThreeVerticalFit;
    const galaxy::main_menu::VerticalLayout layout43 = galaxy::main_menu::compute_vertical_layout(input43);
    assert_layout(layout43, input43.screen_half_height, "4:3");
    expect(layout43.logo_scale >= layout16.logo_scale - 1e-4f, "4:3 allows equal or larger logo scale");
    expect(std::fabs(layout43.play_center_y - layout16.play_center_y) < 1e-3f,
           "4:3 uses the same stack anchor; extra height goes to the logo");
}

void test_vertical_layout_logo_lowers_stack() {
    constexpr float kNominalPillHeight = 42.0f;
    constexpr float kScreenHalf = galaxy::main_menu::kAuthoredScreenLines * 0.5f;
    const float stack_gap = galaxy::main_menu::stack_gap_for_pill(kNominalPillHeight);

    galaxy::main_menu::VerticalLayoutInput without_logo{};
    without_logo.screen_half_height = kScreenHalf;
    without_logo.pill_height = kNominalPillHeight;
    without_logo.stack_gap = stack_gap;
    without_logo.logo_art_height = 0.0f;

    galaxy::main_menu::VerticalLayoutInput with_logo = without_logo;
    with_logo.logo_art_height = 220.0f;

    const galaxy::main_menu::VerticalLayout layout_plain =
        galaxy::main_menu::compute_vertical_layout(without_logo);
    const galaxy::main_menu::VerticalLayout layout_with_logo =
        galaxy::main_menu::compute_vertical_layout(with_logo);

    expect(layout_with_logo.play_center_y <= layout_plain.play_center_y + 1e-3f,
           "measured logo height lowers the pill stack when needed");
    expect(layout_with_logo.logo_scale > 0.0f, "logo scale is positive when art height is set");
    expect(layout_with_logo.settings_center_y == layout_with_logo.play_center_y - stack_gap,
           "settings tracks play with uniform stack gap");
    expect(layout_with_logo.quit_center_y == layout_with_logo.play_center_y - 2.0f * stack_gap,
           "quit tracks play with uniform stack gap");
}

}  // namespace

int main() {
    try {
        test_play_label();
        test_title_start();
        test_menu_navigation();
        test_vertical_layout_common();
        test_vertical_layout_logo_lowers_stack();
        test_report_issue_url();
        std::cout << "main_menu_tests ok\n";
        return 0;
    } catch (const std::exception& exception) {
        std::cerr << "main_menu_tests failed: " << exception.what() << '\n';
        return 1;
    }
}