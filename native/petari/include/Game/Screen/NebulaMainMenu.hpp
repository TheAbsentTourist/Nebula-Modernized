#pragma once

#include <galaxy/main_menu.h>

class FileSelector;
class NebulaMainMenuButton;
namespace TitleSequenceProductSub {
    class LogoLayout;
}  // namespace TitleSequenceProductSub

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
    void appear(bool resetFocusToPlay = true);
    void disappear();
    void restoreFocus();
    void kill();
    bool isActive() const;
    void update(FileSelector* pOwner);
    Action takeAction();

    void refreshPlayLabel();
    galaxy::main_menu::MenuButton focusedButton() const { return mFocused; }

private:
    void layoutAll();
    void layoutMenuButtons();
    void applyTitleLogoLayout();
    void refreshPlayLabelText();
    void offerFocus();
    void applyPadNavigation();
    bool focusButton(galaxy::main_menu::MenuButton button);

    FileSelector* mOwner;
    TitleSequenceProductSub::LogoLayout* mLogo;
    NebulaMainMenuButton* mPlay;
    NebulaMainMenuButton* mSettings;
    NebulaMainMenuButton* mQuit;
    NebulaMainMenuButton* mGitHub;
    galaxy::main_menu::MenuButton mFocused;
    Action mPendingAction;
    bool mActive;
    f32 mMeasuredLogoArtHeight;
    galaxy::main_menu::VerticalLayout mVerticalLayout;
};