#pragma once

#include "Game/Screen/NebulaFileSelectLayout.hpp"

class FileSelector;
class NebulaFileSelectButton;

namespace NebulaFileSelectPad {
// Hide the "Move the pointer to select." frame while the player navigates with a controller here.
bool hidePointerMoveBanner();

void offerCornerButtons(NebulaFileSelectButton* pQuit, NebulaFileSelectButton* pSettings);
void applyOrderedSlotNavigation(FileSelector* pSelector);
void handlePadShortcuts(FileSelector* pSelector);
};  // namespace NebulaFileSelectPad