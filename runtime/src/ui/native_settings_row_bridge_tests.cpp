// Host/game settings row flags and preview recording row metadata stay aligned.
#include "galaxy/render/render_config.h"
#include "galaxy/render_api.h"
#include "galaxy/runtime_settings.h"
#include "galaxy/launch_args.h"
#include "galaxy/ui/native_settings_row_bridge.h"
#include "galaxy/ui/preview_recorder.h"
#include "galaxy/ui/preview_recording_presence.h"
#include "galaxy/ui/settings_general_page.h"
#include "galaxy/ui/settings_model.h"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {
using galaxy::RuntimeSettings;
using galaxy::render::NativeSettingsViewRow;
using galaxy::ui::GeneralPageHost;
using galaxy::ui::GeneralPageState;
using galaxy::ui::SettingsRow;
using galaxy::ui::general_page;
using galaxy::ui::native_settings_row_button_recorded_mask;
using galaxy::ui::native_settings_row_button_value;
using galaxy::ui::button_row;
using galaxy::ui::native_settings_row_is_button_row;
using galaxy::ui::native_settings_view_row_from_settings_row;
using galaxy::ui::native_settings_view_row_host_flags;
using galaxy::ui::preview_recording_presence::invalidate_all;

bool expect(const bool ok, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "native_settings_row_bridge_tests: %s\n", what);
    }
    return ok;
}

const SettingsRow* preview_row_after_subheading(const std::vector<SettingsRow>& rows, const char* label) {
    bool in_preview = false;
    for (const SettingsRow& row : rows) {
        if (row.heading && row.label.find("PREVIEW RECORDING") != std::string::npos) {
            in_preview = true;
            continue;
        }
        if (!in_preview || row.heading) {
            continue;
        }
        if (row.label == label && row.press && !row.buttons.empty()) {
            return &row;
        }
    }
    return nullptr;
}

}  // namespace

int main() {
    bool ok = true;
    class Host final : public galaxy::ui::GeneralPageHost {
    public:
        galaxy::ui::GeneralPageState query(const RuntimeSettings&) const override { return {}; }
        void act(galaxy::ui::GeneralPageAction) const override {}
        void record_input_script(const galaxy::ui::preview_recorder::ClipTarget&) const override {}
        void arm_preview_erase_confirm(const std::string_view) const override {}
        void commit_preview_erase() const override {}
        void cancel_preview_erase() const override {}
        void arm_cutscene_local_upscale_confirm() const override {}
        void cancel_cutscene_local_upscale_confirm() const override {}
        void step_import_target(unsigned, int) const override {}
    } host;

    RuntimeSettings saved;
    saved.debug_mode = false;
    RuntimeSettings draft = saved;
    draft.debug_mode = true;

    const std::vector<SettingsRow> rows = general_page(saved, draft, host);
    const SettingsRow* turnaround = preview_row_after_subheading(rows, "QUICK TURNAROUND");
    ok &= expect(turnaround != nullptr, "preview QUICK TURNAROUND row exists");
    if (turnaround != nullptr) {
        ok &= expect(turnaround->key == "preview:movement.quick_turnaround", "preview row stable key");
        ok &= expect(turnaround->buttons.size() == 3u, "preview row has three buttons");
        ok &= expect(turnaround->value.find('|') != std::string::npos, "preview row pipe-separated value");

        NativeSettingsViewRow view_row;
        native_settings_view_row_from_settings_row(view_row, *turnaround);
        ok &= expect(view_row.buttons, "view row marks buttons");
        ok &= expect(view_row.value == native_settings_row_button_value(*turnaround), "view row button value");
        ok &= expect((native_settings_view_row_host_flags(view_row) & NEBULA_SETTINGS_ROW_BUTTONS) != 0u,
                     "host flags include NEBULA_SETTINGS_ROW_BUTTONS");
        ok &= expect(view_row.value.find("OFF") != std::string::npos && view_row.value.find("ON") != std::string::npos &&
                         view_row.value.find("ERASE") != std::string::npos,
                     "view row value lists OFF ON ERASE");
        ok &= expect(native_settings_row_button_recorded_mask(*turnaround) == 0u, "empty previews: no button bits");

        namespace fs = std::filesystem;
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        const fs::path temp = fs::temp_directory_path() / ("galaxy_row_bridge_mask_" + std::to_string(stamp));
        std::error_code setup_error;
        fs::remove_all(temp, setup_error);
        fs::create_directories(temp, setup_error);
        const fs::path prior_data = galaxy::g_launch_args.data;
        galaxy::g_launch_args.data = temp;
        invalidate_all();
        const fs::path on_script =
            galaxy::ui::preview_recorder::script_path("movement.quick_turnaround", "on");
        fs::create_directories(on_script.parent_path(), setup_error);
        {
            std::ofstream out(on_script);
            out << "{}";
        }
        galaxy::ui::preview_recording_presence::invalidate_setting("movement.quick_turnaround");
        const std::uint16_t on_only = native_settings_row_button_recorded_mask(*turnaround);
        ok &= expect((on_only & (1u << 1u)) != 0u, "ON button bit set when on script exists");
        ok &= expect((on_only & (1u << 0u)) == 0u, "OFF button bit clear when off script missing");
        ok &= expect((on_only & (1u << 2u)) == 0u, "ERASE button never tinted");
        native_settings_view_row_from_settings_row(view_row, *turnaround);
        ok &= expect(view_row.button_recorded_mask == on_only, "view row carries recorded mask");
        const fs::path frames_only_dir =
            galaxy::ui::preview_recorder::clip_final_dir("movement.quick_turnaround", "off");
        fs::remove_all(on_script.parent_path(), setup_error);
        fs::create_directories(frames_only_dir, setup_error);
        {
            std::ofstream frames_out(frames_only_dir / "frame_001.png");
            frames_out << "x";
        }
        invalidate_all();
        ok &= expect(native_settings_row_button_recorded_mask(*turnaround) == 0u,
                     "published frames without input script do not tint");
        galaxy::g_launch_args.data = prior_data;
        fs::remove_all(temp, setup_error);
    }

    {
        SettingsRow row = button_row("QUICK TURNAROUND", {}, [](galaxy::render::RenderConfig&, unsigned) {}, {});
        row.key = "preview:movement.quick_turnaround";
        row.value.clear();
        row.buttons.clear();
        ok &= expect(native_settings_row_is_button_row(row), "preview: key with press stays a button row");
        // No default words are invented: an empty model value is published empty, so the log shows the real data.
        ok &= expect(native_settings_row_button_value(row).empty(), "stripped preview row publishes its empty value as is");
        NativeSettingsViewRow view_row;
        native_settings_view_row_from_settings_row(view_row, row);
        ok &= expect(view_row.buttons, "stripped model still publishes buttons on view row");
        ok &= expect((native_settings_view_row_host_flags(view_row) & NEBULA_SETTINGS_ROW_BUTTONS) != 0u,
                     "stripped model still publishes BUTTONS flag");
    }

    std::fprintf(stderr, "native_settings_row_bridge_tests: %s\n", ok ? "every case holds" : "FAILED");
    return ok ? 0 : 1;
}