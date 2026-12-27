#include "galaxy/main_menu.h"
#include "galaxy/pointer_control.h"
#include "galaxy/render/cursor_visibility.h"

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
using galaxy::main_menu::kInputModeAuto;
using galaxy::main_menu::kInputModeController;
using galaxy::main_menu::kInputModeKeyboardMouse;
using galaxy::main_menu::menu_navigation_controller_led;
using galaxy::main_menu::title_prefers_keyboard_prompt;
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

void test_title_input_mode_switching() {
    expect(!menu_navigation_controller_led(kInputModeKeyboardMouse, true), "keyboard mode ignores host pad lead");
    expect(menu_navigation_controller_led(kInputModeController, false), "controller mode always pad");
    expect(title_prefers_keyboard_prompt(kInputModeKeyboardMouse, true), "keyboard mode wants space prompt");
    expect(title_prefers_keyboard_prompt(kInputModeAuto, false), "auto after keyboard uses space");
    expect(!title_prefers_keyboard_prompt(kInputModeAuto, true), "auto after pad uses shoulders");

    const std::uint32_t shoulders = kTitleChordL1 | kTitleChordR1;
    expect(title_start_pressed(kTitleChordSpace, 0, title_prefers_keyboard_prompt(kInputModeAuto, false)),
           "auto keyboard: space starts after switch");
    expect(!title_start_pressed(shoulders, 0, title_prefers_keyboard_prompt(kInputModeAuto, false)),
           "auto keyboard: shoulders do not start");
    expect(title_start_pressed(shoulders, 0, title_prefers_keyboard_prompt(kInputModeAuto, true)),
           "auto pad: shoulders start");
    expect(!title_start_pressed(kTitleChordSpace, 0, title_prefers_keyboard_prompt(kInputModeAuto, true)),
           "auto pad: space alone does not start");
    expect(title_start_pressed(kTitleChordSpace, shoulders, title_prefers_keyboard_prompt(kInputModeAuto, false)),
           "switching auto to keyboard: space edge after shoulders held");
}

void test_report_issue_url() {
    expect(std::strstr(galaxy::main_menu::kReportIssueUrl, "TheAbsentTourist/Nebula-Modernized/issues/new") != nullptr,
           "report issue URL");
}

void test_star_pointer_mode_for_mouse_menu() {
    using galaxy::input::PointerSource;
    using galaxy::input::kStarPointerModeTitle;
    using galaxy::main_menu::kStarPointerMode;
    using galaxy::render::os_arrow_cursor_for_host_menu_input;

    expect(kStarPointerMode == galaxy::input::kStarPointerModeFileSelect,
           "main menu uses file-select pointer mode, not title");
    expect(galaxy::input::menu_star_pointer_file_select(kStarPointerMode),
           "main menu mode enables stick pointer like file select");
    expect(!galaxy::input::star_pointer_mode_suppresses_drawn_pointer(kStarPointerMode),
           "main menu draws the in-game pointer for mouse hit-testing");
    expect(galaxy::input::star_pointer_mode_suppresses_drawn_pointer(kStarPointerModeTitle),
           "title mode would suppress pointer (regression check)");
    expect(!os_arrow_cursor_for_host_menu_input(false, false, false, kStarPointerMode, PointerSource::Mouse),
           "file-select mode uses in-game pointer, not OS arrow, for mouse");
    expect(!os_arrow_cursor_for_host_menu_input(false, false, false, kStarPointerModeTitle, PointerSource::Stick),
           "title mode with controller-led input shows neither OS nor in-game pointer");
}

