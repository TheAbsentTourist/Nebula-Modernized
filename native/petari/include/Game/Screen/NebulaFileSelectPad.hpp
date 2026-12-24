#pragma once

#include "Game/Screen/NebulaFileSelectLayout.hpp"

class FileSelector;
class NebulaFileSelectButton;

namespace NebulaFileSelectPad {
// Hide the "Move the pointer to select." frame while the player navigates with a controller here.
bool hidePointerMoveBanner();

void offerCornerButtons(NebulaFileSelectButton* pQuit, NebulaFileSelectButton* pSettings);
// After file targets are offered: ordered grid navigation, point candidate, corner moves.
void updateMenuFocus(FileSelector* pSelector, bool isChoosing);
void handlePadShortcuts(FileSelector* pSelector, bool isChoosing);
};  // namespace NebulaFileSelectPad