#pragma once

#include <nebula_game_api.h>

class StarPointerLayout;

namespace Ui {
class Pane;
}

namespace NebulaPointerRestPresent {
// Player 1 only: the host is still drawing the rest-fading controller pointer.
bool layoutVisible(s32 padChannel) noexcept;
bool blocksImmediateHide() noexcept;
void applyVisual(StarPointerLayout* pLayout, Ui::Pane* pHandPane, Ui::Pane* pStarPane) noexcept;
void clearVisual(Ui::Pane* pHandPane, Ui::Pane* pStarPane) noexcept;
}  // namespace NebulaPointerRestPresent