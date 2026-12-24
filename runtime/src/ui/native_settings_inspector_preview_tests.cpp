// Cold-open inspector previews: the first Settings view after launch must already carry a decoded frame when clips
// exist on disk, not only after a second open once the async sequence load has finished.
#include "galaxy/launch_args.h"
#include "galaxy/render/texture_pack.h"
#include "galaxy/render_api.h"
#include "galaxy/ui/settings_threads.h"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>

namespace {

constexpr unsigned kGeneralTab = 4u;

bool expect(const bool ok, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "native_settings_inspector_preview_tests: %s\n", what);
    }
    return ok;
}

unsigned general_page_index(const galaxy::render::NativeSettingsView& view) {
    for (unsigned i = 0; i < view.pages.size(); ++i) {
        if (view.pages[i] == "GENERAL") {
            return i;
        }
    }
    return static_cast<unsigned>(view.pages.size());
}

int row_for_label(const galaxy::render::NativeSettingsView& view, const std::string& label) {
    for (unsigned row = 0; row < view.rows.size(); ++row) {
        if (view.rows[row].label == label) {
            return static_cast<int>(row);
        }
    }
    return -1;
}

}  // namespace

int main() {
    using galaxy::render::NativeSettingsInput;
    using galaxy::render::NativeSettingsStatus;

    const std::filesystem::path data =
        std::filesystem::temp_directory_path() / "nebula_inspector_preview_test_data";
    std::error_code error;
    std::filesystem::remove_all(data, error);
    std::filesystem::create_directories(data, error);

    galaxy::g_launch_args.data = data;

    const std::filesystem::path clip_dir = data / "previews" / "movement.snappier_movement" / "on";
    std::filesystem::create_directories(clip_dir, error);
    std::vector<std::uint8_t> rgba(4u * 4u * 4u);
    for (std::size_t i = 0; i < rgba.size(); i += 4u) {
        rgba[i] = 40u;
        rgba[i + 1] = 180u;
        rgba[i + 2] = 90u;
        rgba[i + 3] = 255u;
    }
    bool ok = expect(galaxy::render::write_png(clip_dir / "frame_001.png", 4u, 4u, rgba.data()), "frame_001 written");
    for (unsigned f = 2u; f <= 3u; ++f) {
        rgba[0] = static_cast<std::uint8_t>(40u + f * 40u);
        ok &= expect(galaxy::render::write_png(clip_dir / ("frame_00" + std::to_string(f) + ".png"), 4u, 4u, rgba.data()),
                     "extra frame written");
    }

    galaxy::render::native_settings_input(NativeSettingsInput::CloseUnseen, 0);
    galaxy::render::native_settings_input(NativeSettingsInput::Open, 0);

    const galaxy::render::NativeSettingsView opened = galaxy::render::native_settings_view();
    ok &= expect(opened.open, "settings open");
    const unsigned general = general_page_index(opened);
    ok &= expect(general < opened.pages.size(), "GENERAL page shown");
    if (general < opened.pages.size()) {
        galaxy::render::native_settings_input(NativeSettingsInput::SelectPage, static_cast<int>(general));
    }
    const galaxy::render::NativeSettingsView general_view = galaxy::render::native_settings_view();
    const int row = row_for_label(general_view, "SNAPPIER MOVEMENT");
    ok &= expect(row >= 0, "movement row found");
    if (row >= 0) {
        galaxy::render::native_settings_input(NativeSettingsInput::SelectRow, row);
    }

    galaxy::render::NativeSettingsView view = galaxy::render::native_settings_view();
    ok &= expect(view.status == NativeSettingsStatus::Help, "inspector help status");
    ok &= expect(view.picture != nullptr && !view.picture->rgba.empty() && view.picture->width != 0u,
                 "first open already has a preview frame");

    galaxy::render::native_settings_input(NativeSettingsInput::CloseUnseen, 0);
    galaxy::ui::finish_settings_threads(5000);
    galaxy::g_launch_args.data.clear();
    std::filesystem::remove_all(data, error);

    std::fprintf(stderr, "native_settings_inspector_preview_tests: %s\n", ok ? "every case holds" : "FAILED");
    return ok ? 0 : 1;
}