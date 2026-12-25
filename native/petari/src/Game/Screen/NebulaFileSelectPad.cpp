#include "Game/Screen/NebulaFileSelectPad.hpp"

#include "Game/LiveActor/LiveActorGroup.hpp"
#include "Game/Map/FileSelectItem.hpp"
#include "Game/Map/FileSelector.hpp"
#include "Game/Map/NebulaFileSelectRing.hpp"
#include "Game/Screen/ButtonPaneController.hpp"
#include "Game/Screen/NebulaFileSelectButton.hpp"
#include "Game/Screen/NebulaMenuFocus.hpp"
#include "Game/System/NebulaHost.hpp"
#include "Game/Util/CameraUtil.hpp"
#include "Game/Util/PlayerInputUtil.hpp"
#include "Game/Util/SceneUtil.hpp"
#include "Game/Util/SoundUtil.hpp"
#include <nebula_game_api.h>

namespace {
    bool controllerPrefersPadNavigation() {
        const s32 mode = NebulaHost::option(NEBULA_OPTION_INPUT_MODE);
        if (mode == NEBULA_INPUT_MODE_KEYBOARD_MOUSE) {
            return false;
        }
        if (mode == NEBULA_INPUT_MODE_CONTROLLER || mode == NEBULA_INPUT_MODE_WII_REMOTE) {
            return true;
        }
        return MR::isConnectedInput(PLAYER_1);
    }

    bool cornerButtonReady(const NebulaFileSelectButton* pButton) {
        return pButton != nullptr && pButton->getButton() != nullptr && !pButton->getButton()->isHidden();
    }

    void syncPointCandidateFromFileFocus(FileSelector* pSelector) {
        pSelector->mPointCandidate = nullptr;
        if (pSelector->mItems == nullptr) {
            return;
        }
        for (int i = 0; i < pSelector->mItems->getObjNum(); i++) {
            FileSelectItem* pItem = static_cast< FileSelectItem* >(pSelector->mItems->getActor(i));
            if (NebulaMenuFocus::isTargetFocused(pItem)) {
                pSelector->mPointCandidate = pItem;
            }
        }
    }
};  // namespace

namespace NebulaFileSelectPad {
bool hidePointerMoveBanner() {
    if (!MR::isStageFileSelect()) {
        return false;
    }
    if (NebulaMenuFocus::isActive()) {
        return true;
    }
    return controllerPrefersPadNavigation();
}

void offerCornerButtons(NebulaFileSelectButton* pQuit, NebulaFileSelectButton* pSettings) {
    if (cornerButtonReady(pQuit)) {
        pQuit->offerMenuFocus();
    }
    if (cornerButtonReady(pSettings)) {
        pSettings->offerMenuFocus();
    }
}

void updateMenuFocus(FileSelector* pSelector, bool isChoosing) {
    if (!NebulaMenuFocus::isActive() || !isChoosing) {
        pSelector->mFocusWanted = nullptr;
        return;
    }

    const NebulaMenuFocus::Direction press = NebulaMenuFocus::getPress();
    if (press == NebulaMenuFocus::Direction_Left || press == NebulaMenuFocus::Direction_Right) {
        if (NebulaFileSelectRing::applyPadRotation(pSelector, press, NebulaMenuFocus::getFocusBeforePress())) {
            pSelector->mFocusWanted = nullptr;
        }
    }

    const bool quitFocused =
        pSelector->mCornerBackButton != nullptr && NebulaMenuFocus::isFocused(pSelector->mCornerBackButton->getButton());
    const bool settingsFocused =
        pSelector->mSettingsButton != nullptr && NebulaMenuFocus::isFocused(pSelector->mSettingsButton->getButton());

    if (!quitFocused && !settingsFocused) {
        syncPointCandidateFromFileFocus(pSelector);
    } else {
        pSelector->mPointCandidate = nullptr;
    }

    // Down from a save slot toward the bottom corners: left Quit, right Settings, when nothing lies between.
    if (pSelector->mPointCandidate != nullptr && NebulaMenuFocus::getUnmovedPress() == NebulaMenuFocus::Direction_Down) {
        f32 sumX = 0.0f;
        s32 count = 0;
        f32 candidateX = 0.0f;
        for (int i = 0; i < pSelector->mItems->getObjNum(); i++) {
            FileSelectItem* pItem = static_cast< FileSelectItem* >(pSelector->mItems->getActor(i));
            Vec2f screen;
            if (MR::calcScreenPosition(&screen, pItem->mPosition)) {
                sumX += screen.x;
                count++;
                if (pItem == pSelector->mPointCandidate) {
                    candidateX = screen.x;
                }
            }
        }
        if (count > 0) {
            const f32 centreX = sumX / static_cast< f32 >(count);
            pSelector->mFocusWanted =
                pickSettingsCornerOnDown(candidateX, centreX) ? pSelector->mSettingsButton : pSelector->mCornerBackButton;
        }
    } else if (NebulaMenuFocus::getPress() != NebulaMenuFocus::Direction_None) {
        pSelector->mFocusWanted = nullptr;
    }

    if (pSelector->mFocusWanted != nullptr) {
        pSelector->mPointCandidate = nullptr;
        if (pSelector->mFocusWanted->takeMenuFocus()) {
            pSelector->mFocusWanted = nullptr;
        }
    }
}

void handlePadShortcuts(FileSelector* pSelector, bool isChoosing) {
    if (!isChoosing) {
        return;
    }
    if (pSelector->mIsAskingQuit || pSelector->mSettingsFrames >= 0) {
        return;
    }
    if (!cornerButtonReady(pSelector->mCornerBackButton) || !cornerButtonReady(pSelector->mSettingsButton)) {
        return;
    }
    if (!controllerPrefersPadNavigation()) {
        return;
    }
    if (MR::isPressedPause(PLAYER_1)) {
        pSelector->mSettingsButton->padDecide();
        MR::startSystemSE("SE_SY_BUTTON_DECIDE");
    } else if (MR::isPressedFire(PLAYER_1) || MR::testSystemTriggerB()) {
        pSelector->mCornerBackButton->padDecide();
        MR::startSystemSE("SE_SY_BUTTON_DECIDE");
    }
}
};  // namespace NebulaFileSelectPad