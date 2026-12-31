// Host-side stand-in for NebulaSettingsMenu fillTexts/placeRows/placeRowButtons over the real General and
// in-game Audio row lists. The previous publish tests only checked host flags; they walked audio_page()
// (the launcher list), never the indexed in-game Audio count, and never laid chips against the list clip.
#include "galaxy/render_api.h"
#include "galaxy/runtime_settings.h"
#include "galaxy/ui/native_settings_row_bridge.h"
#include "galaxy/ui/settings_general_page.h"
#include "galaxy/ui/settings_ingame_audio_rows.h"
#include "galaxy/ui/settings_model.h"
#include "Game/Screen/NebulaModsPage.hpp"
#include "Game/Screen/NebulaRowButtons.hpp"
#include "Game/Screen/NebulaSettingsLayout.hpp"
#include "Game/Screen/NebulaSettingsRowButtonsParse.hpp"
#include <nebula_game_api.h>

#include <cstdio>
#include <string>
#include <vector>

namespace {
using galaxy::RuntimeSettings;
using galaxy::render::NativeSettingsViewRow;
using galaxy::ui::InGameAudioRow;
using galaxy::ui::SettingsRow;
using galaxy::ui::general_page;
using galaxy::ui::ingame_audio_heading;
using galaxy::ui::ingame_audio_is_button_row;
using galaxy::ui::ingame_audio_is_volume_row;
using galaxy::ui::ingame_audio_rows;
using galaxy::ui::ingame_indexed_row_count;
using galaxy::ui::kInGameAudioRowCount;
using galaxy::ui::kInGameAudioTab;
using galaxy::ui::native_settings_view_row_from_settings_row;
using galaxy::ui::native_settings_view_row_host_flags;

int sFailures = 0;

bool expect(bool ok, const char* what) {
    if (!ok) {
        ++sFailures;
        std::fprintf(stderr, "settings_menu_layout_harness_tests: %s\n", what);
    }
    return ok;
}

class GeneralHost final : public galaxy::ui::GeneralPageHost {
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
};

struct HostRow {
    std::string label;
    std::string value;
    bool heading = false;
    bool buttons = false;
    bool changes = true;
};

struct Pane {
    std::string label;
    std::string value;
    int buttonCount = 0;
    bool labelLaid = false;
};

struct LaidRow {
    std::string label;
    std::string value;
    bool heading = false;
    bool buttons = false;
    std::vector<std::string> words;
};

LaidRow fill_row(const HostRow& host) {
    LaidRow row;
    row.label = host.label;
    row.value = host.value;
    row.heading = host.heading;
    row.buttons = host.buttons;
    if (!host.buttons || host.value.empty()) {
        return row;
    }
    const char* pWord = host.value.c_str();
    while (*pWord != 0) {
        const char* pEnd = pWord;
        while (*pEnd != 0 && *pEnd != '|') {
            ++pEnd;
        }
        row.words.emplace_back(pWord, pEnd);
        pWord = *pEnd == '|' ? pEnd + 1 : pEnd;
    }
    return row;
}

// 16:9 settings window with the inspector open, matching NebulaSettingsScreen::arrange.
struct Layout {
    float left = 0.0f;
    float listRight = 0.0f;
    float contentRight = 0.0f;
    float clipRight = 0.0f;
};

Layout inspector_layout() {
    constexpr float kScreenWidth = 810.0f;
    constexpr float kMaxWidth = 900.0f;
    constexpr float kInspectorWidthFrac = 0.38f;
    constexpr float kInspectorGap = 12.0f;
    Layout layout;
    float panelWidth = kScreenWidth - NebulaSettingsLayout::cMargin * 2.0f;
    if (panelWidth > kMaxWidth) {
        panelWidth = kMaxWidth;
    }
    layout.left = -panelWidth * 0.5f + NebulaSettingsLayout::cPadX;
    layout.contentRight = panelWidth * 0.5f - NebulaSettingsLayout::cPadX;
    const float contentWidth = layout.contentRight - layout.left;
    const float inspectorW = contentWidth * kInspectorWidthFrac;
    layout.listRight = layout.contentRight - inspectorW - kInspectorGap;
    layout.clipRight = NebulaModsPage::listClipRight(true, layout.listRight, layout.contentRight, false);
    return layout;
}

bool chips_visible(const LaidRow& row, const Layout& layout, float anchorRight) {
    if (!row.buttons) {
        return true;
    }
    float x = NebulaRowButtons::rowButtonsAnchor(anchorRight, NebulaSettingsLayout::cRowCardInset);
    for (std::size_t i = row.words.size(); i > 0; --i) {
        const float word = 24.0f + 8.0f * static_cast<float>(row.words[i - 1].size());
        const float width = NebulaRowButtons::width(word);
        x -= width * 0.5f;
        if (!NebulaRowButtons::chipInsideClip(x, width, layout.clipRight)) {
            return false;
        }
        x -= width * 0.5f + NebulaRowButtons::cGap;
    }
    return true;
}

bool has_arrows(const HostRow& row) {
    return row.changes && !row.heading && !row.buttons;
}

// fillTexts over a reused pane pool: skipUnchangedRow must not leave a slot without the host label.
bool fill_texts(std::vector<Pane>& panes, const std::vector<HostRow>& host, unsigned page, const std::vector<HostRow>* shown,
                unsigned shownPage) {
    if (panes.size() < host.size()) {
        panes.resize(host.size());
    }
    bool ok = true;
    for (std::size_t i = 0; i < host.size(); ++i) {
        Pane& pane = panes[i];
        const HostRow& row = host[i];
        const bool samePage = shown != nullptr && page == shownPage;
        const bool sameIndex = shown != nullptr && i < shown->size();
        const bool sameData = sameIndex && (*shown)[i].label == row.label && (*shown)[i].value == row.value &&
                              (*shown)[i].buttons == row.buttons && (*shown)[i].heading == row.heading;
        const bool skip = NebulaSettingsRowButtonsParse::skipUnchangedRow(
            true, samePage, true, sameIndex, sameData, row.buttons, pane.buttonCount, row.value.c_str(), pane.labelLaid);
        if (skip) {
            ok &= expect(pane.labelLaid, "skipUnchangedRow only keeps a laid label");
            ok &= expect(pane.label == row.label, "skipped pane still shows the host label");
            continue;
        }
        pane.label = row.label;
        pane.value = row.value;
        pane.labelLaid = true;
        pane.buttonCount = 0;
        if (row.buttons) {
            pane.buttonCount = static_cast<int>(NebulaSettingsRowButtonsParse::countWords(row.value.c_str()));
        }
        if (!row.heading) {
            ok &= expect(!pane.label.empty(), "fillTexts laid a non-heading label");
        }
        if (row.buttons) {
            ok &= expect(pane.buttonCount > 0, "fillTexts laid button words");
        }
    }
    return ok;
}

bool check_laid_page(const char* page_name, const std::vector<LaidRow>& rows, const Layout& layout) {
    bool ok = expect(!rows.empty(), "page has rows");
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const LaidRow& row = rows[i];
        bool row_ok = true;
        if (!row.heading) {
            row_ok &= expect(!row.label.empty(), "non-heading row has a label");
        }
        if (row.buttons) {
            row_ok &= expect(!row.words.empty(), "button row laid at least one chip");
            row_ok &= expect(chips_visible(row, layout, layout.listRight),
                             "button chips sit inside the list clip when anchored to listRight");
            row_ok &= expect(!chips_visible(row, layout, layout.contentRight),
                             "anchoring chips to the panel right edge clips them behind the inspector");
        }
        if (!row_ok) {
            std::fprintf(stderr, "settings_menu_layout_harness_tests: %s row %zu \"%s\" value \"%s\" buttons=%d words=%zu\n",
                         page_name, i, row.label.c_str(), row.value.c_str(), row.buttons ? 1 : 0, row.words.size());
        }
        ok &= row_ok;
    }
    return ok;
}

