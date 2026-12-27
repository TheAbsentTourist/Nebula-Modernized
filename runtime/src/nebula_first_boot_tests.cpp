// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/mods.h"
#include "galaxy/nebula_first_boot.h"
#include "galaxy/native_settings_pad.h"
#include "galaxy/test_temp.h"
#include "galaxy/ui/first_boot_menu.h"
#include "galaxy/virtual_keys.h"

#include <cstdio>
#include <filesystem>
#include <fstream>

namespace {

using galaxy::first_boot::Inputs;
using galaxy::first_boot::Persisted;
using galaxy::first_boot::Stage;

bool expect(bool condition, const char* message) {
    if (!condition) std::fprintf(stderr, "FAIL: %s\n", message);
    return condition;
}

Persisted fresh() { return Persisted{}; }

void write_text(const std::filesystem::path& path, std::string_view body) {
    std::error_code error;
    std::filesystem::create_directories(path.parent_path(), error);
    std::ofstream out(path);
    out.write(body.data(), static_cast<std::streamsize>(body.size()));
}

void write_simple_mod(const std::filesystem::path& mods, std::string_view id, bool library) {
    const std::filesystem::path folder = mods / std::filesystem::path(id);
    std::string manifest = std::string(R"({"format":"1.0","id":")") + std::string(id) +
                           R"(","name":"n","version":"1.0.0","game":{"id":"RMG"},)";
    if (library) manifest += R"("library":true,)";
    manifest += R"("layers":[{"name":"base"}]})";
    write_text(folder / "luma.json", manifest);
    write_text(folder / "layers" / "base" / "assets" / "a.png", id);
}

bool cleanup_fixture_test() {
    bool ok = true;
    const std::filesystem::path root = galaxy::test_temp_path("nebula_first_boot_cleanup");
    std::error_code error;
    std::filesystem::remove_all(root, error);
    const std::filesystem::path data = root / "data";
    const std::filesystem::path mods = root / "mods";
    const std::filesystem::path saves = root / "saves";
    write_simple_mod(mods, "lumakit", true);
    write_simple_mod(mods, "hd-pack", false);
    const std::filesystem::path mods_ini = root / "mods.ini";
    write_text(mods_ini, "[lumakit]\nenabled=1\norder=1\n[hd-pack]\nenabled=1\norder=2\n");
    galaxy::mods::set_mods_folder(mods, mods_ini, "RMGE01");
    galaxy::mods::set_shipped_mods({"lumakit"});
    write_text(data / "previews" / "game" / "on" / "frame.png", "png");
    write_text(data / "cutscene_upscale" / "intro.nmov", "nmov");
    write_text(mods / ".cooked" / "built.shaders", "shaders");
    write_text(mods / "packs" / "textures" / "pack.json", "{}");
    write_text(saves / "slot1.dat", "save");

    galaxy::first_boot::cleanup_stale_first_boot_artifacts(data, mods);
    ok &= expect(!std::filesystem::exists(data / "previews"), "previews removed when ini missing");
    ok &= expect(!std::filesystem::exists(data / "cutscene_upscale"), "upscale cache removed");
    ok &= expect(!std::filesystem::exists(mods / ".cooked"), ".cooked removed");
    ok &= expect(std::filesystem::exists(mods / "lumakit"), "lumakit kept");
    ok &= expect(!std::filesystem::exists(mods / "hd-pack"), "installed texture mod removed");
    ok &= expect(!std::filesystem::exists(mods / "packs" / "textures"), "installed pack removed");
    ok &= expect(std::filesystem::exists(saves / "slot1.dat"), "saves never touched");

    write_simple_mod(mods, "hd-pack", false);
    write_text(data / "previews" / "again" / "x.png", "x");
    write_text(data / "first_boot.ini", "complete=0\n");
    galaxy::first_boot::cleanup_stale_first_boot_artifacts(data, mods);
    ok &= expect(std::filesystem::exists(data / "previews"), "previews kept when ini exists");
    ok &= expect(std::filesystem::exists(mods / "hd-pack"), "mods kept when ini exists");

    galaxy::mods::set_shipped_mods({});
    std::filesystem::remove_all(root, error);
    return ok;
}

}  // namespace

