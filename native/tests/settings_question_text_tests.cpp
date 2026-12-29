// Settings question rows: null mText must match a fillTexts path (NebulaSettingsQuestionText.hpp).
#include "Game/Screen/NebulaSettingsQuestionText.hpp"

#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

namespace {

bool expect(const bool ok, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "native_settings_question_text_tests: %s\n", what);
    }
    return ok;
}

std::string trimmed(const std::string& line) {
    const std::size_t b = line.find_first_not_of(" \t\r");
    return b == std::string::npos ? std::string() : line.substr(b);
}

std::vector< std::string > split_lines(const std::string& text) {
    std::vector< std::string > lines;
    std::size_t start = 0;
    for (;;) {
        const std::size_t nl = text.find('\n', start);
        lines.push_back(text.substr(start, nl == std::string::npos ? std::string::npos : nl - start));
        if (nl == std::string::npos) {
            break;
        }
        start = nl + 1;
    }
    return lines;
}

// Every question row "{STATUS, nullptr, nullptr" must be documented, by a comment naming fillTexts or fillResults
// above its group of rows. A row continues its group when only earlier rows of the same status (and their lines)
// stand between it and that comment.
bool null_rows_accounted(const std::string& menu, const char* status_token, int& rows) {
    const std::vector< std::string > lines = split_lines(menu);
    const std::string needle = std::string("{") + status_token + ", nullptr, nullptr";
    const std::string status_prefix = "{NEBULA_SETTINGS_STATUS_";
    bool ok = true;
    rows = 0;
    for (std::size_t i = 0; i < lines.size(); i++) {
        if (trimmed(lines[i]).find(needle) != 0) {
            continue;
        }
        rows++;
        bool documented = false;
        for (std::size_t j = i; j > 0;) {
            j--;
            const std::string t = trimmed(lines[j]);
            if (t.find("//") == 0) {
                if (t.find("fillTexts") != std::string::npos || t.find("fillResults") != std::string::npos) {
                    documented = true;
                    break;
                }
                continue;
            }
            if (t.find(status_prefix) == 0 && t.find(std::string("{") + status_token + ",") != 0) {
                break;
            }
        }
        if (!documented) {
            std::fprintf(stderr, "native_settings_question_text_tests: %s null row at menu line %u has no fillTexts/fillResults comment\n",
                         status_token, static_cast< unsigned >(i + 1));
            ok = false;
        }
    }
    return ok;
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

    std::ifstream menu_file(std::string(NATIVE_GAME_SRC) + "/Screen/NebulaSettingsMenu.cpp", std::ios::binary);
    const std::string menu((std::istreambuf_iterator< char >(menu_file)), std::istreambuf_iterator< char >());
    ok &= expect(!menu.empty(), "read NebulaSettingsMenu.cpp");
    int input_rows = 0;
    int results_rows = 0;
    ok &= expect(null_rows_accounted(menu, "NEBULA_SETTINGS_STATUS_INPUT_RECORDING", input_rows),
                 "input rec null rows documented");
    ok &= expect(input_rows >= 3, "input rec null rows found");
    ok &= expect(null_rows_accounted(menu, "NEBULA_SETTINGS_STATUS_BENCHMARK_RESULTS", results_rows),
                 "benchmark results null rows documented");
    ok &= expect(results_rows >= 3, "benchmark results null rows found");

    std::fprintf(stderr, "%s\n",
                 ok ? "native_settings_question_text_tests: every case holds" : "native_settings_question_text_tests: FAILED");
    return ok ? 0 : 1;
}
