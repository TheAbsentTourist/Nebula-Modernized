// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "galaxy/pointer_control.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace galaxy::main_menu {

// NebulaMainMenu uses file-select star pointer mode: title mode hides and invalidates 1P pointer hit-testing.
inline constexpr std::int32_t kStarPointerMode = galaxy::input::kStarPointerModeFileSelect;

inline constexpr char kReportIssueUrl[] =
    "https://github.com/TheAbsentTourist/Nebula-Modernized/issues/new";

enum class PlayLabel {
    Play,
    NewGame,
};

enum class MenuButton : std::uint8_t {
    Play = 0,
    Settings = 1,
    Quit = 2,
    GitHub = 3,
};

inline constexpr std::uint8_t kMenuButtonCount = 4u;

// Host title-start chord bits (NEBULA_TITLE_START_*).
inline constexpr std::uint32_t kTitleChordSpace = 1u << 0;
inline constexpr std::uint32_t kTitleChordL1 = 1u << 1;
inline constexpr std::uint32_t kTitleChordR1 = 1u << 2;

// Nebula layout canvas (NEBULA_AUTHORED_LINES): 456 lines tall; +Y is up from centre.
inline constexpr float kAuthoredScreenLines = 456.0f;
inline constexpr float kLogoGapAbovePlay = 15.0f;
inline constexpr float kLogoTopMargin = 15.0f;
// PicLogo / PicLogoGalaxy bounds (PicLogoShine excluded) match ink; measured art height is used as-is.
inline constexpr float kLogoPreferredScale = 1.0f;
inline constexpr float kStackPillGap = 8.0f;
inline constexpr float kQuitBottomMargin = 22.0f;
inline constexpr float kCopyrightBottomMargin = 16.0f;
inline constexpr float kQuitGapAboveCopyright = 14.0f;
// Menu pill stack sits below the canvas origin so the logo keeps the upper band and
// © Nintendo keeps a clear strip under Quit.
inline constexpr float kStackCenterYOffset = -64.0f;

[[nodiscard]] inline PlayLabel play_label(bool any_save_created) noexcept {
    return any_save_created ? PlayLabel::Play : PlayLabel::NewGame;
}

[[nodiscard]] inline bool title_start_held(std::uint32_t chord, bool prefer_keyboard) noexcept {
    if (prefer_keyboard) {
        return (chord & kTitleChordSpace) != 0u;
    }
    return (chord & kTitleChordL1) != 0u && (chord & kTitleChordR1) != 0u;
}

[[nodiscard]] inline bool title_start_pressed(std::uint32_t chord, std::uint32_t previous, bool prefer_keyboard) noexcept {
    if (!title_start_held(chord, prefer_keyboard)) {
        return false;
    }
    return !title_start_held(previous, prefer_keyboard);
}

// Matches nebula_game_api.h NebulaInputMode values.
inline constexpr std::int32_t kInputModeAuto = 0;
inline constexpr std::int32_t kInputModeKeyboardMouse = 1;
inline constexpr std::int32_t kInputModeController = 2;
inline constexpr std::int32_t kInputModeWiiRemote = 3;

// Whether pad-style prompts and start chords apply (not keyboard and mouse). In Auto, `host_controller_led` is the host's
// menu_controller_led (last-used device); explicit modes ignore it.
[[nodiscard]] inline bool menu_navigation_controller_led(std::int32_t input_mode, bool host_controller_led) noexcept {
    if (input_mode == kInputModeKeyboardMouse) {
        return false;
    }
    if (input_mode == kInputModeController || input_mode == kInputModeWiiRemote) {
        return true;
    }
    return host_controller_led;
}

[[nodiscard]] inline bool title_prefers_keyboard_prompt(std::int32_t input_mode, bool host_controller_led) noexcept {
    return !menu_navigation_controller_led(input_mode, host_controller_led);
}

