#pragma once

#include <cstddef>
#include <cstring>

// How many '|'-separated button labels the host sent on a NEBULA_SETTINGS_ROW_BUTTONS row (fillTexts).
namespace NebulaSettingsRowButtonsParse {

inline const char* kPreviewRecordingButtonValue = "OFF|ON|ERASE";

inline bool hasPipeSeparatedWords(const char* value) {
    return value != nullptr && value[0] != '\0' && std::strchr(value, '|') != nullptr;
}

inline std::size_t countWords(const char* value) {
    if (value == nullptr || value[0] == '\0') {
        return 0u;
    }
    std::size_t count = 1u;
    for (const char* p = value; *p != '\0'; ++p) {
        if (*p == '|') {
            ++count;
        }
    }
    return count;
}

// Whether fillTexts may skip re-laying a visible row when the host view matches pShown at this index.
inline bool skipUnchangedRow(bool shown, bool samePage, bool sameOnPlace, bool sameIndexInShownView, bool sameRowData,
                             bool hostButtons, int buttonCount, const char* hostValue) {
    if (!shown) {
        return true;
    }
    if (!samePage || !sameOnPlace || !sameIndexInShownView || !sameRowData) {
        return false;
    }
    if (hostButtons && buttonCount == 0) {
        return false;
    }
    if (hostButtons && !hasPipeSeparatedWords(hostValue)) {
        return false;
    }
    return true;
}

}  // namespace NebulaSettingsRowButtonsParse