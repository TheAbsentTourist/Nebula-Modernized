#include "galaxy/ui/settings_model.h"

#if defined(_WINDOWS_) || defined(_INC_WINDOWS)
#error The shared settings model must not include Windows.h
#endif

#include <iostream>
#include <stdexcept>

namespace {
void check(bool value, const char* label) {
    if (!value) throw std::runtime_error(label);
}
}

int main() {
    using namespace galaxy::ui;
    try {
        galaxy::render::RenderConfig config;
        config.frame_generation = 0;
        config.max_fps = 60;
        FrameRateCaps sixty{60};
        check(interpolation_modes(sixty) == std::vector{Interpolation::kOff}, "60 Hz has no interpolation target");
        check(galaxy::ui::kStepRate == 60 && galaxy::ui::kHalfStepRate == 30, "the step rates are the game's");
        FrameRateCaps unknown{0};
        check(interpolation_targets(Interpolation::kNative, unknown).back() == 0u, "an unknown display rate offers its own rate");
        FrameRateCaps high{144};
        // VSync on at a fixed 144 Hz: only what it shows evenly (a 120 target showed 72).
        check(interpolation_targets(Interpolation::kNative, high) == std::vector<unsigned>{72, 0}, "144 Hz target choices");
        FrameRateCaps variable{144};
        variable.variable_refresh = true;
        check(interpolation_targets(Interpolation::kNative, variable) == std::vector<unsigned>{75, 90, 100, 120, 0},
              "144 Hz of variable refresh: every rate");
        FrameRateCaps two_forty{240};
        check(interpolation_targets(Interpolation::kNative, two_forty) == std::vector<unsigned>{80, 120, 0},
              "240 Hz: 80, 120 and its own");
        FrameRateCaps one_sixty_five{165};
        check(interpolation_targets(Interpolation::kNative, one_sixty_five) == std::vector<unsigned>{0},
              "165 Hz: only its own (82.5 is no whole rate)");
        config.max_fps = 165;
        normalize_interpolation(config, high);
        check(config.max_fps == 0, "target clamps to display rate");
        config.max_fps = 70;
        normalize_interpolation(config, high);
        check(config.max_fps == 72, "target uses lowest available rate");
        config.max_fps = 120;
        normalize_interpolation(config, high);
        check(config.max_fps == 72, "a 120 target on a fixed 144 Hz display becomes 72");
        config.max_fps = 50;
        normalize_interpolation(config, high);
        check(config.max_fps == 60, "base frame rate snaps to 60");
        config.max_fps = 20;
        normalize_interpolation(config, high);
        check(config.max_fps == 30, "base frame rate snaps to 30");
        FrameRateCaps fast{540};
        check(interpolation_targets(Interpolation::kNative, fast) ==
                  std::vector<unsigned>{90, 108, 135, 180, 270, 0},
              "540 Hz target choices");
        FrameRateCaps no_vsync{144};
        no_vsync.unlimited = true;
        check(interpolation_targets(Interpolation::kNative, no_vsync) ==
                  std::vector<unsigned>{75, 90, 100, 120, 0, kUnlimitedTarget},
              "without VSync, Unlimited after the display's rate");
        config.max_fps = galaxy::render::kUnlimitedFrameRate;
        check(interpolation_of(config) == Interpolation::kNative && frame_rate_target(config.max_fps) == kUnlimitedTarget &&
                  galaxy::render::unlimited_frame_rate(frame_rate_of_target(kUnlimitedTarget)),
              "Unlimited is native interpolation");
        normalize_interpolation(config, no_vsync);
        check(galaxy::render::unlimited_frame_rate(config.max_fps), "Unlimited kept without VSync");
        normalize_interpolation(config, high);
        check(config.max_fps == 0, "with VSync, Unlimited becomes the display's rate");
        FrameRateCaps fixed{240, true, true, false, 2};
        check(interpolation_targets(Interpolation::kFrameGeneration, fixed) == std::vector<unsigned>{120, 0}, "fixed generation whole multiples");
        constexpr unsigned kVisible = 9u;
        check(native_settings_first_row(0, 9, 12, kVisible) == 1, "scroll selected row into view");
        check(native_settings_first_row(3, 1, 12, kVisible) == 1, "scroll backwards");
        check(quality_render_fraction(0) == 1.0f && quality_render_fraction(3) == 0.5f, "render fraction by quality");
        check(quality_render_fraction(5) == 1.0f / 1.3f && quality_render_fraction(9) == 1.0f / 1.3f, "ultra quality, the last");
check(native_settings_first_row(0, 9, 12) == 1, "scroll selected row into view");
        check(native_settings_first_row(3, 1, 12) == 1, "scroll backwards");
        set_frame_generation(config, galaxy::render::FrameGeneration::Dlss);
        check(config.frame_generation == 1u && interpolation_of(config) == Interpolation::kFrameGeneration, "a frame generation set");
        set_frame_generation(config, galaxy::render::FrameGeneration::Off);
        check(config.frame_generation == 0u && config.chosen.frame_generation == galaxy::render::FrameGeneration::Off, "and cleared");
auto row = button_row("actions", {"ONE", "TWO"}, {}, "help");
        check(row.value == "ONE|TWO" && row.buttons.size() == 2, "button row view");

        auto label_of = [](const std::vector<SettingsRow>& rows, std::size_t i) -> const std::string& { return rows[i].label; };
        {
            std::vector<SettingsRow> rows = {{"KEEP", "A", nullptr, {}},
                                             settings_subheading("ORPHAN"),
                                             {"NEXT", {}, nullptr, {}, true},
                                             {"KEEP2", "B", nullptr, {}}};
            prune_empty_settings_headers(rows);
            check(rows.size() == 3u && label_of(rows, 0) == "KEEP" && label_of(rows, 1) == "NEXT" && label_of(rows, 2) == "KEEP2",
                  "empty subheading before the next section is removed");
        }
        {
            std::vector<SettingsRow> rows = {{"KEEP", "A", nullptr, {}},
                                             {"EMPTY", {}, nullptr, {}, true},
                                             settings_subheading("ORPHAN"),
                                             {"NEXT", {}, nullptr, {}, true},
                                             {"KEEP2", "B", nullptr, {}}};
            prune_empty_settings_headers(rows);
            check(rows.size() == 3u && label_of(rows, 0) == "KEEP" && label_of(rows, 1) == "NEXT" && label_of(rows, 2) == "KEEP2",
                  "empty section holding only an empty subheading");
        }
        {
            std::vector<SettingsRow> rows = {{"KEEP", "A", nullptr, {}}, settings_subheading("TAIL")};
            prune_empty_settings_headers(rows);
            check(rows.size() == 1u && rows.front().label == "KEEP", "empty subheading at end of list");
        }
        {
            std::vector<SettingsRow> rows = {{"ONLY", {}, nullptr, {}, true}, settings_subheading("NESTED")};
            prune_empty_settings_headers(rows);
            check(rows.empty(), "section that holds only an empty subheading");
        }
        {
            std::vector<SettingsRow> rows = {{"HARDWARE", {}, nullptr, {}, true},
                                             settings_subheading("NESTED"),
                                             {"GRAPHICS CARD", "GPU", nullptr, {}},
                                             settings_subheading("DETAIL"),
                                             {"VSYNC", "ON", nullptr, {}}};
            prune_empty_settings_headers(rows);
            check(rows.size() == 5u && label_of(rows, 1) == "  NESTED" && label_of(rows, 3) == "  DETAIL", "non-empty section and subheadings");
        }
        {
            std::vector<SettingsRow> rows = {{"ROW", "1", nullptr, {}}, {"ROW2", "2", nullptr, {}}};
            prune_empty_settings_headers(rows);
            check(rows.size() == 2u, "non-header rows preserved");
        }

        std::cout << "settings model: passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