// Pad navigation between the four menu targets. Vertical: Play / Settings / Quit / GitHub.
// Horizontal: GitHub sits in the bottom-right corner, so Right from the stack reaches it and Left returns to Quit.
[[nodiscard]] inline MenuButton menu_neighbor(MenuButton from, int delta_x, int delta_y) noexcept {
    if (delta_x == 0 && delta_y == 0) {
        return from;
    }
    if (delta_x != 0 && delta_y == 0) {
        if (delta_x > 0) {
            return from == MenuButton::GitHub ? from : MenuButton::GitHub;
        }
        return from == MenuButton::GitHub ? MenuButton::Quit : from;
    }
    if (delta_x != 0) {
        return from;
    }
    switch (from) {
    case MenuButton::Play:
        return delta_y > 0 ? MenuButton::Settings : from;
    case MenuButton::Settings:
        return delta_y > 0 ? MenuButton::Quit : MenuButton::Play;
    case MenuButton::Quit:
        return delta_y > 0 ? MenuButton::GitHub : MenuButton::Settings;
    case MenuButton::GitHub:
        return delta_y < 0 ? MenuButton::Quit : from;
    }
    return from;
}

[[nodiscard]] inline MenuButton menu_neighbor(MenuButton from, int delta_y) noexcept {
    return menu_neighbor(from, 0, delta_y);
}

struct VerticalLayoutInput {
    float screen_half_height = kAuthoredScreenLines * 0.5f;
    float pill_height = 40.0f;
    float stack_gap = 48.0f;
    float logo_art_height = 0.0f;
    float copyright_height = 0.0f;
};

struct VerticalLayout {
    float play_center_y = 0.0f;
    float settings_center_y = 0.0f;
    float quit_center_y = 0.0f;
    float logo_center_y = 0.0f;
    float logo_scale = kLogoPreferredScale;
    float play_top_y = 0.0f;
    float logo_top_y = 0.0f;
    float logo_bottom_y = 0.0f;
    float quit_bottom_y = 0.0f;
    float copyright_center_y = 0.0f;
    float copyright_top_y = 0.0f;
    float copyright_bottom_y = 0.0f;
};

// SMGTitleLogo's origin is not the logo art's vertical centre. Shift the pane so the
// measured art centre lands on logo_center_y after logo_scale.
[[nodiscard]] inline float logo_pane_translate_y(float logo_center_y, float art_center_offset_y, float logo_scale) noexcept {
    return logo_center_y - art_center_offset_y * logo_scale;
}

// PicNintendo is a child of SMGTitleLogo: undo the parent scale/translate so the
// copyright keeps authored scale and sits at copyright_center_y in screen space.
[[nodiscard]] inline float copyright_pane_local_scale(float authored_scale, float parent_screen_scale) noexcept {
    if (parent_screen_scale == 0.0f) {
        return authored_scale;
    }
    return authored_scale / parent_screen_scale;
}

[[nodiscard]] inline float copyright_pane_local_y(float copyright_center_y, float parent_screen_y, float parent_screen_scale_y) noexcept {
    if (parent_screen_scale_y == 0.0f) {
        return copyright_center_y - parent_screen_y;
    }
    return (copyright_center_y - parent_screen_y) / parent_screen_scale_y;
}

[[nodiscard]] inline float copyright_pane_local_x(float parent_screen_x, float parent_screen_scale_x) noexcept {
    if (parent_screen_scale_x == 0.0f) {
        return -parent_screen_x;
    }
    return -parent_screen_x / parent_screen_scale_x;
}

[[nodiscard]] inline float stack_gap_for_pill(float pill_height) noexcept {
    return pill_height + kStackPillGap;
}

// Pill height from authored pane sizes. ButtonAppear/Wait may scale StartButton; that scale is
// not the stacked pill's layout height.
[[nodiscard]] inline float pill_height_from_authored(float middle_height, float picture_scale_y,
                                                     float stack_scale) noexcept {
    return middle_height * picture_scale_y * stack_scale;
}

// Keep the last successful logo measure when a later measure fails (kill/appear on return from
// file select). Zeroing metrics is what leaves the title-scale logo on that path: the first
// Main Menu visit still had init's measure, the return visit did not.
[[nodiscard]] inline float retained_measure(float previous, float measured, bool measured_ok) noexcept {
    return measured_ok && measured > 0.0f ? measured : previous;
}

