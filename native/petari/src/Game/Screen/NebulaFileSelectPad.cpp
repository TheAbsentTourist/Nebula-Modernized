#include "Game/Screen/NebulaFileSelectPad.hpp"

#include "Game/Map/FileSelectItem.hpp"
#include "Game/Map/FileSelector.hpp"
#include "Game/Screen/NebulaFileSelectButton.hpp"
#include "Game/Screen/NebulaMenuFocus.hpp"
#include "Game/Screen/NebulaSettingsMenu.hpp"
#include "Game/System/NebulaHost.hpp"
#include "Game/Util/PlayerInputUtil.hpp"
#include "Game/Util/SceneUtil.hpp"
#include "Game/Util/SoundUtil.hpp"
#include "Game/Util/StarPointerUtil.hpp"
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

    FileSelectItem* focusedSlotItem(FileSelector* pSelector) {
        if (!NebulaMenuFocus::isActive()) {
            return nullptr;
        }
        for (int i = 0; i < pSelector->mItems->getObjNum(); i++) {
            FileSelectItem* pItem = static_cast< FileSelectItem* >(pSelector->mItems->getActor(i));
            if (NebulaMenuFocus::isTargetFocused(pItem)) {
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
    if (pQuit != nullptr) {
        pQuit->offerMenuFocus();
    }
    if (pSettings != nullptr) {
        pSettings->offerMenuFocus();
    }
}

void applyOrderedSlotNavigation(FileSelector* pSelector) {
    const Direction press = NebulaMenuFocus::getPress();
    if (press == Direction_None) {
        return;
    }
    FileSelectItem* pFocused = focusedSlotItem(pSelector);
    if (pFocused == nullptr) {
        return;
    }
    const s32 from = slotIndexOfItem(pSelector, pFocused);
    const s32 to = NebulaFileSelectLayout::stepSlotIndex(from, press);
    if (to < 0) {
        return;
    }
    FileSelectItem* pNext = itemAtSlot(pSelector, to);
    if (pNext != nullptr && !pNext->mIsInvalidateSelect) {
        NebulaMenuFocus::setTargetFocus(pNext);
    }
}

void handlePadShortcuts(FileSelector* pSelector) {
    if (pSelector->mIsAskingQuit || pSelector->mSettingsFrames >= 0) {
        return;
    }
    if (pSelector->mQuitButton == nullptr || pSelector->mQuitButton->getButton()->isHidden()) {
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