std::vector<HostRow> publish_audio(unsigned count) {
    std::vector<HostRow> rows;
    rows.reserve(count);
    const std::vector<InGameAudioRow> real = ingame_audio_rows();
    for (unsigned i = 0; i < count; ++i) {
        HostRow row;
        if (i < real.size()) {
            row.label = real[i].label;
            row.value = real[i].value;
            row.buttons = real[i].buttons;
            row.heading = real[i].heading;
        }
        rows.push_back(std::move(row));
    }
    return rows;
}

}  // namespace

int main() {
    bool ok = true;
    const Layout layout = inspector_layout();
    ok &= expect(layout.listRight < layout.contentRight, "inspector layout splits list and panel");
    ok &= expect(layout.clipRight < layout.contentRight, "list clip ends before the panel right edge");
    ok &= expect(layout.clipRight > layout.listRight, "list clip includes the list card inset");

    RuntimeSettings runtime;
    RuntimeSettings draft = runtime;
    draft.debug_mode = true;
    GeneralHost host;
    const std::vector<SettingsRow> general = general_page(runtime, draft, host);
    std::vector<HostRow> generalHost;
    std::vector<LaidRow> generalLaid;
    bool sawPreview = false;
    unsigned previewButtons = 0;
    for (const SettingsRow& model : general) {
        NativeSettingsViewRow view;
        native_settings_view_row_from_settings_row(view, model);
        const std::uint32_t flags = native_settings_view_row_host_flags(view);
        HostRow published;
        published.label = view.label;
        published.value = view.value;
        published.heading = (flags & NEBULA_SETTINGS_ROW_HEADING) != 0;
        published.buttons = (flags & NEBULA_SETTINGS_ROW_BUTTONS) != 0;
        published.changes = (flags & NEBULA_SETTINGS_ROW_CHANGES) != 0;
        generalHost.push_back(published);
        generalLaid.push_back(fill_row(published));
        if (published.heading && view.label.find("PREVIEW RECORDING") != std::string::npos) {
            sawPreview = true;
            continue;
        }
        if (sawPreview && !published.heading && model.key.rfind("preview:", 0) == 0) {
            ok &= expect(published.buttons, "preview recording row publishes BUTTONS");
            ok &= expect(NebulaSettingsRowButtonsParse::countWords(view.value.c_str()) == 3u,
                         "preview recording row publishes three button words");
            ++previewButtons;
        }
        if (sawPreview && published.heading) {
            sawPreview = false;
        }
    }
    ok &= expect(previewButtons == 7u, "debug General page has seven preview recording button rows");
    ok &= expect(general.size() > kInGameAudioRowCount, "General page is longer than the in-game Audio list");
    ok &= check_laid_page("general(debug)", generalLaid, layout);

    const unsigned audioCount = ingame_indexed_row_count(kInGameAudioTab, static_cast<unsigned>(general.size()));
    ok &= expect(audioCount == kInGameAudioRowCount, "in-game Audio row count is MASTER through AUDIO DEFAULTS");
    ok &= expect(audioCount != static_cast<unsigned>(general.size()),
                 "in-game Audio row count is not a Controls/General-sized list");
    const std::vector<HostRow> audioHost = publish_audio(audioCount);
    std::vector<LaidRow> audioLaid;
    for (unsigned i = 0; i < audioHost.size(); ++i) {
        audioLaid.push_back(fill_row(audioHost[i]));
        ok &= expect(!audioHost[i].label.empty(), "in-game Audio row has a label");
        ok &= expect(!ingame_audio_heading(i), "indexed Audio has no heading rows");
        if (ingame_audio_is_volume_row(i)) {
            ok &= expect(!audioHost[i].buttons, "volume rows are sliders, not button rows");
        }
    }
    ok &= expect(audioLaid.back().label == "AUDIO DEFAULTS", "last in-game Audio row is AUDIO DEFAULTS");
    ok &= expect(audioLaid.back().buttons && audioLaid.back().words.size() == 1u, "AUDIO DEFAULTS is a one-button row");
    ok &= expect(ingame_audio_is_button_row(static_cast<unsigned>(audioLaid.size() - 1u)), "AUDIO DEFAULTS is the reset button");
    ok &= check_laid_page("audio(in-game)", audioLaid, layout);

    // The Audio screenshot: a Controls-sized publish leaves blank CHANGES rows after AUDIO DEFAULTS.
    const std::vector<HostRow> overflow = publish_audio(static_cast<unsigned>(general.size()));
    ok &= expect(overflow.size() > kInGameAudioRowCount, "overflow publish is longer than the real Audio list");
    unsigned blankArrows = 0;
    for (std::size_t i = kInGameAudioRowCount; i < overflow.size(); ++i) {
        ok &= expect(overflow[i].label.empty(), "overflow Audio row has no label");
        ok &= expect(has_arrows(overflow[i]), "overflow Audio row still draws arrows");
        ++blankArrows;
    }
    ok &= expect(blankArrows > 0u, "Controls-sized Audio publish produces the blank arrow rows");

    std::vector<Pane> panes;
    ok &= fill_texts(panes, generalHost, 4u, nullptr, 0u);
    ok &= fill_texts(panes, audioHost, kInGameAudioTab, &generalHost, 4u);
    for (std::size_t i = 0; i < audioHost.size(); ++i) {
        ok &= expect(panes[i].label == audioHost[i].label, "page switch General to Audio relaid every Audio label");
    }
    ok &= fill_texts(panes, generalHost, 4u, &audioHost, kInGameAudioTab);
    for (std::size_t i = 0; i < generalHost.size(); ++i) {
        if (!generalHost[i].heading) {
            ok &= expect(panes[i].label == generalHost[i].label, "page switch Audio to General relaid every General label");
        }
    }
    std::vector<Pane> audioPanes;
    ok &= fill_texts(audioPanes, audioHost, kInGameAudioTab, nullptr, 0u);
    for (std::size_t i = 0; i < audioHost.size(); ++i) {
        ok &= expect(audioPanes[i].label == audioHost[i].label, "Audio pane label matches the host row");
        if (audioHost[i].buttons) {
            ok &= expect(audioPanes[i].buttonCount == 1, "AUDIO DEFAULTS pane laid its RESET chip");
        }
    }
    std::vector<Pane> previewPanes;
    ok &= fill_texts(previewPanes, generalHost, 4u, nullptr, 0u);
    unsigned laidPreview = 0;
    bool inPreview = false;
    for (std::size_t i = 0; i < generalHost.size(); ++i) {
        if (generalHost[i].heading && generalHost[i].label.find("PREVIEW RECORDING") != std::string::npos) {
            inPreview = true;
            continue;
        }
        if (inPreview && generalHost[i].heading) {
            break;
        }
        if (inPreview && generalHost[i].buttons) {
            ok &= expect(previewPanes[i].buttonCount == 3, "preview recording pane laid OFF|ON|ERASE");
            ok &= expect(previewPanes[i].label == generalHost[i].label, "preview recording pane kept its label");
            ++laidPreview;
        }
    }
    ok &= expect(laidPreview == 7u, "fillTexts laid all seven preview recording button rows");

    std::fprintf(stderr, "settings_menu_layout_harness_tests: %s\n", ok && sFailures == 0 ? "every case holds" : "FAILED");
    return ok && sFailures == 0 ? 0 : 1;
}
