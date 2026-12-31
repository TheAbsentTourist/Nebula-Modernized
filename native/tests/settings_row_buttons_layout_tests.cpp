// Row button chips must be anchored to the list edge so the inspector clip does not hide them.
#include "Game/Screen/NebulaModsPage.hpp"
#include "Game/Screen/NebulaRowButtons.hpp"
#include "Game/Screen/NebulaSettingsLayout.hpp"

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
    const float listRight = 70.0f;
    const float contentRight = 280.0f;
    const float clipRight = NebulaModsPage::listClipRight(true, listRight, contentRight, false);
    const float inset = NebulaSettingsLayout::cRowCardInset;
    const float width = NebulaRowButtons::width(40.0f);

    const float goodAnchor = NebulaRowButtons::rowButtonsAnchor(listRight, inset);
    const float goodCentre = goodAnchor - width * 0.5f;
    expect(NebulaRowButtons::chipInsideClip(goodCentre, width, clipRight),
           "chips anchored to listRight stay inside the inspector list clip");

    const float badAnchor = NebulaRowButtons::rowButtonsAnchor(contentRight, inset);
    const float badCentre = badAnchor - width * 0.5f;
    expect(!NebulaRowButtons::chipInsideClip(badCentre, width, clipRight),
           "chips anchored to the panel right edge fall outside the list clip");

    const float noInspectorClip = NebulaModsPage::listClipRight(false, contentRight, contentRight, false);
    expect(NebulaRowButtons::chipInsideClip(badCentre, width, noInspectorClip),
           "without the inspector the panel edge is the list edge");

    if (sFailures != 0) {
        std::fprintf(stderr, "settings_row_buttons_layout_tests FAILED (%d)\n", sFailures);
        return 1;
    }
    std::puts("settings_row_buttons_layout_tests passed");
    return 0;
}