inline void place_copyright_band(VerticalLayout& out, const VerticalLayoutInput& in) noexcept {
    if (in.copyright_height > 0.0f) {
        const float copyright_half = in.copyright_height * 0.5f;
        out.copyright_bottom_y = -in.screen_half_height + kCopyrightBottomMargin;
        out.copyright_center_y = out.copyright_bottom_y + copyright_half;
        out.copyright_top_y = out.copyright_center_y + copyright_half;
    } else {
        out.copyright_bottom_y = -in.screen_half_height;
        out.copyright_center_y = out.copyright_bottom_y;
        out.copyright_top_y = out.copyright_bottom_y;
    }
}

inline float quit_bottom_limit(const VerticalLayoutInput& in, const VerticalLayout& copyright) noexcept {
    if (in.copyright_height > 0.0f) {
        return copyright.copyright_top_y + kQuitGapAboveCopyright;
    }
    return -in.screen_half_height + kQuitBottomMargin;
}

[[nodiscard]] inline float logo_visible_art_height(float measured_quad_height) noexcept {
    return measured_quad_height > 0.0f ? measured_quad_height : 0.0f;
}

inline void place_logo_in_upper_band(VerticalLayout& out, const VerticalLayoutInput& in, float play_top, float max_logo_top) noexcept {
    float logo_scale = kLogoPreferredScale;
    const float upper_bottom = play_top + kLogoGapAbovePlay;
    const float available = max_logo_top - upper_bottom;
    const float visible_art_height = logo_visible_art_height(in.logo_art_height);
    if (visible_art_height > 0.0f) {
        if (available > 0.0f) {
            logo_scale = std::min(logo_scale, available / visible_art_height);
        } else {
            logo_scale = 0.1f;
        }
    }
    const float visible_half = visible_art_height * logo_scale * 0.5f;
    float logo_center = upper_bottom + visible_half;
    if (visible_art_height > 0.0f && available > 0.0f && (visible_half * 2.0f) <= available) {
        logo_center = (max_logo_top + upper_bottom) * 0.5f;
    }
    out.logo_scale = logo_scale;
    out.logo_center_y = logo_center;
    out.logo_top_y = logo_center + visible_half;
    out.logo_bottom_y = logo_center - visible_half;
}

[[nodiscard]] inline VerticalLayout compute_vertical_layout(VerticalLayoutInput in) noexcept {
    VerticalLayout out{};
    place_copyright_band(out, in);
    const float bottom_limit = quit_bottom_limit(in, out);
    const float max_logo_top = in.screen_half_height - kLogoTopMargin;

    float play_y = kStackCenterYOffset + in.stack_gap;
    constexpr float kMinPlayCenterY = -96.0f;

    for (int attempt = 0; attempt < 64; ++attempt) {
        const float quit_y = play_y - 2.0f * in.stack_gap;
        const float quit_bottom = quit_y - in.pill_height * 0.5f;
        const float play_top = play_y + in.pill_height * 0.5f;

        VerticalLayout candidate = out;
        place_logo_in_upper_band(candidate, in, play_top, max_logo_top);
        const bool quit_fits = quit_bottom >= bottom_limit;
        const bool logo_fits = in.logo_art_height <= 0.0f || candidate.logo_top_y <= max_logo_top + 1e-3f;
        const bool logo_clears_play = in.logo_art_height <= 0.0f || candidate.logo_bottom_y + 1e-3f >= play_top + kLogoGapAbovePlay;

        if (quit_fits && logo_fits && logo_clears_play) {
            candidate.play_center_y = play_y;
            candidate.settings_center_y = play_y - in.stack_gap;
            candidate.quit_center_y = quit_y;
            candidate.play_top_y = play_top;
            candidate.quit_bottom_y = quit_bottom;
            return candidate;
        }

        play_y -= 4.0f;
        if (play_y < kMinPlayCenterY) {
            break;
        }
    }

    // Best-effort fallback: lowest play_y tried with clamped scale.
    play_y = std::max(kMinPlayCenterY, kStackCenterYOffset + in.stack_gap - 4.0f * 63.0f);
    const float play_top = play_y + in.pill_height * 0.5f;
    place_logo_in_upper_band(out, in, play_top, max_logo_top);
    out.play_center_y = play_y;
    out.settings_center_y = play_y - in.stack_gap;
    out.quit_center_y = play_y - 2.0f * in.stack_gap;
    out.play_top_y = play_top;
    out.quit_bottom_y = out.quit_center_y - in.pill_height * 0.5f;
    return out;
}

