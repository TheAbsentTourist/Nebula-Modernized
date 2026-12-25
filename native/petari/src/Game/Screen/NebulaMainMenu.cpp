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
#include <Game/Ui/Picture.hpp>
#include <Game/Ui/TextBox.hpp>
#include <galaxy/main_menu.h>
#include <cstring>

namespace {
    struct PaneVerticalSpan {
        f32 mMinY = 0.0f;
        f32 mMaxY = 0.0f;
        bool mValid = false;
    };

    void unionPaneVerticalSpan(PaneVerticalSpan* pSpan, const Ui::Pane* pPane, f32 parentX, f32 parentY, f32 parentScaleX,
                               f32 parentScaleY) {
        if (pPane == nullptr) {
            return;
        }
        const f32 localX = parentX + pPane->mTranslate.x * parentScaleX;
        const f32 localY = parentY + pPane->mTranslate.y * parentScaleY;
        const f32 scaleX = parentScaleX * pPane->mScale.x;
        const f32 scaleY = parentScaleY * pPane->mScale.y;
        const f32 drawHeight = pPane->GetDrawSize().height * scaleY;
        if (drawHeight > 0.0f) {
            const f32 half = drawHeight * 0.5f;
            const f32 bottom = localY - half;
            const f32 top = localY + half;
            if (!pSpan->mValid) {
                pSpan->mMinY = bottom;
                pSpan->mMaxY = top;
                pSpan->mValid = true;
            } else {
                if (bottom < pSpan->mMinY) {
                    pSpan->mMinY = bottom;
                }
                if (top > pSpan->mMaxY) {
                    pSpan->mMaxY = top;
                }
            }
        }
        for (const Ui::Pane* pChild : pPane->GetChildList()) {
            unionPaneVerticalSpan(pSpan, pChild, localX, localY, scaleX, scaleY);
        }
    }

    f32 measureTitleLogoArtHeight(Ui::Pane* pLogoPane) {
        if (pLogoPane == nullptr) {
            return 0.0f;
        }
        const Vec3f savedTranslate = pLogoPane->mTranslate;
        const Vec2f savedScale = pLogoPane->mScale;
        pLogoPane->mTranslate.set(0.0f, 0.0f, 0.0f);
        pLogoPane->mScale.set(1.0f, 1.0f);

        PaneVerticalSpan span;
        unionPaneVerticalSpan(&span, pLogoPane, 0.0f, 0.0f, 1.0f, 1.0f);

        pLogoPane->mTranslate = savedTranslate;
        pLogoPane->mScale = savedScale;

        if (span.mValid) {
            return span.mMaxY - span.mMinY;
        }
        const f32 height = pLogoPane->mSize.height;
        return height > 0.0f ? height : 0.0f;
    }

    bool paneSubtreeContains(const Ui::Pane* pSubtree, const Ui::Pane* pTarget) {
        if (pSubtree == nullptr || pTarget == nullptr) {
            return false;
        }
        if (pSubtree == pTarget) {
            return true;
        }
        for (const Ui::Pane* pChild : pSubtree->GetChildList()) {
            if (paneSubtreeContains(pChild, pTarget)) {
                return true;
            }
        }
        return false;
    }

    bool paneSubtreeHasName(const Ui::Pane* pSubtree, const char* pName) {
        if (pSubtree == nullptr || pName == nullptr) {
            return false;
        }
        if (pSubtree->mName != nullptr && MR::isEqualString(pSubtree->mName, pName)) {
            return true;
        }
        for (const Ui::Pane* pChild : pSubtree->GetChildList()) {
            if (paneSubtreeHasName(pChild, pName)) {
                return true;
            }
        }
        return false;
    }

    void hideNonLogoTitleChrome(LayoutActor* pLogo, Ui::Pane* pLogoRoot, Ui::Pane* pLogoPane) {
        if (pLogo == nullptr || pLogoRoot == nullptr || pLogoPane == nullptr) {
            return;
        }
        for (Ui::Pane* pChild : pLogoRoot->GetChildList()) {
            const bool keep = paneSubtreeContains(pChild, pLogoPane) || paneSubtreeHasName(pChild, "PicFlash");
            if (keep) {
                MR::showPaneRecursive(pChild);
            } else if (pChild->mName != nullptr) {
                MR::hidePaneRecursive(pLogo, pChild->mName);
            } else {
                MR::hidePaneRecursive(pChild);
            }
        }
        MR::showPaneRecursive(pLogoPane);
        pLogoPane->SetVisible(true);
    }

    void applyTitleLogoPaneTransform(LayoutActor* pLogo, const galaxy::main_menu::VerticalLayout& rLayout) {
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
        hideNonLogoTitleChrome(pLogo, pLogoRoot, pLogoPane);

        pLogoPane->mScale.set(rLayout.logo_scale, rLayout.logo_scale);
        pLogoPane->mTranslate.set(0.0f, rLayout.logo_center_y, 0.0f);
    }

