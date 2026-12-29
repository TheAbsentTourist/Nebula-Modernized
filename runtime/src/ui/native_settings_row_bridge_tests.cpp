// Host/game settings row flags and preview recording row metadata stay aligned.
#include "galaxy/render/render_config.h"
#include "galaxy/render_api.h"
#include "galaxy/runtime_settings.h"
#include "galaxy/ui/native_settings_row_bridge.h"
#include "galaxy/ui/settings_general_page.h"
#include "galaxy/ui/settings_model.h"

#include <cstdio>
#include <string>
#include <vector>

namespace galaxy::ui::preview_recorder {
ClipTarget movement_clip_target(const std::string_view setting_key, const bool state_on,
                                bool ModernizedMovementSettings::*) noexcept {
    ClipTarget target;
    target.setting_key = std::string(setting_key);
    target.state = state_on ? "on" : "off";
    return target;
}
}  // namespace galaxy::ui::preview_recorder

namespace {
using galaxy::RuntimeSettings;
using galaxy::render::NativeSettingsViewRow;
using galaxy::ui::GeneralPageHost;
using galaxy::ui::GeneralPageState;
using galaxy::ui::SettingsRow;
using galaxy::ui::general_page;
using galaxy::ui::native_settings_row_button_value;
using galaxy::ui::native_settings_view_row_from_settings_row;
using galaxy::ui::native_settings_view_row_host_flags;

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
    }

    std::fprintf(stderr, "native_settings_row_bridge_tests: %s\n", ok ? "every case holds" : "FAILED");
    return ok ? 0 : 1;
}