// Every settings page row the in-game menu consumes must publish a label; button rows must publish BUTTONS and pipes.
#include "galaxy/render_api.h"
#include "galaxy/runtime_settings.h"
#include "galaxy/ui/native_settings_row_bridge.h"
#include "galaxy/ui/settings_audio_page.h"
#include "galaxy/ui/settings_general_page.h"
#include "galaxy/ui/settings_model.h"
#include <nebula_game_api.h>

#include <cstdio>
#include <string>
#include <vector>

namespace {
using galaxy::RuntimeSettings;
using galaxy::render::NativeSettingsViewRow;
using galaxy::ui::SettingsRow;
using galaxy::ui::audio_page;
using galaxy::ui::general_page;
using galaxy::ui::native_settings_row_is_button_row;
using galaxy::ui::native_settings_view_row_from_settings_row;
using galaxy::ui::native_settings_view_row_host_flags;

bool expect(const bool ok, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "settings_menu_row_publish_tests: %s\n", what);
    }
    return ok;
}

class GeneralHost final : public galaxy::ui::GeneralPageHost {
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
};

bool check_page_rows(const char* page_name, const std::vector<SettingsRow>& rows) {
    bool ok = true;
    ok &= expect(!rows.empty(), "page has rows");
    for (const SettingsRow& row : rows) {
        NativeSettingsViewRow view_row;
        native_settings_view_row_from_settings_row(view_row, row);
        const std::uint32_t flags = native_settings_view_row_host_flags(view_row);
        if (row.heading) {
            continue;
        }
        bool row_ok = expect(!view_row.label.empty(), "non-heading row has a label");
        if (native_settings_row_is_button_row(row)) {
            row_ok &= expect((flags & NEBULA_SETTINGS_ROW_BUTTONS) != 0u, "button row publishes BUTTONS");
            row_ok &= expect(!view_row.value.empty(), "button row publishes its button labels");
        } else if (!view_row.value.empty() && (flags & NEBULA_SETTINGS_ROW_CHANGES) != 0u) {
            row_ok &= expect((flags & NEBULA_SETTINGS_ROW_BUTTONS) == 0u, "value row is not a button row");
        }
        if (!row_ok) {
            std::fprintf(stderr, "settings_menu_row_publish_tests: failed on %s row \"%s\" (value \"%s\")\n", page_name,
                         row.label.c_str(), view_row.value.c_str());
        }
        ok &= row_ok;
    }
    return ok;
}

}  // namespace

int main() {
    bool ok = true;
    RuntimeSettings runtime;
    RuntimeSettings draft = runtime;
    GeneralHost host;

    draft.debug_mode = true;
    ok &= check_page_rows("general(debug)", general_page(runtime, draft, host));

    draft.debug_mode = false;
    ok &= check_page_rows("general", general_page(runtime, draft, host));
    ok &= check_page_rows("audio", audio_page(runtime, draft));

    std::fprintf(stderr, "settings_menu_row_publish_tests: %s\n", ok ? "every case holds" : "FAILED");
    return ok ? 0 : 1;
}