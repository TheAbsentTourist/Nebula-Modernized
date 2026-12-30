#pragma once

#include <cstddef>
#include <cstring>

// How many '|'-separated button labels the host sent on a NEBULA_SETTINGS_ROW_BUTTONS row (fillTexts).
namespace NebulaSettingsRowButtonsParse {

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
                             bool hostButtons, int buttonCount, const char* hostValue, bool labelLaid) {
    if (!shown) {
        return true;
    }
    if (!samePage || !sameOnPlace || !sameIndexInShownView || !sameRowData) {
        return false;
    }
    // Never skip a slot that never received setLine (fitLine would leave the on-screen TextBox empty).
    if (!labelLaid) {
        return false;
    }
    if (hostButtons) {
        const std::size_t words = countWords(hostValue);
        if (words == 0u || !hasPipeSeparatedWords(hostValue)) {
            return false;
        }
        if (buttonCount == 0 || static_cast<std::size_t>(buttonCount) != words) {
            return false;
        }
    }
    return true;
}

}  // namespace NebulaSettingsRowButtonsParse