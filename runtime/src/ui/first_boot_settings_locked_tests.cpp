// First-boot prompts stay locked through fill_screen_view so the boot scene does not CloseUnseen them away.
#include "galaxy/nebula_first_boot.h"
#include "galaxy/render_api.h"
#include "galaxy/ui/first_boot_menu.h"
#include "galaxy/ui/settings_threads.h"

#include <cstdio>
#include <string>

namespace {

bool expect(const bool ok, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "first_boot_settings_locked_tests: %s\n", what);
    }
    return ok;
}

}  // namespace

int main() {
    using galaxy::first_boot::Stage;
    using galaxy::render::NativeSettingsInput;

    bool ok = true;

    galaxy::ui::first_boot_menu::set_stage(Stage::HdTextures);
    galaxy::render::native_settings_input(NativeSettingsInput::Open, 0);
    galaxy::render::NativeSettingsView view = galaxy::render::native_settings_view();
    ok &= expect(view.open, "overlay open for HD textures prompt");
    ok &= expect(view.locked != 0, "view locked after fill_screen_view");
    ok &= expect(galaxy::ui::first_boot_menu::up(), "first-boot menu counts as asking");

    bool has_heading = false;
    for (const galaxy::render::NativeSettingsViewRow& row : view.rows) {
        if (row.heading && row.label.find("texture") != std::string::npos) {
            has_heading = true;
            break;
        }
    }
    ok &= expect(has_heading, "HD textures heading shown");
    ok &= expect(view.pages.empty(), "settings tabs hidden during first boot");
    ok &= expect(view.footer == galaxy::render::NativeSettingsFooter::None, "Apply/Back footer hidden during first boot");
    ok &= expect(view.status == galaxy::render::NativeSettingsStatus::FirstBoot, "first-boot standalone status");
    ok &= expect(galaxy::ui::first_boot_menu::standalone(), "standalone chrome while first-boot menu is up");

    const bool visible_before = galaxy::render::native_settings_overlay_visible();
    galaxy::render::native_settings_input(NativeSettingsInput::CloseUnseen, 0);
    ok &= expect(galaxy::render::native_settings_overlay_visible() == visible_before,
                 "CloseUnseen does not hide first-boot prompt");
    view = galaxy::render::native_settings_view();
    ok &= expect(view.locked != 0, "still locked after CloseUnseen");
    ok &= expect(view.open, "still open after CloseUnseen");

    galaxy::ui::first_boot_menu::set_stage(Stage::Complete);
    galaxy::render::native_settings_input(NativeSettingsInput::Close, 0);
    galaxy::ui::finish_settings_threads(5000);

    std::fprintf(stderr, "first_boot_settings_locked_tests: %s\n", ok ? "ok" : "FAILED");
    return ok ? 0 : 1;
}