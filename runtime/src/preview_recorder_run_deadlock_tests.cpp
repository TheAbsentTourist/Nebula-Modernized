// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/preview_input_rec_run.h"
#include "galaxy/preview_recorder_run.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <functional>

namespace {

bool expect(const bool value, const char* what) {
    if (!value) {
        std::fprintf(stderr, "preview_recorder_run_deadlock_tests: %s\n", what);
    }
    return value;
}

bool with_previews_root(const std::function<bool()>& run) {
    const std::filesystem::path temp =
        std::filesystem::temp_directory_path() / "galaxy_preview_recorder_run_deadlock_tests";
    std::error_code error;
    std::filesystem::remove_all(temp, error);
    std::filesystem::create_directories(temp / "Nebula" / "previews", error);
    const std::string data_home = temp.string();
#if defined(_WIN32)
    _putenv_s("APPDATA", data_home.c_str());
#else
    setenv("XDG_DATA_HOME", data_home.c_str(), 1);
#endif
    const bool ok = run();
    std::filesystem::remove_all(temp, error);
    return ok;
}

bool run_probes() {
    bool ok = true;
    galaxy::preview_rec::testing::EndedProbe probe{};
    ok &= expect(galaxy::preview_rec::testing::probe_abort_unlocks_before_ended(probe), "preview_rec abort probe");
    ok &= expect(probe.hold_thread_locked, "preview_rec hold thread ran");
    ok &= expect(!probe.running_before_ended, "preview_rec ended after running cleared");
    ok &= expect(probe.run_mutex_free_in_ended, "preview_rec ended with run mutex free");
    ok &= expect(!probe.live_progress_in_ended, "preview_rec live_progress inactive in ended");
    ok &= expect(!galaxy::preview_rec::hides_scene_overlays(), "preview_rec hides overlays only while recording clips");
    ok &= expect(probe.ended_call_count == 1u, "preview_rec ended invoked once");
    galaxy::preview_rec::testing::EndedProbe input_probe{};
    ok &= expect(galaxy::preview_input_rec::testing::probe_abort_unlocks_before_ended(input_probe),
                 "preview_input_rec abort probe");
    ok &= expect(input_probe.hold_thread_locked, "preview_input_rec hold thread ran");
    ok &= expect(!input_probe.running_before_ended, "preview_input_rec ended after running cleared");
    ok &= expect(input_probe.run_mutex_free_in_ended, "preview_input_rec ended with run mutex free");
    ok &= expect(!input_probe.live_progress_in_ended, "preview_input_rec live_status inactive in ended");
    ok &= expect(input_probe.ended_call_count == 1u, "preview_input_rec ended invoked once");
    return ok;
}

}  // namespace

int main() {
    const bool ok = with_previews_root(run_probes);
    std::fprintf(stderr, "%s\n",
                 ok ? "preview_recorder_run_deadlock_tests: every case holds" : "preview_recorder_run_deadlock_tests: FAILED");
    return ok ? 0 : 1;
}