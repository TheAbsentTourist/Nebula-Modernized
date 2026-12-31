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
    expect(!skipUnchangedRow(true, true, true, true, true, true, 0, "OFF|ON|ERASE", true),
           "stale chip count with matching host row still refreshes");

    // Broken on main before this fix: BUTTONS set, empty value, matching row, stale chips already laid out.
    expect(!skipUnchangedRow(true, true, true, true, true, true, 3, "", true),
           "buttons flag with empty value still refreshes layout");
    expect(!skipUnchangedRow(true, true, true, true, true, true, 3, nullptr, true),
           "buttons flag with null value still refreshes layout");

    expect(!skipUnchangedRow(true, true, true, true, true, true, 3, "OFF|ON|ERASE", false),
           "matching host row still lays out when the label was never fitted");
    expect(!skipUnchangedRow(true, true, true, true, true, true, 2, "OFF|ON|ERASE", true),
           "button count must match piped words before skipping");
    expect(!skipUnchangedRow(true, true, true, true, true, false, 0, "100%", false),
           "arrow/value rows without a prior label still lay out");

    expect(skipUnchangedRow(true, true, true, true, true, true, 3, "OFF|ON|ERASE", true),
           "unchanged button row with chips may skip");
    expect(skipUnchangedRow(true, true, true, true, true, false, 0, "100%", true),
           "unchanged value row with a label may skip");
    // A one-button row (RESET AUDIO, CLEAR CUTSCENE CACHE) publishes one word and no pipe.
    expect(skipUnchangedRow(true, true, true, true, true, true, 1, "RESET", true),
           "unchanged one-button row with its chip may skip");
    expect(!skipUnchangedRow(true, true, true, true, true, true, 0, "RESET", true),
           "one-button row without its chip still lays out");


    if (sFailures != 0) {
        std::fprintf(stderr, "settings_row_buttons_parse_tests FAILED (%d)\n", sFailures);
        return 1;
    }
    std::puts("settings_row_buttons_parse_tests passed");
    return 0;
}