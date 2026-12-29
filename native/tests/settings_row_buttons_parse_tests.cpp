// fillTexts skip policy and button-word parsing for NEBULA_SETTINGS_ROW_BUTTONS rows.
#include "Game/Screen/NebulaSettingsRowButtonsParse.hpp"

#include <cstdio>

namespace {
int sFailures = 0;

void expect(bool ok, const char* what) {
    if (!ok) {
        ++sFailures;
        std::fprintf(stderr, "FAIL: %s\n", what);
    }
}
}  // namespace

int main() {
    using namespace NebulaSettingsRowButtonsParse;

    expect(countWords("OFF|ON|ERASE") == 3u, "preview recording value has three buttons");
    expect(countWords("YES|NO") == 2u, "erase confirm has two buttons");
    expect(countWords(nullptr) == 0u, "null value has no buttons");
    expect(countWords("") == 0u, "empty value has no buttons");
    expect(hasPipeSeparatedWords("OFF|ON|ERASE"), "pipes detected on preview value");
    expect(!hasPipeSeparatedWords("OFF"), "one word is not a button row value");

    // PR #164/#166: host marks BUTTONS but the slot has no chips yet — never skip layout.
    expect(!skipUnchangedRow(true, true, true, true, true, true, 0, "OFF|ON|ERASE"),
           "stale chip count with matching host row still refreshes");

    // Broken on main before this fix: BUTTONS set, empty value, matching row, stale chips already laid out.
    expect(!skipUnchangedRow(true, true, true, true, true, true, 3, ""),
           "buttons flag with empty value still refreshes layout");
    expect(!skipUnchangedRow(true, true, true, true, true, true, 3, nullptr),
           "buttons flag with null value still refreshes layout");

    expect(skipUnchangedRow(true, true, true, true, true, true, 3, "OFF|ON|ERASE"),
           "unchanged button row with chips may skip");

    expect(countWords(kPreviewRecordingButtonValue) == 3u, "fallback preview recording words");

    if (sFailures != 0) {
        std::fprintf(stderr, "settings_row_buttons_parse_tests FAILED (%d)\n", sFailures);
        return 1;
    }
    std::puts("settings_row_buttons_parse_tests passed");
    return 0;
}