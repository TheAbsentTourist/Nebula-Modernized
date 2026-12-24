#pragma once

class FileSelector;
class NebulaFileSelectButton;

// File select controller helpers: corner Quit/Settings pad shortcuts, focus wiring for the orbiting
// planet save slots, and hiding the pointer-move banner while navigating with a pad.
namespace NebulaFileSelectPad {
constexpr char kPadHintGlyphQuit = '1';      // scheme-aware B button picture tag (MessageTagGroup_Picture)
constexpr char kPadHintGlyphSettings = 'H';  // scheme-aware + / Start picture tag

inline char padHintGlyphForSettings(bool isSettings) {
    return isSettings ? kPadHintGlyphSettings : kPadHintGlyphQuit;
}

// Down from a save slot toward the bottom corners: Settings when the slot is right of the slots' horizontal centre,
// else Quit.
inline bool pickSettingsCornerOnDown(float candidateScreenX, float slotsCentreScreenX) {
    return candidateScreenX > slotsCentreScreenX;
}

bool hidePointerMoveBanner();

void offerCornerButtons(NebulaFileSelectButton* pQuit, NebulaFileSelectButton* pSettings);
void updateMenuFocus(FileSelector* pSelector, bool isChoosing);
void handlePadShortcuts(FileSelector* pSelector, bool isChoosing);
};  // namespace NebulaFileSelectPad