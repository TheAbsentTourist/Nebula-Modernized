// First-boot preview recording: standalone card chrome, progress, and boot hold behavior.
#include "galaxy/nebula_first_boot.h"
#include "galaxy/progress_eta_tracks.h"
#include "galaxy/preview_recorder_run.h"
#include "galaxy/render_api.h"
#include "galaxy/ui/first_boot_menu.h"
#include "galaxy/ui/preview_recorder_menu.h"
#include "galaxy/ui/settings_threads.h"

#include <cstdio>

namespace {

bool expect(const bool ok, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "preview_recording_first_boot_tests: %s\n", what);
    }
    return ok;
}

}  // namespace

int main() {
    using galaxy::first_boot::Stage;
    using galaxy::render::NativeSettingsInput;

    bool ok = true;

    ok &= expect(!galaxy::first_boot::blocks_boot(Stage::SettingPreviews), "setting previews release boot hold");

    galaxy::ui::first_boot_menu::set_stage(Stage::SettingPreviews);
    ok &= expect(!galaxy::ui::first_boot_menu::standalone(), "previews alone is not standalone");
    ok &= expect(!galaxy::ui::first_boot_menu::up(), "previews alone does not lock settings");

    galaxy::preview_rec::g_running.store(true, std::memory_order_relaxed);
    galaxy::ui::preview_recorder_menu::open();
    ok &= expect(galaxy::ui::first_boot_menu::standalone(), "running preview uses standalone chrome");
    ok &= expect(galaxy::ui::first_boot_menu::up(), "running preview locks settings");

    galaxy::render::native_settings_input(NativeSettingsInput::Open, 0);
    galaxy::render::NativeSettingsView view = galaxy::render::native_settings_view();
    ok &= expect(view.open, "preview recording overlay open");
    ok &= expect(view.status == galaxy::render::NativeSettingsStatus::PreviewRecording, "preview recording status");
    ok &= expect(view.rows.empty(), "no settings rows behind preview card");
    ok &= expect(view.pages.empty(), "settings tabs hidden during first-boot preview");
    ok &= expect(view.footer == galaxy::render::NativeSettingsFooter::None, "footer hidden during first-boot preview");
    ok &= expect(view.locked != 0, "preview card locked during first boot");

    galaxy::progress_eta_tracks::reset_preview_recording();
    galaxy::progress_eta_tracks::on_preview_recording_progress(5000u, false);
    ok &= expect(!galaxy::progress_eta_tracks::preview_recording_readout().empty(),
                 "preview ETA readout formatted");

    galaxy::preview_rec::g_running.store(false, std::memory_order_relaxed);
    galaxy::ui::preview_recorder_menu::close();
    galaxy::ui::first_boot_menu::set_stage(Stage::Complete);
    galaxy::render::native_settings_input(NativeSettingsInput::Close, 0);
    galaxy::ui::finish_settings_threads(5000);

    std::fprintf(stderr, "preview_recording_first_boot_tests: %s\n", ok ? "ok" : "FAILED");
    return ok ? 0 : 1;
}