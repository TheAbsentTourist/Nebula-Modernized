#pragma once

class StarPointerLayout;

namespace Ui {
class Pane;
}

namespace NebulaPointerRestPresent {
// Player 1 only: host strength is between full and hidden (fade in or out).
bool isFading(s32 padChannel) noexcept;
// Player 1 only: keep the layout alive while the pointer is off-screen during fade-out.
bool layoutVisible(s32 padChannel) noexcept;
void applyVisual(StarPointerLayout* pLayout, Ui::Pane* pHandPane, Ui::Pane* pStarPane) noexcept;
void clearVisual(StarPointerLayout* pLayout, Ui::Pane* pHandPane, Ui::Pane* pStarPane) noexcept;
}  // namespace NebulaPointerRestPresent