inline constexpr float kGitHubHighlightScale = 1.1f;
inline constexpr float kGitHubCornerMargin = 18.0f;
inline constexpr float kPillFocusScale = 1.06f;
inline constexpr float kPillMinWidth = 168.0f;
inline constexpr float kPillLabelPad = 36.0f;
inline constexpr float kPillHeight = 52.0f;
inline constexpr float kPillTextSize = 20.0f;

// Square canvas sizes used by NebulaUi::readScreen: 16:9 is 810.67 x 456; 4:3 grows taller; 21:9 grows wider.
inline constexpr float kSquareCanvasWidth16x9 = 608.0f * (4.0f / 3.0f);

[[nodiscard]] inline float canvas_width_for_aspect(float aspect) noexcept {
    const float design = 16.0f / 9.0f;
    const float layout_width = 608.0f * (aspect > design ? aspect / design : 1.0f);
    return layout_width * (4.0f / 3.0f);
}

[[nodiscard]] inline float canvas_height_for_aspect(float aspect) noexcept {
    const float design = 16.0f / 9.0f;
    return kAuthoredScreenLines * (aspect < design ? design / aspect : 1.0f);
}

struct HitRect {
    float center_x = 0.0f;
    float center_y = 0.0f;
    float width = 0.0f;
    float height = 0.0f;
};

[[nodiscard]] inline bool hit_rect_contains(const HitRect& rect, float x, float y) noexcept {
    const float half_w = rect.width * 0.5f;
    const float half_h = rect.height * 0.5f;
    return x >= rect.center_x - half_w && x <= rect.center_x + half_w && y >= rect.center_y - half_h &&
           y <= rect.center_y + half_h;
}

struct GitHubPlacement {
    float center_x = 0.0f;
    float center_y = 0.0f;
    float diameter = 0.0f;
    float highlight_scale = kGitHubHighlightScale;
    float rest_left = 0.0f;
    float rest_right = 0.0f;
    float rest_bottom = 0.0f;
    float rest_top = 0.0f;
    float highlight_left = 0.0f;
    float highlight_right = 0.0f;
    float highlight_bottom = 0.0f;
    float highlight_top = 0.0f;
};

// Bottom-right circle. The 1.1x highlight is scaled around the circle's own centre and stays inside the live
// canvas with kGitHubCornerMargin, including 4:3 and ultrawide.
[[nodiscard]] inline GitHubPlacement place_github_corner(float screen_width, float screen_height, float diameter) noexcept {
    GitHubPlacement out{};
    out.diameter = diameter > 0.0f ? diameter : kPillHeight;
    out.highlight_scale = kGitHubHighlightScale;
    const float half_w = screen_width * 0.5f;
    const float half_h = screen_height * 0.5f;
    const float rest_r = out.diameter * 0.5f;
    const float highlight_r = rest_r * out.highlight_scale;
    float cx = half_w - kGitHubCornerMargin - highlight_r;
    float cy = -half_h + kGitHubCornerMargin + highlight_r;
    const float min_x = -half_w + highlight_r;
    const float max_x = half_w - highlight_r;
    const float min_y = -half_h + highlight_r;
    const float max_y = half_h - highlight_r;
    if (cx < min_x) {
        cx = min_x;
    }
    if (cx > max_x) {
        cx = max_x;
    }
    if (cy < min_y) {
        cy = min_y;
    }
    if (cy > max_y) {
        cy = max_y;
    }
    out.center_x = cx;
    out.center_y = cy;
    out.rest_left = cx - rest_r;
    out.rest_right = cx + rest_r;
    out.rest_bottom = cy - rest_r;
    out.rest_top = cy + rest_r;
    out.highlight_left = cx - highlight_r;
    out.highlight_right = cx + highlight_r;
    out.highlight_bottom = cy - highlight_r;
    out.highlight_top = cy + highlight_r;
    return out;
}

[[nodiscard]] inline bool github_contains(const GitHubPlacement& github, float x, float y) noexcept {
    const float dx = x - github.center_x;
    const float dy = y - github.center_y;
    const float r = github.diameter * 0.5f;
    return dx * dx + dy * dy <= r * r;
}

