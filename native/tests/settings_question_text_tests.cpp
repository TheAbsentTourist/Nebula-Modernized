// Settings question rows: null mText must match a fillTexts path (NebulaSettingsQuestionText.hpp).
#include "Game/Screen/NebulaSettingsQuestionText.hpp"

#include <cstdio>
#include <fstream>
#include <string>

namespace {

bool expect(const bool ok, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "native_settings_question_text_tests: %s\n", what);
    }
    return ok;
}

bool row_is_accounted(const std::string& menu, const char* status_token) {
    const std::string needle = std::string("{") + status_token + ", nullptr, nullptr";
    const std::size_t pos = menu.find(needle);
    if (pos == std::string::npos) {
        return true;
    }
    const std::size_t line_start = menu.rfind('\n', pos);
    const std::size_t prev_start = line_start == std::string::npos ? 0 : menu.rfind('\n', line_start - 1);
    const std::size_t from = prev_start == std::string::npos ? 0 : prev_start + 1;
    const std::string prefix = menu.substr(from, line_start - from);
    return prefix.find("fillTexts") != std::string::npos || prefix.find("fillResults") != std::string::npos;
}

}  // namespace

int main() {
    bool ok = true;
    ok &= expect(nebulaSettingsQuestionBodyFromHostText(NEBULA_SETTINGS_STATUS_INPUT_RECORDING),
                 "input recording uses host status_text");
    ok &= expect(!nebulaSettingsQuestionBodyFromHostText(NEBULA_SETTINGS_STATUS_LEAVE), "leave uses NebulaText ids");
    ok &= expect(nebulaSettingsQuestionBodyHasDedicatedFill(NEBULA_SETTINGS_STATUS_BENCHMARK_RESULTS),
                 "benchmark results dedicated fill");
    ok &= expect(nebulaSettingsQuestionBodyHasDedicatedFill(NEBULA_SETTINGS_STATUS_INPUT_RECORDING),
                 "input recording dedicated fill");

    const std::ifstream menu_file(std::string(NATIVE_GAME_SRC) + "/Screen/NebulaSettingsMenu.cpp", std::ios::binary);
    const std::string menu((std::istreambuf_iterator<char>(menu_file)), std::istreambuf_iterator<char>());
    ok &= expect(!menu.empty(), "read NebulaSettingsMenu.cpp");
    ok &= expect(row_is_accounted(menu, "NEBULA_SETTINGS_STATUS_INPUT_RECORDING"), "input rec null rows documented");
    ok &= expect(row_is_accounted(menu, "NEBULA_SETTINGS_STATUS_BENCHMARK_RESULTS"), "benchmark results null rows documented");

    std::fprintf(stderr, "%s\n",
                 ok ? "native_settings_question_text_tests: every case holds" : "native_settings_question_text_tests: FAILED");
    return ok ? 0 : 1;
}