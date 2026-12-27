#pragma once

#include "Game/Screen/LayoutActor.hpp"

class ButtonPaneController;
namespace Ui {
    class Picture;
}  // namespace Ui

// Pill button for the main menu (Play / New Game, Settings, Quit, GitHub).
class NebulaMainMenuButton : public LayoutActor {
public:
    enum Kind {
        Kind_Play,
        Kind_Settings,
        Kind_Quit,
        Kind_GitHub,
    };

    NebulaMainMenuButton(const char* pName, Kind kind);

    virtual void init(const TableIter& rIter) override;
    virtual void control() override;
    virtual void calcAnim() override;

    void setLabel(const char16_t* pLabel);
    [[nodiscard]] f32 labelMiddleWidth(f32 scale) const;
    [[nodiscard]] f32 stackScale() const;
    void layOutStackAt(const Vec2f& rCentre, f32 uniformMiddleWidth, f32 scale);
    void layOutGitHubCorner(f32 diameter);
    [[nodiscard]] f32 pillHeight() const;
    void appearButton();
    void disappearButton();
    bool isDecided() const;
    void resume();
    void padDecide();
    void offerMenuFocus();
    bool takeMenuFocus();
    ButtonPaneController* getButton() const { return mButton; }
    Kind kind() const { return mKind; }

private:
    void layOutPill(f32 labelWidth, f32 scale);
    void layoutGitHubChrome(f32 diameter);
    void hideLabel();
    void resetRootPane();
    void applyLaidOutPlacement();
    void updateGitHubHighlight();

    ButtonPaneController* mButton;
    Ui::Picture* mCircleFace;
    Ui::Picture* mGitHubMark;
    Kind mKind;
    bool mIsDecided;
    f32 mGitHubHighlight;
    bool mStackLaidOut;
    Vec2f mStackCentre;
    f32 mStackMiddleWidth;
    f32 mStackScale;
};
