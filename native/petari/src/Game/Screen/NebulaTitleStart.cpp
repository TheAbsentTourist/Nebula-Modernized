#include "Game/Screen/NebulaTitleStart.hpp"

#include "Game/Screen/NebulaFileSelectPad.hpp"
#include "Game/Screen/NebulaIcons.hpp"
#include "Game/Screen/SimpleLayout.hpp"
#include "Game/Screen/NebulaUi.hpp"
#include "Game/System/NebulaHost.hpp"
#include "Game/Util/MessageTag.hpp"
#include "Game/Util/TextRunBuffer.hpp"
#include "Game/Util/LayoutUtil.hpp"
#include <Game/Ui/TextBox.hpp>
#include <nebula_game_api.h>
#include "galaxy/main_menu.h"

namespace {
    bool keyboardLed() {
        const s32 mode = NebulaHost::option(NEBULA_OPTION_INPUT_MODE);
        if (mode == NEBULA_INPUT_MODE_KEYBOARD_MOUSE) {
            return true;
        }
        if (mode == NEBULA_INPUT_MODE_CONTROLLER || mode == NEBULA_INPUT_MODE_WII_REMOTE) {
            return false;
        }
        return !NebulaFileSelectPad::hidePointerMoveBanner();
    }

    void growPromptRoom(LayoutActor* layout, const char* pane_name, u32 length) {
        Ui::TextBox* text_box = Ui::PaneCast< Ui::TextBox >(MR::getPane(layout, pane_name));
        if (text_box != nullptr) {
            text_box->GrowTextRoom(length);
        }
    }

    void applyPrompt(SimpleLayout* press_start, const TextRuns& prompt) {
        MR::Text16 plain;
        const u32 length = MR::getPlainText(plain, prompt);
        growPromptRoom(press_start, "TxtStart", length);
        growPromptRoom(press_start, "ShaStart", length);
        MR::setTextBoxMessageRecursive(press_start, "PressAB", prompt);
    }

    // Picture font codes for the ten game button icon slots (NebulaIcons.cpp).
    const u16 cIconCodes[NEBULA_BUTTON_ICONS] = {0x30, 0x31, 0x32, 0x49, 0x35, 0x36, 0x48, 0x47, 0x46, 0x43};

    s32 shoulderIconSlot(bool right) {
        NebulaButtonIcons icons{};
        NebulaHost::buttonIcons(&icons);
        const u8 want_place = right ? 1u : 0u;
        for (s32 i = 0; i < NEBULA_BUTTON_ICONS; i++) {
            if (icons.glyphs[i] == NEBULA_ICON_SHOULDER && icons.places[i] == want_place) {
                return i;
            }
        }
        return -1;
    }

    void appendShoulderFallback(TextRunBuffer* prompt, bool right) {
        NebulaButtonIcons icons{};
        NebulaHost::buttonIcons(&icons);
        s32 family = 2;
        if (icons.style == NEBULA_ICON_STYLE_XBOX) {
            family = 0;
        } else if (icons.style == NEBULA_ICON_STYLE_NINTENDO) {
            family = 1;
        }
        static const char cShoulders[3][2][4] = {{"LB", "RB"}, {"L", "R"}, {"L1", "R1"}};
        const char* pWord = cShoulders[family][right ? 1 : 0];
        for (; *pWord != '\0'; pWord++) {
            prompt->addCode(static_cast< char32_t >(*pWord));
        }
    }

    void addShoulderTag(TextRunBuffer* prompt, bool right) {
        const s32 slot = shoulderIconSlot(right);
        if (slot >= 0) {
            prompt->addTag(MessageTagGroup_Picture, static_cast< u16 >(cIconCodes[slot] - '0'), nullptr, 0);
        } else {
            appendShoulderFallback(prompt, right);
        }
    }

    void walkReplaceSquares(TextRunBuffer* prompt, const TextRuns& text, bool shoulders) {
        prompt->clear();
        u32 square = 0;
        for (u32 run = 0; run < text.mRunNum; run++) {
            const MessageRun& r_run = text.mRuns[run];
            if (r_run.mKind != MessageRunKind_Text) {
                prompt->addRecord(text, text.getTag(r_run));
                continue;
            }
            for (u32 i = 0; i < r_run.mCount; i++) {
                const char32_t code = text.getText(r_run)[i];
                if (code == U'■') {
                    if (shoulders) {
                        addShoulderTag(prompt, square != 0);
                    } else {
                        const u16 key_code = NebulaIcons::keyCode(NEBULA_KEY_SPACE);
                        if (key_code != 0u) {
                            prompt->addCode(key_code);
                        } else {
                            prompt->addCode(u'S');
                            prompt->addCode(u'P');
                            prompt->addCode(u'A');
                            prompt->addCode(u'C');
                            prompt->addCode(u'E');
                        }
                    }
                    square++;
                } else {
                    prompt->addCode(code);
                }
            }
        }
    }
};  // namespace

namespace NebulaTitleStart {
bool prefersKeyboardPrompt() {
    return keyboardLed();
}

void makeShoulderPrompt(TextRunBuffer* prompt, const TextRuns& text) {
    NebulaIcons::update();
    walkReplaceSquares(prompt, text, true);
}

void makeSpacePrompt(TextRunBuffer* prompt, const TextRuns& text) {
    NebulaIcons::update();
    walkReplaceSquares(prompt, text, false);
}

void refreshPressStartLayout(SimpleLayout* press_start) {
    MR::Text16 source;
    TextRunBuffer prompt;
    if (prefersKeyboardPrompt()) {
        NebulaUi::getText(source, "PressSpaceStart");
        TextRunBuffer source_runs;
        source_runs.addUnits(source.c_str());
        makeSpacePrompt(&prompt, source_runs.view());
    } else {
        NebulaUi::getText(source, "PressL1R1Start");
        TextRunBuffer source_runs;
        source_runs.addUnits(source.c_str());
        makeShoulderPrompt(&prompt, source_runs.view());
    }
    applyPrompt(press_start, prompt.view());
}

u32 readChord() {
    return NebulaHost::titleStartChord();
}

bool isStartPressed(u32* previous_chord) {
    const u32 chord = readChord();
    const u32 before = previous_chord != nullptr ? *previous_chord : 0u;
    const bool pressed = galaxy::main_menu::title_start_pressed(chord, before, prefersKeyboardPrompt());
    if (previous_chord != nullptr) {
        *previous_chord = chord;
    }
    return pressed;
}
};  // namespace NebulaTitleStart