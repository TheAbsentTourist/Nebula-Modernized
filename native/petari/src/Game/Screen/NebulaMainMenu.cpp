#include "Game/Screen/NebulaMainMenu.hpp"

#include "Game/Map/FileSelector.hpp"
#include "Game/Screen/NebulaMainMenuButton.hpp"
#include "Game/Screen/NebulaMenuFocus.hpp"
#include "Game/Screen/LayoutManager.hpp"
#include "Game/Screen/NebulaUi.hpp"
#include "Game/Screen/TitleSequenceProduct.hpp"
#include "Game/Util/LayoutUtil.hpp"
#include "Game/Util/ObjUtil.hpp"
#include "Game/System/NebulaHost.hpp"
#include "Game/System/UserFile.hpp"
#include "Game/Util/PlayerInputUtil.hpp"
#include <Game/Ui/Layout.hpp>
#include <Game/Ui/Pane.hpp>
#include <galaxy/main_menu.h>
#include <cstring>

namespace {
    void layOutTitleLogo(TitleSequenceProductSub::LogoLayout* pLogo, f32 playTopY, f32 gapAbovePlay, f32 screenTopY) {
        if (pLogo == nullptr || pLogo->getLayoutManager() == nullptr || pLogo->getLayoutManager()->mLayout == nullptr) {
            return;
        }
        Ui::Pane* pLogoRoot = pLogo->getLayoutManager()->mLayout->mpRootPane;
        if (pLogoRoot == nullptr) {
            return;
        }
        Ui::Pane* pLogoPane = MR::getPane(pLogo, "SMGTitleLogo");
        if (pLogoPane == nullptr) {
            return;
        }
        pLogoRoot->mScale.set(1.0f, 1.0f);
        pLogoRoot->mTranslate.set(0.0f, 0.0f, 0.0f);

        const f32 artHeight = pLogoPane->mSize.height;
        if (!(artHeight > 0.0f)) {
            return;
        }
        constexpr f32 kTopMargin = 18.0f;
        constexpr f32 kPreferredScale = 0.82f;
        f32 logoScale = kPreferredScale;
        const f32 maxLogoTop = screenTopY - kTopMargin;
        const f32 availableHeight = maxLogoTop - (playTopY + gapAbovePlay);
        if (availableHeight > 0.0f) {
            const f32 maxScale = availableHeight / artHeight;
            if (logoScale > maxScale) {
                logoScale = maxScale;
            }
        }
        const f32 scaledHalf = artHeight * logoScale * 0.5f;
        const f32 centreY = playTopY + gapAbovePlay + scaledHalf;
        pLogoPane->mScale.set(logoScale, logoScale);
        pLogoPane->mTranslate.set(0.0f, centreY, 0.0f);
    }

    NebulaMainMenuButton* buttonFor(FileSelector* /*pOwner*/, galaxy::main_menu::MenuButton which, NebulaMainMenuButton* play,
                                    NebulaMainMenuButton* settings, NebulaMainMenuButton* quit, NebulaMainMenuButton* github) {
        switch (which) {
        case galaxy::main_menu::MenuButton::Play:
            return play;
        case galaxy::main_menu::MenuButton::Settings:
            return settings;
        case galaxy::main_menu::MenuButton::Quit:
            return quit;
        case galaxy::main_menu::MenuButton::GitHub:
            return github;
        }
        return play;
    }

    bool anySaveCreated(const FileSelector* pOwner) {
        if (pOwner->mUserFile == nullptr) {
            return false;
        }
        for (int id = 1; id <= 6; id++) {
            if (pOwner->mUserFile[id - 1].isCreated()) {
                return true;
            }
        }
        return false;
    }

    const char* playTextId(const FileSelector* pOwner) {
        return galaxy::main_menu::play_label(anySaveCreated(pOwner)) == galaxy::main_menu::PlayLabel::NewGame ? "NewGame" : "LauncherPlay";
    }
};  // namespace

NebulaMainMenu::NebulaMainMenu()
    : mOwner(nullptr), mLogo(nullptr), mPlay(nullptr), mSettings(nullptr), mQuit(nullptr), mGitHub(nullptr), mFocused(galaxy::main_menu::MenuButton::Play),
      mPendingAction(Action::None), mActive(false) {}

NebulaMainMenu::~NebulaMainMenu() {
    kill();
}

void NebulaMainMenu::init(FileSelector* pOwner) {
    mOwner = pOwner;
    mLogo = new TitleSequenceProductSub::LogoLayout();
    mLogo->kill();
    mPlay = new NebulaMainMenuButton("NebulaMainMenuPlay", NebulaMainMenuButton::Kind_Play);
    mPlay->initWithoutIter();
    mSettings = new NebulaMainMenuButton("NebulaMainMenuSettings", NebulaMainMenuButton::Kind_Settings);
    mSettings->initWithoutIter();
    mQuit = new NebulaMainMenuButton("NebulaMainMenuQuit", NebulaMainMenuButton::Kind_Quit);
    mQuit->initWithoutIter();
    mGitHub = new NebulaMainMenuButton("NebulaMainMenuGitHub", NebulaMainMenuButton::Kind_GitHub);
    mGitHub->initWithoutIter();
    MR::Text16 label;
    NebulaUi::getText(label, "SettingsTitle");
    mSettings->setLabel(label.c_str());
    NebulaUi::getText(label, "Quit");
    mQuit->setLabel(label.c_str());
    refreshPlayLabel();
}