void test_menu_navigation() {
    expect(menu_neighbor(MenuButton::Play, 1) == MenuButton::Settings, "down from play");
    expect(menu_neighbor(MenuButton::Settings, 1) == MenuButton::Quit, "down from settings");
    expect(menu_neighbor(MenuButton::Quit, 1) == MenuButton::GitHub, "down to github");
    expect(menu_neighbor(MenuButton::GitHub, -1) == MenuButton::Quit, "up from github");
    expect(menu_neighbor(MenuButton::Play, -1) == MenuButton::Play, "up from play stays");
    expect(galaxy::main_menu::menu_neighbor(MenuButton::Play, 1, 0) == MenuButton::GitHub, "right from play to github");
    expect(galaxy::main_menu::menu_neighbor(MenuButton::Settings, 1, 0) == MenuButton::GitHub, "right from settings to github");
    expect(galaxy::main_menu::menu_neighbor(MenuButton::Quit, 1, 0) == MenuButton::GitHub, "right from quit to github");
    expect(galaxy::main_menu::menu_neighbor(MenuButton::GitHub, -1, 0) == MenuButton::Quit, "left from github to quit");
    expect(galaxy::main_menu::menu_neighbor(MenuButton::Play, -1, 0) == MenuButton::Play, "left from play stays");
    expect(galaxy::main_menu::menu_neighbor(MenuButton::GitHub, 1, 0) == MenuButton::GitHub, "right from github stays");
}

void test_vertical_layout_common() {
    constexpr float kNominalPillHeight = 42.0f;
    // Measured PicLogo / PicLogoGalaxy art span on 16:9 (~504 px at 1440p → ~160 layout lines).
    constexpr float kNominalLogoArtHeight = 160.0f;
    constexpr float kNominalCopyrightHeight = 18.0f;
    constexpr float kScreenHalf = galaxy::main_menu::kAuthoredScreenLines * 0.5f;
    const float stack_gap = galaxy::main_menu::stack_gap_for_pill(kNominalPillHeight);

    auto assert_layout = [&](const galaxy::main_menu::VerticalLayout& layout, float screen_half, const char* label) {
        (void)label;
        expect(layout.logo_bottom_y > layout.play_top_y + galaxy::main_menu::kLogoGapAbovePlay - 1e-3f,
               "logo bottom clears play top");
        expect(layout.logo_top_y <= screen_half - galaxy::main_menu::kLogoTopMargin + 1e-3f,
               "logo top within top margin");
        expect(layout.quit_bottom_y >= layout.copyright_top_y + galaxy::main_menu::kQuitGapAboveCopyright - 1e-3f,
               "quit sits above copyright");
        expect(layout.copyright_bottom_y >= -screen_half + galaxy::main_menu::kCopyrightBottomMargin - 1e-3f,
               "copyright stays above the bottom margin");
        expect(layout.copyright_top_y < layout.quit_bottom_y, "copyright is below quit");
        expect(layout.play_center_y < 10.0f + 1e-3f, "play lowered from the old fixed y=10 slot");
        expect(layout.logo_scale >= galaxy::main_menu::kLogoPreferredScale - 1e-4f,
               "16:9 upper band allows the preferred logo scale");
        const float upper_bottom = layout.play_top_y + galaxy::main_menu::kLogoGapAbovePlay;
        const float upper_top = screen_half - galaxy::main_menu::kLogoTopMargin;
        const float upper_mid = (upper_top + upper_bottom) * 0.5f;
        expect(std::fabs(layout.logo_center_y - upper_mid) < 1e-3f, "logo is centred in the upper band");
        const float visible_height = layout.logo_top_y - layout.logo_bottom_y;
        const float available = upper_top - upper_bottom;
        expect(visible_height > 140.0f, "visible logo is not shrunk to a tiny band");
        const bool at_preferred_scale = layout.logo_scale >= galaxy::main_menu::kLogoPreferredScale - 1e-4f;
        expect(visible_height >= available * 0.75f - 1e-3f || at_preferred_scale,
               "visible logo fills the band or runs at the preferred scale cap");
    };

    galaxy::main_menu::VerticalLayoutInput input16{};
    input16.screen_half_height = kScreenHalf;
    input16.pill_height = kNominalPillHeight;
    input16.stack_gap = stack_gap;
    input16.logo_art_height = kNominalLogoArtHeight;
    input16.copyright_height = kNominalCopyrightHeight;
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
    expect(layout43.copyright_bottom_y < layout16.copyright_bottom_y, "4:3 copyright sits nearer the taller bottom edge");
}

