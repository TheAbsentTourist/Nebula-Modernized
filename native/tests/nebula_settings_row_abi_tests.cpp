// Game module compile flags must see the same NebulaSettingsRow layout as the host.
#include <nebula_game_api.h>

#include <cstdio>

int main() {
    bool ok = true;
    auto fail = [&](const char* what) {
        std::fprintf(stderr, "nebula_settings_row_abi_tests: %s\n", what);
        ok = false;
    };

    if (sizeof(NebulaSettingsRow) != 48u) {
        fail("NebulaSettingsRow size");
    }
    if (offsetof(NebulaSettingsRow, flags) != 16u) {
        fail("flags offset");
    }
    if (offsetof(NebulaSettingsRow, mii) != 24u) {
        fail("mii offset");
    }
    if (offsetof(NebulaSettingsRow, button_recorded_mask) != 44u) {
        fail("button_recorded_mask offset");
    }
    if (NEBULA_GAME_API_VERSION < 195u) {
        fail("API version");
    }

    std::fprintf(stderr, "nebula_settings_row_abi_tests: %s\n", ok ? "every case holds" : "FAILED");
    return ok ? 0 : 1;
}