void NebulaMainMenu::refreshPlayLabel() {
    if (mOwner == nullptr || mPlay == nullptr) {
        return;
    }
    MR::Text16 label;
    NebulaUi::getText(label, playTextId(mOwner));
    mPlay->setLabel(label.c_str());
    layoutAll();
}

void NebulaMainMenu::layoutAll() {
    const f32 scale = mPlay->stackScale();
    const f32 stackPad = 20.0f * scale;
    f32 uniformMiddle = mPlay->labelMiddleWidth(scale);
    const f32 settingsMiddle = mSettings->labelMiddleWidth(scale);
    const f32 quitMiddle = mQuit->labelMiddleWidth(scale);
    if (settingsMiddle > uniformMiddle) {
        uniformMiddle = settingsMiddle;
    }
    if (quitMiddle > uniformMiddle) {
        uniformMiddle = quitMiddle;
    }
    uniformMiddle += stackPad;

    const f32 gapLogoToPlay = 28.0f;
    const f32 playY = 10.0f;

    mPlay->layOutStackAt(Vec2f(0.0f, playY), uniformMiddle, scale);
    const f32 pillHeight = mPlay->pillHeight();
    const f32 stackGap = pillHeight + 8.0f;

    f32 screenWidth = 0.0f;
    f32 screenHeight = 0.0f;
    NebulaUi::readScreen(&screenWidth, &screenHeight);
    layOutTitleLogo(mLogo, playY + pillHeight * 0.5f, gapLogoToPlay, screenHeight * 0.5f);

    f32 y = playY - stackGap;
    mSettings->layOutStackAt(Vec2f(0.0f, y), uniformMiddle, scale);
    y -= stackGap;
    mQuit->layOutStackAt(Vec2f(0.0f, y), uniformMiddle, scale);

    mGitHub->layOutGitHubCorner(pillHeight);
}

void NebulaMainMenu::appear(const bool resetFocusToPlay) {
    mActive = true;
    mPendingAction = Action::None;
    if (resetFocusToPlay) {
        mFocused = galaxy::main_menu::MenuButton::Play;
    }
    layoutAll();
    refreshPlayLabel();
    mLogo->appear();
    MR::startAnim(mLogo, "Appear", 0);
    MR::setAnimFrameAndStopAtEnd(mLogo, 0);
    mPlay->appearButton();
    mSettings->appearButton();
    mQuit->appearButton();
    mGitHub->appearButton();
    focusButton(mFocused);
}

void NebulaMainMenu::restoreFocus() {
    if (!mActive) {
        return;
    }
    offerFocus();
    focusButton(mFocused);
}

void NebulaMainMenu::disappear() {
    mActive = false;
    mLogo->kill();
    mPlay->disappearButton();
    mSettings->disappearButton();
    mQuit->disappearButton();
    mGitHub->disappearButton();
}

void NebulaMainMenu::kill() {
    disappear();
}

bool NebulaMainMenu::isActive() const {
    return mActive;
}

bool NebulaMainMenu::focusButton(galaxy::main_menu::MenuButton button) {
    mFocused = button;
    NebulaMainMenuButton* pButton = buttonFor(mOwner, button, mPlay, mSettings, mQuit, mGitHub);
    return pButton != nullptr && pButton->takeMenuFocus();
}

void NebulaMainMenu::offerFocus() {
    mPlay->offerMenuFocus();
    mSettings->offerMenuFocus();
    mQuit->offerMenuFocus();
    mGitHub->offerMenuFocus();
}

void NebulaMainMenu::applyPadNavigation() {
    const NebulaMenuFocus::Direction press = NebulaMenuFocus::getPress();
    int delta = 0;
    if (press == NebulaMenuFocus::Direction_Down) {
        delta = 1;
    } else if (press == NebulaMenuFocus::Direction_Up) {
        delta = -1;
    }
    if (delta == 0) {
        return;
    }
    const galaxy::main_menu::MenuButton next = galaxy::main_menu::menu_neighbor(mFocused, delta);
    if (next != mFocused) {
        focusButton(next);
    }
}

void NebulaMainMenu::update(FileSelector* pOwner) {
    (void)pOwner;
    if (!mActive) {
        return;
    }
    offerFocus();
    applyPadNavigation();

    auto check = [&](NebulaMainMenuButton* pButton, Action action) {
        if (pButton != nullptr && pButton->isDecided()) {
            mPendingAction = action;
            pButton->resume();
        }
    };
    check(mPlay, Action::Play);
    check(mSettings, Action::Settings);
    check(mQuit, Action::Quit);
    check(mGitHub, Action::GitHub);
}

NebulaMainMenu::Action NebulaMainMenu::takeAction() {
    const Action action = mPendingAction;
    mPendingAction = Action::None;
    return action;
}