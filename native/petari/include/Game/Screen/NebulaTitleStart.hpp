#pragma once

#include "Game/Screen/NebulaIcons.hpp"
#include "Game/Util/MessageTag.hpp"
#include "Game/Util/TextRunBuffer.hpp"

class SimpleLayout;
struct TextRuns;

namespace NebulaTitleStart {
    // MessageTagGroup_Picture tag for NebulaIcons::keyCode (CustomTagProcessor adds '0' for PictureFont).
    inline u16 pictureTagForKeyIcon(u16 key_code) {
        return static_cast< u16 >(key_code - static_cast< u16 >('0'));
    }

    // Space-key icon in the title prompt, or "SPACE" when icons are unavailable.
    inline void appendSpaceKeyIcon(TextRunBuffer* prompt, u16 key_code) {
        if (key_code != 0u) {
            prompt->addTag(MessageTagGroup_Picture, pictureTagForKeyIcon(key_code), nullptr, 0);
        } else {
            prompt->addCode(u'S');
            prompt->addCode(u'P');
            prompt->addCode(u'A');
            prompt->addCode(u'C');
            prompt->addCode(u'E');
        }
    }
    // Press start prompt and chord for the title (L1+R1 on a controller, Space on keyboard).
    bool prefersKeyboardPrompt();
    void refreshPressStartLayout(SimpleLayout* press_start);
    bool isStartPressed(u32* previous_chord);
    u32 readChord();

    void makeShoulderPrompt(TextRunBuffer* prompt, const TextRuns& text);
    void makeSpacePrompt(TextRunBuffer* prompt, const TextRuns& text);
};  // namespace NebulaTitleStart