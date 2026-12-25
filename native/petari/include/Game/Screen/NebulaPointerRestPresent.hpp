#pragma once

class StarPointerLayout;

namespace Ui {
class Pane;
}

namespace NebulaPointerRestPresent {
// Player 1 only: the host is still drawing the rest-fading controller pointer.
bool layoutVisible(s32 padChannel) noexcept;
void applyVisual(StarPointerLayout* pLayout, Ui::Pane* pHandPane, Ui::Pane* pStarPane) noexcept;
void clearVisual(StarPointerLayout* pLayout, Ui::Pane* pHandPane, Ui::Pane* pStarPane) noexcept;
}  // namespace NebulaPointerRestPresent