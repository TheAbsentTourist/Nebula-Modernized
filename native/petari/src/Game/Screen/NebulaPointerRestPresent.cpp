#include "Game/Screen/NebulaPointerRestPresent.hpp"

#include "Game/Screen/StarPointerLayout.hpp"
#include "Game/System/NebulaHost.hpp"
#include "Game/System/PlayerInputs.hpp"
#include "Game/Ui/Pane.hpp"
#include "Game/Util/StarPointerUtil.hpp"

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
    pPane->mScreenScale = present >= 1.0f ? 1.0f : present;
}

void resetPaneVisual(Ui::Pane* pPane) {
    setPanePresent(pPane, 1.0f);
}
}  // namespace

namespace NebulaPointerRestPresent {

bool isFading(s32 padChannel) noexcept {
    if (padChannel != PLAYER_1) {
        return false;
    }
    const u32 milli = NebulaHost::option(NEBULA_OPTION_POINTER_REST_PRESENT_MILLI);
    return milli > 0u && milli < 1000u;
}

bool layoutVisible(s32 padChannel) noexcept {
    return isFading(padChannel) && !MR::isStarPointerInScreen(padChannel);
}

void applyVisual(StarPointerLayout* /*pLayout*/, Ui::Pane* pHandPane, Ui::Pane* pStarPane) noexcept {
    const f32 present = presentScale();
    if (present >= 1.0f || present <= 0.0f) {
        return;
    }
    setPanePresent(pHandPane, present);
    setPanePresent(pStarPane, present);
}

void clearVisual(StarPointerLayout* /*pLayout*/, Ui::Pane* pHandPane, Ui::Pane* pStarPane) noexcept {
    resetPaneVisual(pHandPane);
    resetPaneVisual(pStarPane);
}

}  // namespace NebulaPointerRestPresent