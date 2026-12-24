// Integration: changing a setting while browsing keeps inspector data (help, preview path) under a Pending footer status.
#include "galaxy/render_api.h"
#include "galaxy/ui/settings_threads.h"

#include <cstdio>
#include <string>

namespace {

bool expect(const bool ok, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "native_settings_inspector_status_tests: %s\n", what);
    }
    return ok;
}

unsigned general_tab_index(const galaxy::render::NativeSettingsView& view) {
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

    bool ok = true;

    galaxy::render::native_settings_input(NativeSettingsInput::CloseUnseen, 0);
    galaxy::render::native_settings_input(NativeSettingsInput::Open, 0);
    const galaxy::render::NativeSettingsView opened = galaxy::render::native_settings_view();
    ok &= expect(opened.open, "settings open");
    const unsigned general = general_tab_index(opened);
    ok &= expect(general < opened.pages.size(), "GENERAL page");
    if (general < opened.pages.size()) {
        galaxy::render::native_settings_input(NativeSettingsInput::SelectPage, static_cast<int>(general));
    }
    galaxy::render::NativeSettingsView page = galaxy::render::native_settings_view();
    const int pickup = row_for_label(page, "STAR BIT PICKUP RADIUS");
    ok &= expect(pickup >= 0, "star bit pickup row");
    if (pickup >= 0) {
        galaxy::render::native_settings_input(NativeSettingsInput::SelectRow, pickup);
        page = galaxy::render::native_settings_view();
        ok &= expect(page.status == NativeSettingsStatus::Help, "clean row is Help");
        ok &= expect(galaxy::render::native_settings_status_shows_inspector(page.status), "Help keeps inspector path");
        ok &= expect(!page.help.empty(), "help filled on Help");
        galaxy::render::native_settings_input(NativeSettingsInput::Change, -1);
        page = galaxy::render::native_settings_view();
        ok &= expect(page.status == NativeSettingsStatus::Pending, "one change is Pending");
        ok &= expect(page.status_number == 1, "one pending change");
        ok &= expect(galaxy::render::native_settings_status_shows_inspector(page.status),
                     "Pending keeps inspector preview path");
        ok &= expect(!page.help.empty(), "help still filled while Pending");
    }

    galaxy::render::native_settings_input(NativeSettingsInput::CloseUnseen, 0);
    galaxy::ui::finish_settings_threads(5000);

    std::fprintf(stderr, "native_settings_inspector_status_tests: %s\n", ok ? "every case holds" : "FAILED");
    return ok ? 0 : 1;
}