struct ScreenLayoutInput {
    VerticalLayoutInput vertical{};
    float screen_width = kSquareCanvasWidth16x9;
    float screen_height = kAuthoredScreenLines;
    float pill_width = kPillMinWidth;
    float github_diameter = kPillHeight;
};

struct ScreenLayout {
    VerticalLayout vertical{};
    HitRect play{};
    HitRect settings{};
    HitRect quit{};
    GitHubPlacement github{};
    float pill_width = kPillMinWidth;
    float pill_height = kPillHeight;
};

[[nodiscard]] inline HitRect pill_rect(float center_y, float width, float height) noexcept {
    HitRect rect{};
    rect.center_x = 0.0f;
    rect.center_y = center_y;
    rect.width = width;
    rect.height = height;
    return rect;
}

[[nodiscard]] inline ScreenLayout compute_screen_layout(ScreenLayoutInput in) noexcept {
    ScreenLayout out{};
    if (in.screen_height > 0.0f) {
        in.vertical.screen_half_height = in.screen_height * 0.5f;
    }
    if (in.vertical.pill_height <= 0.0f) {
        in.vertical.pill_height = kPillHeight;
    }
    if (in.vertical.stack_gap <= 0.0f) {
        in.vertical.stack_gap = stack_gap_for_pill(in.vertical.pill_height);
    }
    out.pill_height = in.vertical.pill_height;
    out.pill_width = in.pill_width > kPillMinWidth ? in.pill_width : kPillMinWidth;
    out.vertical = compute_vertical_layout(in.vertical);
    out.play = pill_rect(out.vertical.play_center_y, out.pill_width, out.pill_height);
    out.settings = pill_rect(out.vertical.settings_center_y, out.pill_width, out.pill_height);
    out.quit = pill_rect(out.vertical.quit_center_y, out.pill_width, out.pill_height);
    const float diameter = in.github_diameter > 0.0f ? in.github_diameter : out.pill_height;
    out.github = place_github_corner(in.screen_width, in.screen_height, diameter);
    return out;
}

// Main Menu entrance after title (first visit), returning from file select, or no fade (settings / quit).
enum class MenuEntrance : std::uint8_t {
    None = 0,
    FirstFromTitle = 1,
    ReturnFromFileSelect = 2,
};

// PressStart layout, "End" animation length (frames at rate 1.0). ShaStart alpha fades out as 1 - (t^3).
inline constexpr std::int32_t kPressStartEndFrameCount = 25;
inline constexpr std::int32_t kMenuButtonFadeFrames = 22;
inline constexpr std::int32_t kMenuUniformFadeFrames = 24;
// First visit from title: logo glow starts after buttons begin fading (~0.7 s at 60 Hz, rate 1.0).
inline constexpr std::int32_t kMenuLogoEntranceDelayFrames = 42;
inline constexpr std::int32_t kFirstFromTitleLogoGlowEndFrame =
    kMenuLogoEntranceDelayFrames + kPressStartEndFrameCount;

[[nodiscard]] inline float press_start_end_sha_alpha_at_frame(float frame) noexcept {
    if (frame <= 0.0f) {
        return 1.0f;
    }
    if (frame >= static_cast<float>(kPressStartEndFrameCount)) {
        return 0.0f;
    }
    const float t = frame / static_cast<float>(kPressStartEndFrameCount);
    return 1.0f - t * t * t;
}

// Reverse of PressStart.End glow fade-out: progress 0 → invisible, 1 → full ShaStart strength.
[[nodiscard]] inline float title_logo_glow_entrance_alpha(float entrance_progress) noexcept {
    const float clamped = entrance_progress <= 0.0f ? 0.0f : (entrance_progress >= 1.0f ? 1.0f : entrance_progress);
    const float end_frame = (1.0f - clamped) * static_cast<float>(kPressStartEndFrameCount);
    return press_start_end_sha_alpha_at_frame(end_frame);
}

[[nodiscard]] inline float menu_button_fade_alpha(std::int32_t frame) noexcept {
    if (frame <= 0) {
        return 0.0f;
    }
    if (frame >= kMenuButtonFadeFrames) {
        return 1.0f;
    }
    const float t = static_cast<float>(frame) / static_cast<float>(kMenuButtonFadeFrames);
    return t * t * (3.0f - 2.0f * t);
}

