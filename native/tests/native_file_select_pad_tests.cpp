// File select Back/Settings pad hints and corner routing (NebulaFileSelectPad.hpp).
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
    ok = expect(NebulaFileSelectPad::kPadHintGlyphBack == '1', "Back corner uses scheme B glyph tag");
    ok = expect(NebulaFileSelectPad::kPadHintGlyphSettings == 'H', "Settings corner uses scheme + glyph tag");
    ok = expect(NebulaFileSelectPad::padHintGlyphForCorner(false) == NebulaFileSelectPad::kPadHintGlyphBack,
                "padHintGlyphForCorner(false) is B");
    ok = expect(NebulaFileSelectPad::padHintGlyphForCorner(true) == NebulaFileSelectPad::kPadHintGlyphSettings,
                "padHintGlyphForCorner(true) is +");
    return ok;
}

bool test_corner_pick_on_down() {
    bool ok = true;
    ok = expect(!NebulaFileSelectPad::pickSettingsCornerOnDown(10.0f, 20.0f), "left-of-centre file aims at Back");
    ok = expect(NebulaFileSelectPad::pickSettingsCornerOnDown(30.0f, 20.0f), "right-of-centre file aims at Settings");
    ok = expect(!NebulaFileSelectPad::pickSettingsCornerOnDown(20.0f, 20.0f), "centre file aims at Back");
    return ok;
}

bool test_hint_label_picture_tag_index() {
    bool ok = true;
    const char quitGlyph = NebulaFileSelectPad::padHintGlyphForCorner(false);
    const char settingsGlyph = NebulaFileSelectPad::padHintGlyphForCorner(true);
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