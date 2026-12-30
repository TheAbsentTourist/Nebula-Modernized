// Host settings_view row marshalling must match what the game menu reads from rows[i].
#include "galaxy/render_api.h"
#include "galaxy/runtime_settings.h"
#include "galaxy/ui/native_settings_row_bridge.h"
#include "galaxy/ui/settings_general_page.h"
#include "galaxy/ui/settings_model.h"
#include <nebula_game_api.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {
using galaxy::RuntimeSettings;
using galaxy::render::NativeSettingsViewRow;
using galaxy::ui::SettingsRow;
using galaxy::ui::general_page;
using galaxy::ui::native_settings_view_row_from_settings_row;
using galaxy::ui::native_settings_view_row_host_flags;

bool expect(const bool ok, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "native_settings_row_host_abi_tests: %s\n", what);
    }
    return ok;
}

struct StoredRow {
    std::string label;
    std::string value;
    std::string mii;
    std::uint32_t flags = 0u;
    std::uint16_t slider_steps = 0u;
    std::uint16_t slider_at = 0u;
    std::uint16_t button_recorded_mask = 0u;
};

NebulaSettingsRow published_row(const StoredRow& row) {
    return NebulaSettingsRow{row.label.c_str(), row.value.c_str(), row.flags, row.slider_steps, row.slider_at,
                             row.mii.c_str(),     nullptr,           0u,        0u,               row.button_recorded_mask};
}

const NebulaSettingsRow* row_at(const NebulaSettingsRow* rows, const std::size_t index) {
    const auto* const bytes = reinterpret_cast<const unsigned char*>(rows);
    return reinterpret_cast<const NebulaSettingsRow*>(bytes + index * sizeof(NebulaSettingsRow));
}

}  // namespace

int main() {
    bool ok = true;

    ok &= expect(sizeof(NebulaSettingsRow) == 48u, "NebulaSettingsRow is 48 bytes on this target");
    ok &= expect(NEBULA_SETTINGS_ROW_BUTTONS == 32u, "BUTTONS flag value");

    class Host final : public galaxy::ui::GeneralPageHost {
    public:
        galaxy::ui::GeneralPageState query(const RuntimeSettings&) const override { return {}; }
        void act(galaxy::ui::GeneralPageAction) const override {}
        void record_input_script(const galaxy::ui::preview_recorder::ClipTarget&) const override {}
        void arm_preview_erase_confirm(const std::string_view) const override {}
        void commit_preview_erase() const override {}
        void cancel_preview_erase() const override {}
        void arm_cutscene_local_upscale_confirm() const override {}
        void cancel_cutscene_local_upscale_confirm() const override {}
        void step_import_target(unsigned, int) const override {}
    } host;

    RuntimeSettings saved;
    saved.debug_mode = false;
    RuntimeSettings draft = saved;
    draft.debug_mode = true;

    const std::vector<SettingsRow> model = general_page(saved, draft, host);
    std::vector<StoredRow> stored;
    stored.reserve(model.size());
    for (const SettingsRow& row : model) {
        if (row.key.size() <= galaxy::ui::kNativeSettingsPreviewRowKeyPrefix.size()) {
            continue;
        }
        if (row.key.compare(0, galaxy::ui::kNativeSettingsPreviewRowKeyPrefix.size(),
                            galaxy::ui::kNativeSettingsPreviewRowKeyPrefix) != 0) {
            continue;
        }
        NativeSettingsViewRow view_row;
        native_settings_view_row_from_settings_row(view_row, row);
        StoredRow out;
        out.label = view_row.label;
        out.value = view_row.value;
        out.mii = view_row.mii;
        out.flags = native_settings_view_row_host_flags(view_row);
        out.button_recorded_mask = view_row.button_recorded_mask;
        stored.push_back(std::move(out));
    }

    ok &= expect(stored.size() == 7u, "seven preview rows are marshalled");

    std::vector<NebulaSettingsRow> abi_rows;
    abi_rows.reserve(stored.size());
    for (const StoredRow& row : stored) {
        abi_rows.push_back(published_row(row));
    }

    for (std::size_t i = 0; i < stored.size(); ++i) {
        const NebulaSettingsRow* const game_view = row_at(abi_rows.data(), i);
        ok &= expect(game_view->flags == stored[i].flags, "game indexing reads the same flags the host published");
        ok &= expect((game_view->flags & NEBULA_SETTINGS_ROW_BUTTONS) != 0u, "preview row keeps BUTTONS in the ABI view");
        ok &= expect(game_view->value != nullptr, "preview row value pointer is set");
        ok &= expect(std::strchr(game_view->value, '|') != nullptr, "preview row value keeps pipe-separated buttons");
        ok &= expect(std::strcmp(game_view->value, stored[i].value.c_str()) == 0, "preview row value text matches");
    }

    // Pre-PR #164 rows were 24 bytes (label, value, flags, sliders only): indexing with that stride misreads row 1+.
    if (stored.size() >= 2u) {
        constexpr std::size_t kLegacyRowStride = 24u;
        ok &= expect(kLegacyRowStride < sizeof(NebulaSettingsRow), "legacy stride is smaller than the current ABI row");
        const unsigned char* const row1_true =
            reinterpret_cast<const unsigned char*>(abi_rows.data()) + sizeof(NebulaSettingsRow);
        const unsigned char* const row1_legacy = reinterpret_cast<const unsigned char*>(abi_rows.data()) + kLegacyRowStride;
        ok &= expect(std::memcmp(row1_true, row1_legacy, sizeof(NebulaSettingsRow)) != 0,
                     "legacy stride misindexes row 1 in a host-published array");
        ok &= expect(std::strcmp(row_at(abi_rows.data(), 1u)->value, stored[1].value.c_str()) == 0,
                     "native row stride reads row 1 value correctly");
    }

    std::fprintf(stderr, "native_settings_row_host_abi_tests: %s\n", ok ? "every case holds" : "FAILED");
    return ok ? 0 : 1;
}