// SPDX-License-Identifier: GPL-3.0-only
#include "galaxy/nebula_cutscene_upscale.h"
#include <cstdio>
#include <string_view>

int main() {
    bool ok = true;
    const auto expect = [](bool condition, const char* message) {
        if (!condition) std::fprintf(stderr, "FAIL: %s\n", message);
        return condition;
    };

    ok &= expect(galaxy::cutscene_upscale::mode_from_key("shader") == galaxy::cutscene_upscale::Mode::Shader,
                 "parse shader");
    ok &= expect(galaxy::cutscene_upscale::mode_from_key("local") == galaxy::cutscene_upscale::Mode::Local, "parse local");
    ok &= expect(galaxy::cutscene_upscale::mode_from_key("off") == galaxy::cutscene_upscale::Mode::Off, "parse off");
    ok &= expect(galaxy::cutscene_upscale::shader_upscale_active(galaxy::cutscene_upscale::Mode::Shader),
                 "shader mode active");
    ok &= !galaxy::cutscene_upscale::shader_upscale_active(galaxy::cutscene_upscale::Mode::Off);

    ok &= expect(galaxy::cutscene_upscale::mode_key(galaxy::cutscene_upscale::Mode::Local) == std::string_view{"local"},
                 "mode key local");

    std::fprintf(stderr, ok ? "galaxy_nebula_cutscene_upscale_tests: ok\n" : "galaxy_nebula_cutscene_upscale_tests: failed\n");
    return ok ? 0 : 1;
}