void test_vertical_layout_without_logo_does_not_push_stack_past_copyright() {
    constexpr float kNominalPillHeight = 42.0f;
    constexpr float kScreenHalf = galaxy::main_menu::kAuthoredScreenLines * 0.5f;
    const float stack_gap = galaxy::main_menu::stack_gap_for_pill(kNominalPillHeight);

    galaxy::main_menu::VerticalLayoutInput input{};
    input.screen_half_height = kScreenHalf;
    input.pill_height = kNominalPillHeight;
    input.stack_gap = stack_gap;
    input.logo_art_height = 0.0f;
    input.copyright_height = 18.0f;

    const galaxy::main_menu::VerticalLayout layout = galaxy::main_menu::compute_vertical_layout(input);
    const float quit_bottom = layout.quit_center_y - kNominalPillHeight * 0.5f;
    expect(quit_bottom >= layout.copyright_top_y + galaxy::main_menu::kQuitGapAboveCopyright - 1e-3f,
           "zero measured logo height still respects the copyright band");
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

void test_logo_and_copyright_pane_math() {
    constexpr float kLogoCenter = 110.0f;
    constexpr float kArtCenterOffset = -24.0f;
    constexpr float kLogoScale = galaxy::main_menu::kLogoPreferredScale;
    const float logo_translate =
        galaxy::main_menu::logo_pane_translate_y(kLogoCenter, kArtCenterOffset, kLogoScale);
    expect(std::fabs((logo_translate + kArtCenterOffset * kLogoScale) - kLogoCenter) < 1e-4f,
           "logo pane translate centres measured art");

    constexpr float kCopyrightCenter = -203.0f;
    constexpr float kAuthoredScale = 1.0f;
    const float local_scale = galaxy::main_menu::copyright_pane_local_scale(kAuthoredScale, kLogoScale);
    expect(std::fabs(local_scale * kLogoScale - kAuthoredScale) < 1e-4f, "copyright keeps authored screen scale");
    const float local_y = galaxy::main_menu::copyright_pane_local_y(kCopyrightCenter, logo_translate, kLogoScale);
    expect(std::fabs((logo_translate + local_y * kLogoScale) - kCopyrightCenter) < 1e-4f,
           "copyright lands at the bottom-band centre");
    const float local_x = galaxy::main_menu::copyright_pane_local_x(0.0f, kLogoScale);
    expect(std::fabs(local_x) < 1e-4f, "copyright stays horizontally centred");
}

void test_inflated_logo_span_shrinks_scale() {
    constexpr float kNominalPillHeight = 42.0f;
    constexpr float kScreenHalf = galaxy::main_menu::kAuthoredScreenLines * 0.5f;
    constexpr float kNominalLogoArtHeight = 160.0f;
    const float stack_gap = galaxy::main_menu::stack_gap_for_pill(kNominalPillHeight);

    galaxy::main_menu::VerticalLayoutInput art_only{};
    art_only.screen_half_height = kScreenHalf;
    art_only.pill_height = kNominalPillHeight;
    art_only.stack_gap = stack_gap;
    art_only.logo_art_height = kNominalLogoArtHeight;
    art_only.copyright_height = 18.0f;

    galaxy::main_menu::VerticalLayoutInput inflated = art_only;
    inflated.logo_art_height = 310.0f;

    const galaxy::main_menu::VerticalLayout layout_art = galaxy::main_menu::compute_vertical_layout(art_only);
    const galaxy::main_menu::VerticalLayout layout_inflated = galaxy::main_menu::compute_vertical_layout(inflated);
    expect(layout_art.logo_scale > layout_inflated.logo_scale + 0.1f,
           "inflated measured quad height shrinks visible logo scale");
    expect(layout_art.logo_scale >= galaxy::main_menu::kLogoPreferredScale - 1e-4f,
           "letter-only quad height keeps the preferred scale");
}

void test_logo_art_height_clamps_to_preferred_scale() {
    constexpr float kNominalPillHeight = 42.0f;
    constexpr float kScreenHalf = galaxy::main_menu::kAuthoredScreenLines * 0.5f;
    constexpr float kMeasuredArtHeight = 160.0f;
    const float stack_gap = galaxy::main_menu::stack_gap_for_pill(kNominalPillHeight);

    galaxy::main_menu::VerticalLayoutInput input{};
    input.screen_half_height = kScreenHalf;
    input.pill_height = kNominalPillHeight;
    input.stack_gap = stack_gap;
    input.logo_art_height = kMeasuredArtHeight;
    input.copyright_height = 18.0f;

    const galaxy::main_menu::VerticalLayout layout = galaxy::main_menu::compute_vertical_layout(input);
    const float upper_bottom = layout.play_top_y + galaxy::main_menu::kLogoGapAbovePlay;
    const float upper_top = kScreenHalf - galaxy::main_menu::kLogoTopMargin;
    const float available = upper_top - upper_bottom;

    expect(layout.logo_scale <= galaxy::main_menu::kLogoPreferredScale + 1e-4f,
           "logo scale never exceeds the preferred cap");
    expect(layout.logo_scale >= galaxy::main_menu::kLogoPreferredScale - 1e-4f,
           "16:9 upper band allows the preferred logo scale at measured art height");
    expect(std::fabs(layout.logo_top_y - layout.logo_bottom_y - kMeasuredArtHeight * layout.logo_scale) < 1e-3f,
           "layout band tracks measured art height");
    expect(layout.logo_top_y <= upper_top + 1e-3f, "logo top respects the top margin");
    expect(layout.logo_bottom_y + 1e-3f >= layout.play_top_y + galaxy::main_menu::kLogoGapAbovePlay,
           "logo bottom respects the gap above play");
    expect(kMeasuredArtHeight * layout.logo_scale <= available + 1e-3f,
           "scaled art height fits the upper band");
}

void test_return_from_file_select_keeps_logo_metrics() {
    constexpr float kInitialHeight = 160.0f;
    constexpr float kInitialCenter = -12.0f;
    const float kept_height = galaxy::main_menu::retained_measure(kInitialHeight, 0.0f, false);
    const float kept_center = galaxy::main_menu::retained_measure(kInitialCenter, 0.0f, false);
    expect(kept_height == kInitialHeight, "failed remeasure keeps the last logo art height");
    expect(kept_center == kInitialCenter, "failed remeasure keeps the last logo art centre");
    const float updated = galaxy::main_menu::retained_measure(kInitialHeight, 158.0f, true);
    expect(updated == 158.0f, "successful remeasure replaces the stored logo art height");

    constexpr float kNominalPillHeight = 42.0f;
    constexpr float kScreenHalf = galaxy::main_menu::kAuthoredScreenLines * 0.5f;
    galaxy::main_menu::VerticalLayoutInput initial{};
    initial.screen_half_height = kScreenHalf;
    initial.pill_height = kNominalPillHeight;
    initial.stack_gap = galaxy::main_menu::stack_gap_for_pill(kNominalPillHeight);
    initial.logo_art_height = kInitialHeight;
    initial.copyright_height = 18.0f;
    galaxy::main_menu::VerticalLayoutInput returned = initial;
    returned.logo_art_height = kept_height;
    const galaxy::main_menu::VerticalLayout first = galaxy::main_menu::compute_vertical_layout(initial);
    const galaxy::main_menu::VerticalLayout again = galaxy::main_menu::compute_vertical_layout(returned);
    expect(again.logo_scale == first.logo_scale, "return layout keeps the initial logo scale");
    expect(again.logo_center_y == first.logo_center_y, "return layout keeps the initial logo centre");
    expect(again.play_center_y == first.play_center_y, "return layout keeps the initial Play slot");
    expect(again.settings_center_y == first.settings_center_y, "return layout keeps the initial Settings slot");
    expect(again.quit_center_y == first.quit_center_y, "return layout keeps the initial Quit slot");
    expect(again.copyright_center_y == first.copyright_center_y, "return layout keeps the copyright band");

    galaxy::main_menu::VerticalLayoutInput wiped = initial;
    wiped.logo_art_height = 0.0f;
    wiped.copyright_height = 0.0f;
    const galaxy::main_menu::VerticalLayout lost = galaxy::main_menu::compute_vertical_layout(wiped);
    expect(lost.logo_scale == galaxy::main_menu::kLogoPreferredScale,
           "cleared logo metrics leave the title-scale logo the return path used to show");
    expect(lost.copyright_center_y != first.copyright_center_y,
           "cleared copyright metrics leave the title copyright band");
}

void assert_github_inside(const galaxy::main_menu::GitHubPlacement& github, float screen_width, float screen_height,
                          const char* label) {
    (void)label;
    const float half_w = screen_width * 0.5f;
    const float half_h = screen_height * 0.5f;
    expect(github.highlight_left >= -half_w - 1e-3f, "github highlight stays inside the left edge");
    expect(github.highlight_right <= half_w + 1e-3f, "github highlight stays inside the right edge");
    expect(github.highlight_bottom >= -half_h - 1e-3f, "github highlight stays inside the bottom edge");
    expect(github.highlight_top <= half_h + 1e-3f, "github highlight stays inside the top edge");
    expect(github.highlight_right <= half_w - galaxy::main_menu::kGitHubCornerMargin + 1e-3f,
           "github highlight keeps the corner margin on the right");
    expect(github.highlight_bottom >= -half_h + galaxy::main_menu::kGitHubCornerMargin - 1e-3f,
           "github highlight keeps the corner margin on the bottom");
    expect(std::fabs((github.rest_left + github.rest_right) * 0.5f - github.center_x) < 1e-4f,
           "github rest bounds are centred on the circle");
    expect(std::fabs((github.highlight_left + github.highlight_right) * 0.5f - github.center_x) < 1e-4f,
           "github highlight scales around the circle centre");
    const float rest_w = github.rest_right - github.rest_left;
    const float highlight_w = github.highlight_right - github.highlight_left;
    expect(std::fabs(highlight_w - rest_w * galaxy::main_menu::kGitHubHighlightScale) < 1e-3f,
           "github highlight is 1.1 times the rest diameter");
}

galaxy::main_menu::ScreenLayoutInput nominal_screen_input(float aspect) {
    galaxy::main_menu::ScreenLayoutInput input{};
    input.screen_width = galaxy::main_menu::canvas_width_for_aspect(aspect);
    input.screen_height = galaxy::main_menu::canvas_height_for_aspect(aspect);
    input.vertical.screen_half_height = input.screen_height * 0.5f;
    input.vertical.pill_height = galaxy::main_menu::kPillHeight;
    input.vertical.stack_gap = galaxy::main_menu::stack_gap_for_pill(input.vertical.pill_height);
    input.vertical.logo_art_height = 160.0f;
    input.vertical.copyright_height = 18.0f;
    input.pill_width = 220.0f;
    input.github_diameter = galaxy::main_menu::kPillHeight;
    return input;
}

void test_screen_layout_pills_and_logo() {
    const galaxy::main_menu::ScreenLayout layout =
        galaxy::main_menu::compute_screen_layout(nominal_screen_input(16.0f / 9.0f));
    expect(layout.play.center_x == 0.0f && layout.settings.center_x == 0.0f && layout.quit.center_x == 0.0f,
           "stack pills stay centred");
    expect(layout.settings.center_y == layout.vertical.settings_center_y, "settings rect tracks the vertical slot");
    expect(layout.quit.center_y == layout.vertical.quit_center_y, "quit rect tracks the vertical slot");
    expect(layout.play.center_y > layout.settings.center_y && layout.settings.center_y > layout.quit.center_y,
           "play sits above settings above quit");
    expect(layout.vertical.logo_bottom_y > layout.play.center_y + layout.pill_height * 0.5f, "logo stays above play");
    expect(layout.vertical.copyright_top_y < layout.quit.center_y - layout.pill_height * 0.5f, "copyright stays below quit");

    galaxy::main_menu::MenuButton hit = galaxy::main_menu::MenuButton::Play;
    expect(galaxy::main_menu::hit_menu_button(layout, 0.0f, layout.play.center_y, &hit) && hit == galaxy::main_menu::MenuButton::Play,
           "pointer on play hits play");
    expect(galaxy::main_menu::hit_menu_button(layout, layout.github.center_x, layout.github.center_y, &hit) &&
               hit == galaxy::main_menu::MenuButton::GitHub,
           "pointer on the github circle hits github");
    expect(!galaxy::main_menu::hit_menu_button(layout, 0.0f, layout.vertical.logo_center_y, &hit), "logo is not a button");
}

void test_github_corner_on_display_shapes() {
    const float aspects[] = {16.0f / 9.0f, 4.0f / 3.0f, 21.0f / 9.0f};
    const char* labels[] = {"16:9", "4:3", "21:9"};
    for (int i = 0; i < 3; ++i) {
        const galaxy::main_menu::ScreenLayout layout = galaxy::main_menu::compute_screen_layout(nominal_screen_input(aspects[i]));
        assert_github_inside(layout.github, nominal_screen_input(aspects[i]).screen_width,
                             nominal_screen_input(aspects[i]).screen_height, labels[i]);
        expect(layout.github.center_x > 0.0f, "github stays on the right half");
        expect(layout.github.center_y < 0.0f, "github stays in the lower half");
    }

    const galaxy::main_menu::ScreenLayout wide = galaxy::main_menu::compute_screen_layout(nominal_screen_input(21.0f / 9.0f));
    const galaxy::main_menu::ScreenLayout narrow = galaxy::main_menu::compute_screen_layout(nominal_screen_input(16.0f / 9.0f));
    expect(wide.github.center_x > narrow.github.center_x, "ultrawide github follows the wider right edge");
    const galaxy::main_menu::ScreenLayout four_three = galaxy::main_menu::compute_screen_layout(nominal_screen_input(4.0f / 3.0f));
    expect(four_three.github.center_y < narrow.github.center_y, "4:3 github follows the taller bottom edge");
}

void test_screen_layout_idempotent_appear_cycles() {
    const galaxy::main_menu::ScreenLayoutInput input = nominal_screen_input(16.0f / 9.0f);
    const galaxy::main_menu::ScreenLayout first = galaxy::main_menu::compute_screen_layout(input);
    galaxy::main_menu::ScreenLayout previous = first;
    for (int cycle = 0; cycle < 8; ++cycle) {
        const galaxy::main_menu::ScreenLayout again = galaxy::main_menu::compute_screen_layout(input);
        expect(galaxy::main_menu::screen_layout_equal(first, again), "repeated appear keeps the same screen layout");
        expect(galaxy::main_menu::screen_layout_equal(previous, again), "return from file select does not drift");
        previous = again;
    }

    galaxy::main_menu::ScreenLayoutInput returned = input;
    returned.vertical.logo_art_height = galaxy::main_menu::retained_measure(input.vertical.logo_art_height, 0.0f, false);
    const galaxy::main_menu::ScreenLayout after_return = galaxy::main_menu::compute_screen_layout(returned);
    expect(galaxy::main_menu::screen_layout_equal(first, after_return), "failed logo remeasure keeps the appear layout");
}

void test_pill_height_ignores_appear_scale() {
    const float authored = galaxy::main_menu::pill_height_from_authored(40.0f, 1.0f, 1.0f);
    const float stacked = galaxy::main_menu::pill_height_from_authored(40.0f, 1.0f, 0.8f);
    expect(authored == 40.0f, "authored pill height");
    expect(stacked == 32.0f, "stack scale still sizes the pill");
}

void test_menu_entrance_fades() {
    expect(galaxy::main_menu::press_start_end_sha_alpha_at_frame(0.0f) == 1.0f, "press start end begins opaque");
    expect(galaxy::main_menu::press_start_end_sha_alpha_at_frame(static_cast<float>(galaxy::main_menu::kPressStartEndFrameCount)) == 0.0f,
           "press start end finishes transparent");
    expect(galaxy::main_menu::title_logo_glow_entrance_alpha(0.0f) == 0.0f, "logo glow entrance starts invisible");
    expect(galaxy::main_menu::title_logo_glow_entrance_alpha(1.0f) == 1.0f, "logo glow entrance ends full");
    expect(galaxy::main_menu::menu_button_fade_alpha(0) == 0.0f, "buttons start transparent");
    expect(galaxy::main_menu::menu_button_fade_alpha(galaxy::main_menu::kMenuButtonFadeFrames) == 1.0f, "buttons finish opaque");
    expect(galaxy::main_menu::menu_uniform_fade_alpha(galaxy::main_menu::kMenuUniformFadeFrames) == 1.0f, "uniform fade finishes opaque");

    const galaxy::main_menu::EntranceVisuals first =
        galaxy::main_menu::menu_entrance_visuals(galaxy::main_menu::MenuEntrance::FirstFromTitle, 0);
    expect(first.active && first.button_alpha == 0.0f && first.logo_glow_alpha == 0.0f && first.logo_layout_alpha == 0.0f,
           "first title entry starts with hidden logo and faded buttons");

    const galaxy::main_menu::EntranceVisuals first_buttons_fading = galaxy::main_menu::menu_entrance_visuals(
        galaxy::main_menu::MenuEntrance::FirstFromTitle, galaxy::main_menu::kMenuButtonFadeFrames / 2);
    expect(first_buttons_fading.logo_glow_alpha == 0.0f && first_buttons_fading.logo_layout_alpha == 0.0f,
           "logo stays invisible while buttons are fading in");
    expect(first_buttons_fading.button_alpha > 0.0f && first_buttons_fading.button_alpha < 1.0f,
           "buttons are mid-fade during the logo delay");

    const galaxy::main_menu::EntranceVisuals first_late_delay = galaxy::main_menu::menu_entrance_visuals(
        galaxy::main_menu::MenuEntrance::FirstFromTitle, galaxy::main_menu::kMenuLogoEntranceDelayFrames - 1);
    expect(first_late_delay.logo_glow_alpha == 0.0f && first_late_delay.logo_layout_alpha == 0.0f,
           "logo stays invisible through the end of the delay");
    expect(first_late_delay.button_alpha == 1.0f, "buttons are already visible before the logo appears");

    const galaxy::main_menu::EntranceVisuals first_logo_start = galaxy::main_menu::menu_entrance_visuals(
        galaxy::main_menu::MenuEntrance::FirstFromTitle, galaxy::main_menu::kMenuLogoEntranceDelayFrames);
    expect(first_logo_start.logo_layout_alpha == 1.0f && first_logo_start.logo_glow_alpha == 0.0f,
           "logo layout enables at glow start without a one-frame flash");

    const galaxy::main_menu::EntranceVisuals first_done = galaxy::main_menu::menu_entrance_visuals(
        galaxy::main_menu::MenuEntrance::FirstFromTitle, galaxy::main_menu::kFirstFromTitleLogoGlowEndFrame);
    expect(!first_done.active && first_done.button_alpha == 1.0f && first_done.logo_glow_alpha == 1.0f,
           "first title entry completes after the delayed glow");

    const galaxy::main_menu::EntranceVisuals returning =
        galaxy::main_menu::menu_entrance_visuals(galaxy::main_menu::MenuEntrance::ReturnFromFileSelect, 0);
    expect(returning.active && returning.uniform_alpha == 0.0f && returning.button_alpha == 0.0f && returning.logo_glow_alpha == 0.0f,
           "file select return fades in together from frame zero");
    const galaxy::main_menu::EntranceVisuals returning_mid =
        galaxy::main_menu::menu_entrance_visuals(galaxy::main_menu::MenuEntrance::ReturnFromFileSelect, 10);
    expect(returning_mid.button_alpha == returning_mid.logo_glow_alpha && returning_mid.button_alpha == returning_mid.uniform_alpha,
           "file select return keeps logo and buttons on the same fade");
    const galaxy::main_menu::EntranceVisuals returning_done = galaxy::main_menu::menu_entrance_visuals(
        galaxy::main_menu::MenuEntrance::ReturnFromFileSelect, galaxy::main_menu::kMenuUniformFadeFrames);
    expect(!returning_done.active && returning_done.uniform_alpha == 1.0f, "file select return completes");
    expect(!galaxy::main_menu::menu_entrance_visuals(galaxy::main_menu::MenuEntrance::None, 0).active, "no entrance is idle");
}

void test_menu_focus_restore() {
    expect(galaxy::main_menu::menu_focus_after_appear(true, galaxy::main_menu::MenuButton::Settings) == galaxy::main_menu::MenuButton::Play,
           "appear resets focus to play when asked");
    expect(galaxy::main_menu::menu_focus_after_appear(false, galaxy::main_menu::MenuButton::Settings) ==
               galaxy::main_menu::MenuButton::Settings,
           "appear keeps settings focus when returning from settings");
    expect(galaxy::main_menu::menu_focus_after_appear(false, galaxy::main_menu::MenuButton::Quit) == galaxy::main_menu::MenuButton::Quit,
           "appear keeps quit focus after quit modal");
}

void test_logo_1440p_pixel_margins() {
    // Map layout lines to 2560×1440 pixels (456 lines tall, +Y up from centre).
    // Measured menu pills are taller than the layout-file midpoint used in other tests.
    constexpr float kNominalPillHeight = 60.0f;
    constexpr float kScreenHalf = galaxy::main_menu::kAuthoredScreenLines * 0.5f;
    constexpr float kMeasuredArtHeight = 160.0f;
    constexpr float kPixelsPerLine = 1440.0f / galaxy::main_menu::kAuthoredScreenLines;
    const float stack_gap = galaxy::main_menu::stack_gap_for_pill(kNominalPillHeight);

    galaxy::main_menu::VerticalLayoutInput input{};
    input.screen_half_height = kScreenHalf;
    input.pill_height = kNominalPillHeight;
    input.stack_gap = stack_gap;
    input.logo_art_height = kMeasuredArtHeight;
    input.copyright_height = 18.0f;

    const galaxy::main_menu::VerticalLayout layout = galaxy::main_menu::compute_vertical_layout(input);

    const auto canvas_y_to_screen_px = [&](float canvas_y) {
        return (kScreenHalf - canvas_y) * kPixelsPerLine;
    };

    const float play_top_px = canvas_y_to_screen_px(layout.play_top_y);
    const float logo_top_px = canvas_y_to_screen_px(layout.logo_top_y);
    const float logo_bottom_px = canvas_y_to_screen_px(layout.logo_bottom_y);
    const float logo_width_px =
        kMeasuredArtHeight * layout.logo_scale * (596.0f / 350.0f) * kPixelsPerLine;

    expect(layout.logo_scale >= 0.95f - 1e-4f && layout.logo_scale <= 1.05f + 1e-4f,
           "effective logo scale is ~1.00× on 16:9");
    expect(logo_top_px >= 40.0f && logo_top_px <= 60.0f, "logo top has breathing room below the screen edge");
    expect(play_top_px - logo_bottom_px >= 40.0f && play_top_px - logo_bottom_px <= 60.0f,
           "logo bottom has breathing room above play");
    expect(logo_bottom_px - logo_top_px >= 495.0f && logo_bottom_px - logo_top_px <= 525.0f,
           "logo renders about 500–520 px tall");
    expect(logo_width_px >= 820.0f && logo_width_px <= 920.0f,
           "logo renders about 850–900 px wide");
}

}  // namespace

int main() {
    try {
        test_play_label();
        test_title_start();
        test_title_input_mode_switching();
        test_menu_navigation();
        test_vertical_layout_common();
        test_vertical_layout_without_logo_does_not_push_stack_past_copyright();
        test_vertical_layout_logo_lowers_stack();
        test_logo_and_copyright_pane_math();
        test_inflated_logo_span_shrinks_scale();
        test_logo_art_height_clamps_to_preferred_scale();
        test_logo_1440p_pixel_margins();
        test_return_from_file_select_keeps_logo_metrics();
        test_screen_layout_pills_and_logo();
        test_github_corner_on_display_shapes();
        test_screen_layout_idempotent_appear_cycles();
        test_pill_height_ignores_appear_scale();
        test_menu_entrance_fades();
        test_menu_focus_restore();
        test_report_issue_url();
        test_star_pointer_mode_for_mouse_menu();
        std::cout << "main_menu_tests ok\n";
        return 0;
    } catch (const std::exception& exception) {
        std::cerr << "main_menu_tests failed: " << exception.what() << '\n';
        return 1;
    }
}