// File select Quit/Settings pad hints and corner routing (NebulaFileSelectPad.hpp).
#include "Game/Screen/NebulaFileSelectPad.hpp"

#include <cstdio>

namespace {
bool expect(bool value, const char* message) {
    if (!value) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        return false;
    }
    return true;
}

bool test_pad_hint_glyphs() {
    bool ok = true;
    ok = expect(NebulaFileSelectPad::kPadHintGlyphQuit == '1', "Quit corner uses scheme B glyph tag");
    ok = expect(NebulaFileSelectPad::kPadHintGlyphSettings == 'H', "Settings corner uses scheme + glyph tag");
    ok = expect(NebulaFileSelectPad::padHintGlyphForSettings(false) == NebulaFileSelectPad::kPadHintGlyphQuit,
                "padHintGlyphForSettings(false) is B");
    ok = expect(NebulaFileSelectPad::padHintGlyphForSettings(true) == NebulaFileSelectPad::kPadHintGlyphSettings,
                "padHintGlyphForSettings(true) is +");
    return ok;
}

bool test_corner_pick_on_down() {
    bool ok = true;
    ok = expect(!NebulaFileSelectPad::pickSettingsCornerOnDown(10.0f, 20.0f), "left-of-centre file aims at Quit");
    ok = expect(NebulaFileSelectPad::pickSettingsCornerOnDown(30.0f, 20.0f), "right-of-centre file aims at Settings");
    ok = expect(!NebulaFileSelectPad::pickSettingsCornerOnDown(20.0f, 20.0f), "centre file aims at Quit");
    return ok;
}

bool test_hint_label_picture_tag_index() {
    bool ok = true;
    const char quitGlyph = NebulaFileSelectPad::padHintGlyphForSettings(false);
    const char settingsGlyph = NebulaFileSelectPad::padHintGlyphForSettings(true);
    ok = expect(static_cast< unsigned >(quitGlyph - '0') == 1u, "B glyph maps to picture tag 1");
    ok = expect(static_cast< unsigned >(settingsGlyph - '0') == static_cast< unsigned >('H' - '0'),
                "+ glyph maps to the picture font's Plus tag ('H' - '0')");
    return ok;
}
}  // namespace

int main() {
    if (!test_pad_hint_glyphs() || !test_corner_pick_on_down() || !test_hint_label_picture_tag_index()) {
        return 1;
    }
    std::fprintf(stdout, "native_file_select_pad_tests passed\n");
    return 0;
}