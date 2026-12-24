#include "Game/Screen/NebulaFileSelectPad.hpp"

#include "Game/LiveActor/Nerve.hpp"
#include "Game/Map/FileSelectItem.hpp"
#include "Game/Map/FileSelector.hpp"
#include "Game/Screen/NebulaFileSelectButton.hpp"
#include "Game/Screen/NebulaMenuFocus.hpp"
#include "Game/System/NebulaHost.hpp"
#include "Game/Util/PlayerInputUtil.hpp"
#include "Game/Util/SceneUtil.hpp"
#include "Game/Util/SoundUtil.hpp"
#include <nebula_game_api.h>

namespace {
    s32 slotIndexOfItem(const FileSelector* pSelector, const FileSelectItem* pItem) {
        if (pSelector->mItems == nullptr || pItem == nullptr) {
            return -1;
        }
        for (int i = 0; i < pSelector->mItems->getObjNum(); i++) {
            if (static_cast< FileSelectItem* >(pSelector->mItems->getActor(i)) == pItem) {
                return i;
            }
        }
        return -1;
    }

    FileSelectItem* itemAtSlot(FileSelector* pSelector, s32 slotIndex) {
        if (pSelector->mItems == nullptr || slotIndex < 0 || slotIndex >= pSelector->mItems->getObjNum()) {
            return nullptr;
        }
        return static_cast< FileSelectItem* >(pSelector->mItems->getActor(slotIndex));
    }

    FileSelectItem* itemForFocusKey(const FileSelector* pSelector, const void* pKey) {
        if (pSelector->mItems == nullptr || pKey == nullptr) {
            return nullptr;
        }
        for (int i = 0; i < pSelector->mItems->getObjNum(); i++) {
            FileSelectItem* pItem = static_cast< FileSelectItem* >(pSelector->mItems->getActor(i));
            if (pItem == pKey) {
                return pItem;
            }
        }
        return nullptr;
    }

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

    void applyOrderedMove(FileSelector* pSelector, const NebulaMenuFocus::Direction press, const void* pBefore) {
        NebulaFileSelectButton* const pQuit = pSelector->mQuitButton;
        NebulaFileSelectButton* const pSettings = pSelector->mSettingsButton;
        if (pQuit != nullptr && pBefore == pQuit->getButton()) {
            if (press == NebulaMenuFocus::Direction_Down) {
                FileSelectItem* pSlot = itemAtSlot(pSelector, 0);
                if (pSlot != nullptr) {
                    NebulaMenuFocus::setTargetFocus(pSlot);
                }
            }
            return;
        }
        if (pSettings != nullptr && pBefore == pSettings->getButton()) {
            if (press == NebulaMenuFocus::Direction_Down) {
                FileSelectItem* pSlot = itemAtSlot(pSelector, 1);
                if (pSlot != nullptr) {
                    NebulaMenuFocus::setTargetFocus(pSlot);
                }
            }
            return;
        }

        FileSelectItem* const pBeforeItem = itemForFocusKey(pSelector, pBefore);
        if (pBeforeItem == nullptr) {
            return;
        }
        const s32 from = slotIndexOfItem(pSelector, pBeforeItem);
        if (from < 0) {
            return;
        }
        const s32 to = NebulaFileSelectLayout::stepSlotIndex(from, press);
        if (to >= 0) {
            FileSelectItem* pNext = itemAtSlot(pSelector, to);
            if (pNext != nullptr && !pNext->mIsInvalidateSelect) {
                NebulaMenuFocus::setTargetFocus(pNext);
            }
            return;
        }
        if (press == NebulaMenuFocus::Direction_Up && from <= 1) {
            NebulaMenuFocus::setTargetFocus(pBeforeItem);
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

void updateMenuFocus(FileSelector* pSelector) {
    if (!NebulaMenuFocus::isActive() || !pSelector->isNerve(GET_NERVE(FileSelector, FileSelectorNrvFileSelect))) {
        pSelector->mFocusWanted = nullptr;
        return;
    }

    const NebulaMenuFocus::Direction press = NebulaMenuFocus::getPress();
    if (press != NebulaMenuFocus::Direction_None) {
        applyOrderedMove(pSelector, press, NebulaMenuFocus::getFocusBeforePress());
    }

    pSelector->mPointCandidate = nullptr;
    const bool quitFocused = pSelector->mQuitButton != nullptr && NebulaMenuFocus::isFocused(pSelector->mQuitButton->getButton());
    const bool settingsFocused =
        pSelector->mSettingsButton != nullptr && NebulaMenuFocus::isFocused(pSelector->mSettingsButton->getButton());
    if (!quitFocused && !settingsFocused) {
        for (int i = 0; i < pSelector->mItems->getObjNum(); i++) {
            FileSelectItem* pItem = static_cast< FileSelectItem* >(pSelector->mItems->getActor(i));
            if (NebulaMenuFocus::isTargetFocused(pItem)) {
                pSelector->mPointCandidate = pItem;
            }
        }
    }

    if (press == NebulaMenuFocus::Direction_Up) {
        const FileSelectItem* const pBeforeItem = itemForFocusKey(pSelector, NebulaMenuFocus::getFocusBeforePress());
        const s32 from = slotIndexOfItem(pSelector, pBeforeItem);
        if (from == 0) {
            pSelector->mFocusWanted = pSelector->mQuitButton;
        } else if (from == 1) {
            pSelector->mFocusWanted = pSelector->mSettingsButton;
        } else {
            pSelector->mFocusWanted = nullptr;
        }
    } else if (press != NebulaMenuFocus::Direction_None) {
        pSelector->mFocusWanted = nullptr;
    }

    if (pSelector->mFocusWanted != nullptr) {
        pSelector->mPointCandidate = nullptr;
        if (pSelector->mFocusWanted->takeMenuFocus()) {
            pSelector->mFocusWanted = nullptr;
        }
    }
}

void handlePadShortcuts(FileSelector* pSelector) {
    if (!pSelector->isNerve(GET_NERVE(FileSelector, FileSelectorNrvFileSelect))) {
        return;
    }
    if (pSelector->mIsAskingQuit || pSelector->mSettingsFrames >= 0) {
        return;
    }
    if (!cornerButtonReady(pSelector->mQuitButton) || !cornerButtonReady(pSelector->mSettingsButton)) {
        return;
    }
    if (!controllerPrefersPadNavigation()) {
        return;
    }
    if (MR::isPressedPause(PLAYER_1)) {
        pSelector->mSettingsButton->padDecide();
        MR::startSystemSE("SE_SY_BUTTON_DECIDE");
    } else if (MR::isPressedFire(PLAYER_1)) {
        pSelector->mQuitButton->padDecide();
        MR::startSystemSE("SE_SY_BUTTON_DECIDE");
    }
}
};  // namespace NebulaFileSelectPad