[[nodiscard]] inline float menu_uniform_fade_alpha(std::int32_t frame) noexcept {
    if (frame <= 0) {
        return 0.0f;
    }
    if (frame >= kMenuUniformFadeFrames) {
        return 1.0f;
    }
    const float t = static_cast<float>(frame) / static_cast<float>(kMenuUniformFadeFrames);
    return t * t * (3.0f - 2.0f * t);
}

struct EntranceVisuals {
    float button_alpha = 1.0f;
    float logo_glow_alpha = 1.0f;
    float logo_layout_alpha = 1.0f;
    float uniform_alpha = 1.0f;
    bool active = false;
};

[[nodiscard]] inline EntranceVisuals menu_entrance_visuals(MenuEntrance kind, std::int32_t frame) noexcept {
    EntranceVisuals out{};
    switch (kind) {
    case MenuEntrance::None:
        return out;
    case MenuEntrance::FirstFromTitle:
        out.active = frame < kMenuButtonFadeFrames || frame < kFirstFromTitleLogoGlowEndFrame;
        out.button_alpha = menu_button_fade_alpha(frame);
        out.logo_layout_alpha = frame >= kMenuLogoEntranceDelayFrames ? 1.0f : 0.0f;
        if (frame < kMenuLogoEntranceDelayFrames) {
            out.logo_glow_alpha = 0.0f;
        } else {
            const std::int32_t logo_frame = frame - kMenuLogoEntranceDelayFrames;
            out.logo_glow_alpha = title_logo_glow_entrance_alpha(
                static_cast<float>(logo_frame) / static_cast<float>(kPressStartEndFrameCount));
        }
        out.uniform_alpha = 1.0f;
        if (frame >= kMenuButtonFadeFrames && frame >= kFirstFromTitleLogoGlowEndFrame) {
            out.active = false;
        }
        return out;
    case MenuEntrance::ReturnFromFileSelect:
        out.uniform_alpha = menu_uniform_fade_alpha(frame);
        out.button_alpha = out.uniform_alpha;
        out.logo_glow_alpha = out.uniform_alpha;
        out.active = frame < kMenuUniformFadeFrames;
        return out;
    }
    return out;
}

[[nodiscard]] inline MenuButton menu_focus_after_appear(bool reset_focus_to_play, MenuButton focused_before) noexcept {
    return reset_focus_to_play ? MenuButton::Play : focused_before;
}

[[nodiscard]] inline bool screen_layout_equal(const ScreenLayout& a, const ScreenLayout& b) noexcept {
    return a.vertical.play_center_y == b.vertical.play_center_y && a.vertical.settings_center_y == b.vertical.settings_center_y &&
           a.vertical.quit_center_y == b.vertical.quit_center_y && a.vertical.logo_center_y == b.vertical.logo_center_y &&
           a.vertical.logo_scale == b.vertical.logo_scale && a.vertical.copyright_center_y == b.vertical.copyright_center_y &&
           a.play.center_y == b.play.center_y && a.settings.center_y == b.settings.center_y && a.quit.center_y == b.quit.center_y &&
           a.github.center_x == b.github.center_x && a.github.center_y == b.github.center_y && a.github.diameter == b.github.diameter;
}

[[nodiscard]] inline bool hit_menu_button(const ScreenLayout& layout, float x, float y, MenuButton* pOut) noexcept {
    if (hit_rect_contains(layout.play, x, y)) {
        if (pOut != nullptr) {
            *pOut = MenuButton::Play;
        }
        return true;
    }
    if (hit_rect_contains(layout.settings, x, y)) {
        if (pOut != nullptr) {
            *pOut = MenuButton::Settings;
        }
        return true;
    }
    if (hit_rect_contains(layout.quit, x, y)) {
        if (pOut != nullptr) {
            *pOut = MenuButton::Quit;
        }
        return true;
    }
    if (github_contains(layout.github, x, y)) {
        if (pOut != nullptr) {
            *pOut = MenuButton::GitHub;
        }
        return true;
    }
    return false;
}

}  // namespace galaxy::main_menu