    void refreshTitleLogoDrawMatrices(LayoutManager* pManager) {
        if (pManager == nullptr || pManager->mLayout == nullptr) {
            return;
        }
        pManager->mLayout->CalculateMtx(pManager->mDrawInfo);
        pManager->copyPaneMtxRefs();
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

void NebulaMainMenuDetail::LogoLayout::setPlacement(const galaxy::main_menu::VerticalLayout& layout, const bool enabled) {
    mPlacement = layout;
    mPlacementEnabled = enabled;
}

void NebulaMainMenuDetail::LogoLayout::calcAnim() {
    LayoutActor::calcAnim();
    if (!mPlacementEnabled) {
        return;
    }
    applyTitleLogoPaneTransform(this, mPlacement);
    refreshTitleLogoDrawMatrices(getLayoutManager());
}

NebulaMainMenu::NebulaMainMenu()
    : mOwner(nullptr), mLogo(nullptr), mPlay(nullptr), mSettings(nullptr), mQuit(nullptr), mGitHub(nullptr), mFocused(galaxy::main_menu::MenuButton::Play),
      mPendingAction(Action::None), mActive(false), mMeasuredLogoArtHeight(0.0f), mVerticalLayout() {}

NebulaMainMenu::~NebulaMainMenu() {
    kill();
}

void NebulaMainMenu::init(FileSelector* pOwner) {
    mOwner = pOwner;
    mLogo = new NebulaMainMenuDetail::LogoLayout();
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

void NebulaMainMenu::refreshPlayLabelText() {
    if (mOwner == nullptr || mPlay == nullptr) {
        return;
    }
    MR::Text16 label;
    NebulaUi::getText(label, playTextId(mOwner));
    mPlay->setLabel(label.c_str());
}

void NebulaMainMenu::refreshPlayLabel() {
    refreshPlayLabelText();
    layoutAll();
}

void NebulaMainMenu::measureLogoArt() {
    if (mLogo == nullptr) {
        return;
    }
    if (Ui::Pane* pLogoPane = MR::getPane(mLogo, "SMGTitleLogo")) {
        const f32 artHeight = measureTitleLogoArtHeight(pLogoPane);
        if (artHeight > 0.0f) {
            mMeasuredLogoArtHeight = artHeight;
        }
    }
}

void NebulaMainMenu::recomputeVerticalLayout() {
    galaxy::main_menu::VerticalLayoutInput input;
    f32 screenWidth = 0.0f;
    f32 screenHeight = 0.0f;
    NebulaUi::readScreen(&screenWidth, &screenHeight);
    input.screen_half_height = screenHeight * 0.5f;
    input.pill_height = mPlay->pillHeight();
    input.stack_gap = galaxy::main_menu::stack_gap_for_pill(input.pill_height);
    input.logo_art_height = mMeasuredLogoArtHeight;
    mVerticalLayout = galaxy::main_menu::compute_vertical_layout(input);
}

void NebulaMainMenu::layoutMenuButtons() {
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

    recomputeVerticalLayout();

    mPlay->layOutStackAt(Vec2f(0.0f, mVerticalLayout.play_center_y), uniformMiddle, scale);
    mSettings->layOutStackAt(Vec2f(0.0f, mVerticalLayout.settings_center_y), uniformMiddle, scale);
    mQuit->layOutStackAt(Vec2f(0.0f, mVerticalLayout.quit_center_y), uniformMiddle, scale);
}

void NebulaMainMenu::layoutGitHubButton() {
    mGitHub->layOutGitHubCorner(mPlay->pillHeight());
}

void NebulaMainMenu::layoutAll() {
    measureLogoArt();
    layoutMenuButtons();
    applyTitleLogoPlacement();
}

void NebulaMainMenu::applyTitleLogoPlacement() {
    if (mLogo == nullptr || !mActive) {
        return;
    }
    const bool placementReady = mMeasuredLogoArtHeight > 0.0f;
    mLogo->setPlacement(mVerticalLayout, placementReady);
    if (placementReady) {
        applyTitleLogoPaneTransform(mLogo, mVerticalLayout);
        refreshTitleLogoDrawMatrices(mLogo->getLayoutManager());
    }
}

void NebulaMainMenu::appear(const bool resetFocusToPlay) {
    mActive = true;
    mPendingAction = Action::None;
    if (resetFocusToPlay) {
        mFocused = galaxy::main_menu::MenuButton::Play;
    }
    refreshPlayLabelText();
    mLogo->appear();
    MR::startAnim(mLogo, "Appear", 0);
    MR::setAnimFrameAndStopAtEnd(mLogo, 0);
    layoutAll();
    mPlay->appearButton();
    mSettings->appearButton();
    mQuit->appearButton();
    mGitHub->appearButton();
    layoutGitHubButton();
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
    mMeasuredLogoArtHeight = 0.0f;
    mLogo->setPlacement(mVerticalLayout, false);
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