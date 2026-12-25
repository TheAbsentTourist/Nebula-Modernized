#include "Game/Screen/NebulaPointerRestPresent.hpp"

#include "Game/Screen/StarPointerLayout.hpp"
#include "Game/System/NebulaHost.hpp"
#include "Game/Ui/Pane.hpp"
#include "Game/Util/LayoutUtil.hpp"
#include "Game/Util/PlayerInputUtil.hpp"

namespace {
f32 presentScale() noexcept {
    const u32 milli = NebulaHost::option(NEBULA_OPTION_POINTER_REST_PRESENT_MILLI);
    if (milli >= 1000u) {
        return 1.0f;
    }
    return static_cast< f32 >(milli) * 0.001f;
}

void setPanePresent(Ui::Pane* pPane, f32 present) {
    if (pPane == nullptr) {
        return;
    }
    pPane->SetAlpha(present);
    pPane->mScreenScale = present;
    if (present >= 1.0f) {
        pPane->mScreenScale = 1.0f;
    }
}
}  // namespace

namespace NebulaPointerRestPresent {

bool layoutVisible(s32 padChannel) noexcept {
    if (padChannel != PLAYER_1) {
        return false;
    }
    const u32 milli = NebulaHost::option(NEBULA_OPTION_POINTER_REST_PRESENT_MILLI);
    return milli > 0u && milli < 1000u && !MR::isPointerInScreen(padChannel);
}

bool blocksImmediateHide() noexcept {
    return layoutVisible(PLAYER_1);
}

void applyVisual(StarPointerLayout* pLayout, Ui::Pane* pHandPane, Ui::Pane* pStarPane) noexcept {
    const f32 present = presentScale();
    if (present >= 1.0f) {
        clearVisual(pHandPane, pStarPane);
        return;
    }
    if (present <= 0.0f) {
        clearVisual(pHandPane, pStarPane);
        return;
    }
    setPanePresent(pHandPane, present);
    setPanePresent(pStarPane, present);
    if (pLayout != nullptr) {
        Ui::Pane* const pRoot = MR::getRootPane(pLayout);
        setPanePresent(pRoot, present);
    }
}

void clearVisual(Ui::Pane* pHandPane, Ui::Pane* pStarPane) noexcept {
    setPanePresent(pHandPane, 1.0f);
    setPanePresent(pStarPane, 1.0f);
}

}  // namespace NebulaPointerRestPresent