int main() {
    bool ok = true;
    const Persisted done{.flow_complete = true, .hd_textures_done = true, .cutscenes_done = true, .previews_done = true};

    Inputs eligible{};
    eligible.eligible = true;
    eligible.previews_needed = true;

    eligible.shader_prep_active = true;
    ok &= expect(galaxy::first_boot::initial_stage(eligible) == Stage::WaitShaderPrep, "waits on shader prep");

    eligible.shader_prep_active = false;
    ok &= expect(galaxy::first_boot::initial_stage(eligible) == Stage::HdTextures, "HD textures after shader prep");

    Persisted hd_done = fresh();
    hd_done.hd_textures_done = true;
    eligible.persisted = hd_done;
    ok &= expect(galaxy::first_boot::initial_stage(eligible) == Stage::Cutscenes, "cutscenes after HD step");

    Persisted cut_done = hd_done;
    cut_done.cutscenes_done = true;
    eligible.persisted = cut_done;
    ok &= expect(galaxy::first_boot::initial_stage(eligible) == Stage::SettingPreviews, "previews when needed");

    eligible.previews_needed = false;
    ok &= expect(galaxy::first_boot::initial_stage(eligible) == Stage::Done, "skip previews when manifest full");

    Persisted previews_done = cut_done;
    previews_done.previews_done = true;
    eligible.previews_needed = true;
    eligible.persisted = previews_done;
    ok &= expect(galaxy::first_boot::initial_stage(eligible) == Stage::Done, "done when previews recorded");

    eligible.persisted = done;
    ok &= expect(galaxy::first_boot::initial_stage(eligible) == Stage::Complete, "complete when flow persisted");

    eligible.persisted = fresh();
    eligible.eligible = false;
    ok &= expect(galaxy::first_boot::initial_stage(eligible) == Stage::Complete, "ineligible start skips flow");

    ok &= expect(galaxy::first_boot::blocks_boot(Stage::HdTextures), "HD textures block boot");
    ok &= expect(!galaxy::first_boot::blocks_boot(Stage::SettingPreviews),
                 "preview recording does not hold boot (needs title reset)");
    ok &= expect(!galaxy::first_boot::blocks_boot(Stage::Complete), "complete does not block boot");
    ok &= expect(galaxy::first_boot::blocks_title_previews(Stage::Cutscenes), "cutscene step blocks title previews");
    ok &= expect(!galaxy::first_boot::blocks_title_previews(Stage::Complete), "complete allows title previews");

    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "nebula_first_boot_test";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    Persisted saved{.flow_complete = false, .hd_textures_done = true, .cutscenes_done = false, .previews_done = false};
    ok &= expect(galaxy::first_boot::save_persisted(folder, saved), "save persisted");
    const Persisted loaded = galaxy::first_boot::load_persisted(folder);
    ok &= expect(loaded.hd_textures_done && !loaded.cutscenes_done, "load persisted round trip");
    std::filesystem::remove_all(folder);

    ok &= expect(galaxy::input::settings_pad::kBack == 0x0020u, "kBack bitmask documented");
    ok &= expect(VK_SPACE == 0x20, "VK_SPACE collides with kBack when coerced to back");
    ok &=
        expect(!galaxy::ui::first_boot_menu::back_key(galaxy::input::settings_pad::kBack, false), "kBack is not a back key");
    ok &= expect(!galaxy::ui::first_boot_menu::back_key(VK_SPACE, false), "Space is not back");
    ok &= expect(galaxy::ui::first_boot_menu::activate_key(VK_SPACE, false, false), "Space activates");
    ok &= expect(galaxy::ui::first_boot_menu::activate_key(static_cast<unsigned>(galaxy::input::settings_pad::kBack), false, false),
                 "kBack bitmask activates, never treated as back");
    ok &= expect(galaxy::ui::first_boot_menu::back_key(VK_ESCAPE, false), "Escape is back");
    ok &= expect(!galaxy::ui::first_boot_menu::back_key(VK_ESCAPE, true), "held Escape is not back");

    ok &= expect(!galaxy::first_boot::persisted_file_exists(folder), "missing persisted before save");
    ok &= cleanup_fixture_test();

    std::fprintf(stderr, ok ? "galaxy_nebula_first_boot_tests: ok\n" : "galaxy_nebula_first_boot_tests: failed\n");
    return ok ? 0 : 1;
}