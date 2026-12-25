#pragma once

class SimpleLayout;
class TextRunBuffer;
struct TextRuns;

namespace NebulaTitleStart {
    // Press start prompt and chord for the title (L1+R1 on a controller, Space on keyboard).
    bool prefersKeyboardPrompt();
    void refreshPressStartLayout(SimpleLayout* press_start);
    bool isStartPressed(u32* previous_chord);
    u32 readChord();

    void makeShoulderPrompt(TextRunBuffer* prompt, const TextRuns& text);
    void makeSpacePrompt(TextRunBuffer* prompt, const TextRuns& text);
};  // namespace NebulaTitleStart