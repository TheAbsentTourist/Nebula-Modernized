// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/runtime_settings.h"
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

galaxy::ui::SettingPreviewTarget target_for(unsigned tab, std::string_view label, std::string_view value,
                                            galaxy::render::RenderConfig* render,
                                            galaxy::RuntimeSettings* runtime, unsigned controls_row = 0u) {
    galaxy::ui::SettingsPagePreviewContext ctx;
    ctx.tab = tab;
    ctx.label = label;
    ctx.value = value;
    ctx.render = render;
    ctx.runtime = runtime;
    ctx.controls_row_kind = controls_row;
    return galaxy::ui::setting_preview_target(ctx);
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
    ok &= expect(galaxy::ui::sanitize_preview_state("..").empty(), "state rejects dotdot");
    ok &= expect(galaxy::ui::sanitize_preview_state(".").empty(), "state rejects single dot");
    ok &= expect(galaxy::ui::sanitize_preview_state("..\\evil").empty(), "state rejects traversal");
    ok &= expect(galaxy::ui::preview_dir("upscaler", "..").empty(), "preview_dir rejects bad state");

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

    galaxy::render::RenderConfig render{};
    galaxy::RuntimeSettings runtime{};
    runtime.input_mode = galaxy::RuntimeInputMode::KeyboardMouse;
    const auto km = target_for(2u, "INPUT", "", &render, &runtime, 0u);
    ok &= expect(km.key == "input_mode" && km.state == "keyboard_mouse", "input_mode keyboard_mouse");
    runtime.input_mode = galaxy::RuntimeInputMode::Controller;
    ok &= expect(target_for(2u, "INPUT", "", &render, &runtime, 0u).state == "controller", "input_mode controller");
    runtime.input_mode = galaxy::RuntimeInputMode::Phone;
    ok &= expect(target_for(2u, "INPUT", "", &render, &runtime, 0u).state == "phone", "input_mode phone");
    runtime.input_mode = galaxy::RuntimeInputMode::WiimoteMotion;
    ok &= expect(target_for(2u, "INPUT", "", &render, &runtime, 0u).state == "wiimote_motion", "input_mode wiimote_motion");

    runtime.audio.speakers = galaxy::SpeakerChoice::Stereo;
    const auto spk = target_for(3u, "SPEAKERS", "STEREO", &render, &runtime);
    ok &= expect(spk.key == "audio_speakers" && spk.state == "stereo", "speakers stereo");

    render.vsync_interval = 0u;
    ok &= expect(target_for(0u, "VSYNC", "OFF", &render, &runtime).state == "off", "vsync off");
    render.hud_output_resolution = true;
    ok &= expect(target_for(0u, "HUD RESOLUTION", "DISPLAY", &render, &runtime).state == "on", "hud display");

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