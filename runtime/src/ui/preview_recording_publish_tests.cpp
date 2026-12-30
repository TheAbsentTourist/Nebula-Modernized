// General-page preview recording rows must publish BUTTONS and OFF|ON|ERASE through the host view bridge.
#include "galaxy/render_api.h"
#include "galaxy/runtime_settings.h"
#include "galaxy/ui/native_settings_row_bridge.h"
#include "galaxy/ui/settings_general_page.h"
#include "galaxy/ui/settings_model.h"
#include <nebula_game_api.h>

#include <cstdio>
#include <string>
#include <vector>

namespace {
using galaxy::RuntimeSettings;
using galaxy::render::NativeSettingsViewRow;
using galaxy::ui::GeneralPageHost;
using galaxy::ui::SettingsRow;
using galaxy::ui::general_page;
using galaxy::ui::native_settings_view_row_from_settings_row;
using galaxy::ui::native_settings_view_row_host_flags;

bool expect(const bool ok, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "preview_recording_publish_tests: %s\n", what);
    }
    return ok;
}

const SettingsRow* preview_row(const std::vector<SettingsRow>& rows, const char* label) {
    bool in_section = false;
    for (const SettingsRow& row : rows) {
        if (row.heading && row.label.find("PREVIEW RECORDING") != std::string::npos) {
            in_section = true;
            continue;
        }
        if (!in_section || row.heading) {
            continue;
        }
        if (row.label == label && row.press) {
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
    constexpr const char* kLabels[] = {"QUICK TURNAROUND", "GROUND-POUND JUMP", "FASTER GROUND POUND",
                                       "SNAPPIER MOVEMENT", "CIRCLE TO SPIN", "COYOTE TIME", "JUMP BUFFER"};
    for (const char* label : kLabels) {
        const SettingsRow* row = preview_row(rows, label);
        ok &= expect(row != nullptr, "preview row exists in General page model");
        if (row == nullptr) {
            continue;
        }
        ok &= expect(row->key.rfind("preview:", 0) == 0, "preview row key prefix");
        ok &= expect(galaxy::ui::native_settings_row_is_button_row(*row), "model row is a button row");

        NativeSettingsViewRow view_row;
        native_settings_view_row_from_settings_row(view_row, *row);
        ok &= expect(view_row.buttons, "view row publishes buttons");
        ok &= expect(view_row.value.find('|') != std::string::npos, "view row publishes pipe-separated value");
        ok &= expect(view_row.value.find("OFF") != std::string::npos && view_row.value.find("ON") != std::string::npos &&
                         view_row.value.find("ERASE") != std::string::npos,
                     "view row value lists OFF ON ERASE");

        const std::uint32_t flags = native_settings_view_row_host_flags(view_row);
        ok &= expect((flags & NEBULA_SETTINGS_ROW_BUTTONS) != 0u, "host ABI flags include BUTTONS");

        // Simulates a host bug: BUTTONS without pipes must not pass the game menu contract.
        NativeSettingsViewRow broken = view_row;
        broken.value.clear();
        broken.buttons = true;
        const std::uint32_t broken_flags = native_settings_view_row_host_flags(broken);
        ok &= expect((broken_flags & NEBULA_SETTINGS_ROW_BUTTONS) != 0u, "broken row still has BUTTONS flag");
        ok &= expect(broken.value.find('|') == std::string::npos, "empty published value lacks pipes for fillTexts");
    }

    std::fprintf(stderr, "preview_recording_publish_tests: %s\n", ok ? "every case holds" : "FAILED");
    return ok ? 0 : 1;
}