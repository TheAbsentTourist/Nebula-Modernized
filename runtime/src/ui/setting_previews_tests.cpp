// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/ui/setting_previews.h"

#include <cstdio>
#include <filesystem>

namespace {
bool expect(const bool ok, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "setting_previews_tests: %s\n", what);
    }
    return ok;
}
}  // namespace

int main() {
    bool ok = true;
    ok &= expect(galaxy::ui::sanitize_preview_key("movement.quick_turnaround") == "movement.quick_turnaround",
                 "key stays dotted");
    ok &= expect(galaxy::ui::sanitize_preview_key("tune.*.stick_deadzone") == "tune.stick_deadzone", "star segment removed");
    ok &= expect(galaxy::ui::sanitize_preview_key("..\\evil").empty(), "bad key rejected");
    ok &= expect(galaxy::ui::sanitize_preview_state("ON") == "on", "state lowercases");
    ok &= expect(galaxy::ui::sanitize_preview_state("4X") == "4x", "state slug");
    ok &= expect(galaxy::ui::sanitize_preview_state("1440P") == "1440p", "resolution slug");
    ok &= expect(galaxy::ui::natural_less_path(std::filesystem::path("2.png"), std::filesystem::path("10.png")),
                 "numeric frame order");
    const std::string line = galaxy::ui::format_vram_usage_line(2'000'000'000u, 20'000'000'000u);
    ok &= expect(line.find("VRAM") != std::string::npos && line.find("GB") != std::string::npos, "vram line format");
    ok &= expect(galaxy::ui::format_vram_delta_suffix(0) == "", "zero delta omitted");
    ok &= expect(galaxy::ui::format_vram_delta_suffix(5'000'000).find("MB") != std::string::npos, "delta suffix");
    galaxy::render::RenderConfig base{};
    galaxy::render::RenderConfig draft = base;
    draft.internal_height = 720u;
    const std::int64_t delta =
        galaxy::ui::draft_scene_vram_delta(base, draft, 1920u, 1080u, 8u);
    ok &= expect(delta != 0, "resolution draft changes estimate");
    draft = base;
    ok &= expect(galaxy::ui::draft_scene_vram_delta(base, draft, 1920u, 1080u, 8u) == 0, "matching draft has no delta");

    const std::filesystem::path empty = std::filesystem::temp_directory_path() / "nebula_preview_test_empty";
    std::error_code error;
    std::filesystem::remove_all(empty, error);
    ok &= expect(galaxy::ui::find_preview_media(empty).kind == galaxy::ui::PreviewMediaKind::None, "missing dir none");

    std::filesystem::create_directories(empty, error);
    ok &= expect(galaxy::ui::find_preview_media(empty).kind == galaxy::ui::PreviewMediaKind::None, "empty dir none");

    std::fprintf(stderr, "%s\n", ok ? "setting_previews_tests: every case holds" : "setting_previews_tests: FAILED");
    std::filesystem::remove_all(empty, error);
    return ok ? 0 : 1;
}