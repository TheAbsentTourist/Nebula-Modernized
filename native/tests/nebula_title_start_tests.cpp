// Title screen keyboard prompt: Space uses PictureFont via MessageTagGroup_Picture.
#include "Game/Screen/NebulaIcons.hpp"
#include "Game/Screen/NebulaTitleStart.hpp"
#include "Game/Util/MessageTag.hpp"
#include "Game/Util/TextRunBuffer.hpp"

#include <cstdio>
#include <nebula_game_api.h>

namespace {
bool expect(bool value, const char* message) {
    if (!value) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        return false;
    }
    return true;
}

bool test_space_key_picture_tag_matches_picture_font_code() {
    const u16 key_code = static_cast< u16 >(NebulaIcons::cKeyCodeFirst + NEBULA_KEY_SPACE);
    const u16 tag = NebulaTitleStart::pictureTagForKeyIcon(key_code);
    const char32_t picture_font_code = static_cast< char32_t >(tag + u'0');
    return expect(tag == static_cast< u16 >(key_code - static_cast< u16 >('0')),
                   "picture tag is key code minus '0'") &&
           expect(picture_font_code == static_cast< char32_t >(key_code),
                  "tag plus '0' is the PictureFont codepoint (not a message-font character)");
}

bool test_append_space_key_icon_uses_picture_tag() {
    TextRunBuffer prompt;
    const u16 key_code = static_cast< u16 >(NebulaIcons::cKeyCodeFirst + NEBULA_KEY_SPACE);
    NebulaTitleStart::appendSpaceKeyIcon(&prompt, key_code);
    const TextRuns runs = prompt.view();
    bool ok = expect(runs.mRunNum == 1, "one run for the key icon");
    if (!ok) {
        return false;
    }
    const MessageRun& run = runs.mRuns[0];
    ok = expect(run.mKind == MessageRunKind_Tag, "key icon is a tag run");
    if (!ok) {
        return false;
    }
    const MessageTagRecord& tag = runs.getTag(run);
    ok = expect(tag.mGroup == MessageTagGroup_Picture, "MessageTagGroup_Picture");
    ok = expect(tag.mTag == NebulaTitleStart::pictureTagForKeyIcon(key_code), "picture tag value") && ok;
    return ok;
}

bool test_append_space_key_fallback_is_plain_text() {
    TextRunBuffer prompt;
    NebulaTitleStart::appendSpaceKeyIcon(&prompt, 0u);
    const TextRuns runs = prompt.view();
    bool ok = expect(runs.mRunNum == 1, "one text run for fallback");
    if (!ok) {
        return false;
    }
    ok = expect(runs.mRuns[0].mKind == MessageRunKind_Text, "fallback is plain text");
    if (!ok) {
        return false;
    }
    const char32_t* text = runs.getText(runs.mRuns[0]);
  ok = expect(runs.mRuns[0].mCount == 5, "SPACE is five letters") && ok;
    ok = expect(text[0] == u'S' && text[1] == u'P' && text[2] == u'A' && text[3] == u'C' && text[4] == u'E', "SPACE letters") && ok;
    return ok;
}
}  // namespace

int main() {
    if (!test_space_key_picture_tag_matches_picture_font_code() || !test_append_space_key_icon_uses_picture_tag() ||
        !test_append_space_key_fallback_is_plain_text()) {
        return 1;
    }
    std::fprintf(stdout, "nebula_title_start_tests passed\n");
    return 0;
}