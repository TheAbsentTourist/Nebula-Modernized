#pragma once

#include "Game/Screen/LayoutActor.hpp"
#include <galaxy/main_menu.h>

class FileSelector;
class NebulaPaneKit;
namespace NebulaUi {
    struct Chip;
    struct Kits;
}  // namespace NebulaUi
namespace Ui {
    class Pane;
    class Picture;
}  // namespace Ui
#include "Game/Screen/TitleSequenceProduct.hpp"

namespace NebulaMainMenuDetail {
// Main-menu title logo: reapplies measured placement after layout animation each frame.
class LogoLayout final : public TitleSequenceProductSub::LogoLayout {
public:
    void setPlacement(const galaxy::main_menu::VerticalLayout& layout, bool enabled);
    void setLogoArtMetrics(f32 artCenterY, f32 copyrightScaleX, f32 copyrightScaleY);
    void calcAnim() override;

private:
    galaxy::main_menu::VerticalLayout mPlacement{};
    f32 mLogoArtCenterY = 0.0f;
    f32 mCopyrightScaleX = 1.0f;
    f32 mCopyrightScaleY = 1.0f;
    bool mPlacementEnabled = false;
};
}  // namespace NebulaMainMenuDetail

// Scene LayoutActor for Play / Settings / Quit / GitHub. Built with NebulaUi screen units; not a FileSelect clone.
class NebulaMainMenuScreen : public LayoutActor {
public:
    NebulaMainMenuScreen();

    virtual void init(const TableIter& rIter) override;
    virtual void control() override;
    virtual void calcAnim() override;

    void setLayout(const galaxy::main_menu::ScreenLayout& layout);
    void setLabels(const char16_t* pPlay, const char16_t* pSettings, const char16_t* pQuit);
    void showScreen();
    void hideScreen();
    void setScreenAlpha(f32 alpha);
    void offerFocus();
    bool takeFocus(galaxy::main_menu::MenuButton button);
    bool takeDecided(galaxy::main_menu::MenuButton* pButton);
    bool isBuilt() const { return mBuilt; }
    f32 pillHeight() const;
    f32 pillWidth() const { return mPillWidth; }

private:
    void layoutControls();
    void updateHighlight();
    void readPointer(f32* pX, f32* pY, bool* pValid) const;
    void placeChip(NebulaUi::Chip& rChip, const galaxy::main_menu::HitRect& rRect, bool focused);
    void decide(galaxy::main_menu::MenuButton button);

    NebulaPaneKit* mTextKit;
    NebulaPaneKit* mButtonKit;
    Ui::Pane* mRoot;
    NebulaUi::Chip* mPlay;
    NebulaUi::Chip* mSettings;
    NebulaUi::Chip* mQuit;
    Ui::Pane* mGitHub;
    Ui::Picture* mGitHubFace;
    Ui::Picture* mGitHubMark;
    galaxy::main_menu::ScreenLayout mLayout;
    galaxy::main_menu::MenuButton mHovered;
    galaxy::main_menu::MenuButton mFocused;
    galaxy::main_menu::MenuButton mDecided;
    galaxy::main_menu::MenuButton mPrevHovered;
    f32 mGitHubHighlight;
    f32 mPillWidth;
    bool mBuilt;
    bool mHasHover;
    bool mHasFocus;
    bool mHasDecide;
    f32 mScreenAlpha;
};

// Title -> Main Menu: logo, sky backdrop, and four actions before the file ring.
class NebulaMainMenu {
public:
    enum class Action {
        None,
        Play,
        Settings,
        Quit,
        GitHub,
    };

    NebulaMainMenu();
    ~NebulaMainMenu();

    void init(FileSelector* pOwner);
    void appear(galaxy::main_menu::MenuEntrance entrance = galaxy::main_menu::MenuEntrance::None,
                bool resetFocusToPlay = true);
    void disappear();
    void restoreFocus();
    void kill();
    bool isActive() const;
    void update(FileSelector* pOwner);
    Action takeAction();

    void refreshPlayLabel();
    // Re-measure logo art and recompute pill/logo placement (after title camera is stable).
    void syncLayout();
    galaxy::main_menu::MenuButton focusedButton() const { return mFocused; }

private:
    void layoutAll();
    void measureLogoArt();
    void recomputeScreenLayout();
    void applyTitleLogoPlacement();
    void refreshPlayLabelText();
    void applyPadNavigation();
    bool focusButton(galaxy::main_menu::MenuButton button);
    void stepEntrance();
    void finishEntrance();

    FileSelector* mOwner;
    NebulaMainMenuDetail::LogoLayout* mLogo;
    NebulaMainMenuScreen* mScreen;
    galaxy::main_menu::MenuButton mFocused;
    Action mPendingAction;
    bool mActive;
    galaxy::main_menu::MenuEntrance mEntrance;
    std::int32_t mEntranceFrame;
    f32 mMeasuredLogoArtHeight;
    f32 mMeasuredLogoArtCenterY;
    f32 mMeasuredCopyrightHeight;
    f32 mCopyrightAuthoredScaleX;
    f32 mCopyrightAuthoredScaleY;
    bool mCopyrightAuthoredSaved;
    galaxy::main_menu::ScreenLayout mScreenLayout;
};
