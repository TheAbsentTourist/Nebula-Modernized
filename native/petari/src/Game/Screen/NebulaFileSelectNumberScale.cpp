#include "Game/Screen/NebulaFileSelectNumberScale.hpp"

#include "Game/Screen/LayoutActor.hpp"
#include "Game/Ui/Pane.hpp"
#include "Game/Util/LayoutUtil.hpp"

namespace NebulaFileSelectNumberScale {
namespace {

void multiplyPaneUniformScale(Ui::Pane* pPane, f32 factor) {
    if (pPane == nullptr) {
        return;
    }

    pPane->mScale.x *= factor;
    pPane->mScale.y *= factor;
}

}  // namespace

void applyBadgeScaleAfterAnim(LayoutActor* pActor) {
    // FileSelectItem::setTrans moves the root pane's translation only (LayoutActor::setTrans /
    // setRootTranslation). Scale the badge through the content pane when present so the anchor above each
    // planet stays fixed; otherwise scale at the root.
    Ui::Pane* pBadge = MR::getPane(pActor, "FileNumber");
    if (pBadge == nullptr) {
        pBadge = MR::getRootPane(pActor);
    }

    multiplyPaneUniformScale(pBadge, kFileSelectNumberScale);
}

};  // namespace NebulaFileSelectNumberScale