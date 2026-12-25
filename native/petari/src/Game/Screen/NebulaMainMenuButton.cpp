#include "Game/Screen/NebulaMainMenuButton.hpp"

#include "Game/Render/RenderTexture.hpp"
#include "Game/Screen/ButtonPaneController.hpp"
#include "Game/Screen/NebulaMenuFocus.hpp"
#include "Game/Screen/NebulaUi.hpp"
#include "Game/Screen/LayoutManager.hpp"
#include "Game/System/Arenas.hpp"
#include "Game/System/NebulaArena.hpp"
#include "Game/Util/LayoutUtil.hpp"
#include "Game/Util/ObjUtil.hpp"
#include "Game/Util/SoundUtil.hpp"
#include <Game/Ui/Pane.hpp>
#include <Game/Ui/Picture.hpp>
#include <Game/Ui/TextBox.hpp>
#include <Game/Ui/TexMap.hpp>
#include <cstring>
#include <nebula_cooked_texture.h>
#include "Game/System/LumaCore.hpp"

namespace {
    const char cStackLayoutName[] = "NebulaMainMenuButton";
    const char cGitHubLayoutName[] = "NebulaGitHubButton";

    const char* layoutNameFor(NebulaMainMenuButton::Kind kind) {
        return kind == NebulaMainMenuButton::Kind_GitHub ? cGitHubLayoutName : cStackLayoutName;
    }

    Ui::TextBox* asTextBox(Ui::Pane* pPane) {
        return Ui::PaneCast< Ui::TextBox >(pPane);
    }

    void setPillMiddle(const LayoutActor* pActor, const char* pMiddle, const char* pRight, const char* pLeft, f32 width) {
        Ui::Pane* pPane = MR::getPane(pActor, pMiddle);
        if (pPane != nullptr) {
            pPane->mSize.width = width;
        }
        if ((pPane = MR::getPane(pActor, pRight)) != nullptr) {
            pPane->mTranslate.x = width * 0.5f;
        }
        if ((pPane = MR::getPane(pActor, pLeft)) != nullptr) {
            pPane->mTranslate.x = -width * 0.5f;
        }
    }

    f32 sdfCircle(f32 x, f32 y, f32 cx, f32 cy, f32 radius) {
        const f32 dx = x - cx;
        const f32 dy = y - cy;
        return __builtin_sqrtf(dx * dx + dy * dy) - radius;
    }

    f32 sdfRoundRect(f32 x, f32 y, f32 cx, f32 cy, f32 halfW, f32 halfH, f32 corner) {
        const f32 dx = __builtin_fabsf(x - cx) - halfW + corner;
        const f32 dy = __builtin_fabsf(y - cy) - halfH + corner;
        const f32 ax = dx > 0.0f ? dx : 0.0f;
        const f32 ay = dy > 0.0f ? dy : 0.0f;
        const f32 outside = __builtin_sqrtf(ax * ax + ay * ay) - corner;
        const f32 inside = (dx > dy ? dx : dy);
        return outside > 0.0f ? outside : inside;
    }

    f32 min2(f32 a, f32 b) {
        return a < b ? a : b;
    }

    f32 octocatSdf(f32 x, f32 y) {
        // White GitHub Octocat silhouette in 0..64 space (crisp vector SDF).
        f32 d = sdfCircle(x, y, 32.0f, 30.0f, 13.5f);
        d = min2(d, sdfRoundRect(x, y, 32.0f, 47.0f, 11.0f, 9.0f, 4.0f));
        d = min2(d, sdfCircle(x, y, 22.0f, 17.0f, 4.5f));
        d = min2(d, sdfCircle(x, y, 42.0f, 17.0f, 4.5f));
        d = min2(d, sdfCircle(x, y, 18.0f, 46.0f, 5.0f));
        return d;
    }

    struct GitHubIconTexture {
        u8* mRecord = nullptr;
        u32 mRoom = 0u;
        Ui::TexMap mMap;
        bool mReady = false;

        void ensure() {
            if (mReady) {
                return;
            }
            const u32 kSide = 64u;
            const u32 room = NEBULA_TEXTURE_HEADER + kSide * kSide * 4u;
            mRecord = static_cast< u8* >(NebulaArena::alloc(room, 16, Arenas::permanent()));
            if (mRecord == nullptr) {
                return;
            }
            mRoom = room;
            nebula_texture_init(mRecord, kSide, kSide, 1u, NEBULA_TEXTURE_RGBA8, 0u);
            u8* pTexels = mRecord + NEBULA_TEXTURE_HEADER;
            for (u32 py = 0; py < kSide; py++) {
                for (u32 px = 0; px < kSide; px++) {
                    const f32 dist = octocatSdf(static_cast< f32 >(px) + 0.5f, static_cast< f32 >(py) + 0.5f);
                    const f32 alpha = NebulaUi::clamp(0.5f - dist, 0.0f, 1.0f);
                    const u8 a = static_cast< u8 >(alpha * 255.0f + 0.5f);
                    u8* pOut = pTexels + (py * kSide + px) * 4u;
                    pOut[0] = a;
                    pOut[1] = a;
                    pOut[2] = a;
                    pOut[3] = a;
                }
            }
            RenderTexture::rewritten(mRecord, room);
            mMap.SetImage(mRecord);
            mMap.SetSize(static_cast< u16 >(kSide), static_cast< u16 >(kSide));
            mMap.SetTexelFormat(Ui::TexMap::TEXEL_RGBA8);
            mMap.SetWrapMode(NEBULA_WRAP_CLAMP, NEBULA_WRAP_CLAMP);
            mMap.SetMipMap(false);
            mMap.SetFilter(NEBULA_FILTER_LINEAR, NEBULA_FILTER_LINEAR);
            mMap.SetLOD(0.0f, 0.0f);
            mReady = true;
        }
    };

    GitHubIconTexture sGitHubIcon;
};  // namespace

NebulaMainMenuButton::NebulaMainMenuButton(const char* pName, Kind kind)
    : LayoutActor(pName, true), mButton(nullptr), mGitHubMark(nullptr), mKind(kind), mIsDecided(false) {
    lumacore::setClass(this, lumacore::kClassId< NebulaMainMenuButton >);
}

void NebulaMainMenuButton::init(const TableIter& /*rIter*/) {
    initLayoutManager("FileSelect", 1);

    LayoutManager* pManager = getLayoutManager();
    const char* const pLayoutName = layoutNameFor(mKind);
    const u32 nameSize = static_cast< u32 >(strlen(pLayoutName)) + 1u;
    delete[] pManager->mLayoutName;
    pManager->mLayoutName = new char[nameSize];
    memcpy(pManager->mLayoutName, pLayoutName, nameSize);

    MR::hidePane(this, "CopyButton");
    MR::hidePane(this, "MiiButton");
    MR::hidePane(this, "DeleteButton");
    MR::hidePane(this, "P2ManualButton");
    MR::createAndAddPaneCtrl(this, "StartButton", 1);

    mButton = new ButtonPaneController(this, "StartButton", "BoxStartButton", 0, true);
    mButton->mDisappearsAfterDecide = false;
    MR::connectToSceneLayout(this);
    if (mKind == Kind_GitHub) {
        hideLabel();
        layoutGitHubMark();
    }
    LayoutActor::appear();
    mButton->forceToHide();
}

void NebulaMainMenuButton::hideLabel() {
    Ui::Pane* pTextParent = MR::getPane(this, "StartButtonTxt");
    if (pTextParent == nullptr) {
        return;
    }
    for (Ui::Pane* pChild : pTextParent->GetChildList()) {
        pChild->SetVisible(false);
    }
}

void NebulaMainMenuButton::layoutGitHubMark() {
    setPillMiddle(this, "PicCButton", "PicRButton", "PicLButton", 0.0f);
    setPillMiddle(this, "PicCFrame", "PicRFrame", "PicLFrame", 0.0f);
    setPillMiddle(this, "PicCShine", "PicRShine", "PicLShine", 0.0f);
    static const char* const cHide[] = {"PicCButton", "PicLButton", "PicCFrame", "PicLFrame", "PicCShine", "PicLShine"};
    for (const char* pName : cHide) {
        if (Ui::Pane* pPane = MR::getPane(this, pName)) {
            pPane->SetVisible(false);
        }
    }
    sGitHubIcon.ensure();
    Ui::Pane* pSButton = MR::getPane(this, "SButton");
    if (pSButton == nullptr || !sGitHubIcon.mReady) {
        return;
    }
    if (mGitHubMark == nullptr) {
        mGitHubMark = NebulaUi::makePicture(pSButton, "NsGitHubMark", &sGitHubIcon.mMap);
    }
    if (mGitHubMark != nullptr) {
        const f32 side = 26.0f;
        mGitHubMark->mSize = Ui::Size(side, side);
        mGitHubMark->mTranslate.set(0.0f, 0.0f, 0.0f);
        mGitHubMark->SetVisible(true);
    }
}

void NebulaMainMenuButton::setLabel(const char16_t* pLabel) {
    if (mKind == Kind_GitHub) {
        return;
    }
    MR::setTextBoxMessageRecursive(this, "StartButtonTxt", pLabel);
}

void NebulaMainMenuButton::layOutPill(f32 labelWidth, f32 scale) {
    Ui::Pane* pStart = MR::getPane(this, "StartButton");
    Ui::Pane* pPicture = MR::getPane(this, "PicSButton");
    Ui::Pane* pMiddle = MR::getPane(this, "PicCButton");
    Ui::Pane* pCap = MR::getPane(this, "PicRButton");
    Ui::Pane* pBound = MR::getPane(this, "BoxStartButton");
    if (pStart == nullptr || pPicture == nullptr || pMiddle == nullptr || pCap == nullptr) {
        return;
    }
    const f32 pictureScale = pPicture->mScale.x;
    const f32 cap = pCap->mSize.width * pCap->mScale.x;
    const f32 middle = labelWidth / pictureScale;
    setPillMiddle(this, "PicCFrame", "PicRFrame", "PicLFrame", middle);
    setPillMiddle(this, "PicCButton", "PicRButton", "PicLButton", middle);
    setPillMiddle(this, "PicCShine", "PicRShine", "PicLShine", middle);
    setPillMiddle(this, "ShaCButton", "ShaRButton", "ShaLButton", middle);
    if (pBound != nullptr) {
        pBound->mSize.width = pictureScale * (middle + cap * 2.0f);
    }
    pStart->mScale.set(scale, scale);
}

f32 NebulaMainMenuButton::pillHeight() const {
    Ui::Pane* pPicture = MR::getPane(this, "PicSButton");
    Ui::Pane* pMiddle = MR::getPane(this, "PicCButton");
    Ui::Pane* pStart = MR::getPane(this, "StartButton");
    if (pPicture == nullptr || pMiddle == nullptr || pStart == nullptr) {
        return 40.0f;
    }
    return pMiddle->mSize.height * pPicture->mScale.y * pStart->mScale.y;
}

void NebulaMainMenuButton::layOutAt(const Vec2f& rCentre, f32 scale) {
    Ui::Pane* pStart = MR::getPane(this, "StartButton");
    Ui::Pane* pTextParent = MR::getPane(this, "StartButtonTxt");
    if (pStart == nullptr || pTextParent == nullptr) {
        return;
    }
    Ui::TextBox* pLabel = nullptr;
    for (Ui::Pane* pChild : pTextParent->GetChildList()) {
        Ui::TextBox* pText = asTextBox(pChild);
        if (pText != nullptr && MR::isEqualStringPrefix(pText->mName, "Txt")) {
            pLabel = pText;
        }
    }
    if (pLabel == nullptr) {
        return;
    }
    const Ui::Rect rect = pLabel->GetTextDrawRect();
    const f32 labelWidth = rect.right - rect.left;
    layOutPill(labelWidth, scale);
    pStart->mTranslate.set(rCentre.x, rCentre.y, 0.0f);
}

void NebulaMainMenuButton::layOutCircleAt(const Vec2f& rCentre, f32 diameter) {
    Ui::Pane* pStart = MR::getPane(this, "StartButton");
    if (pStart == nullptr) {
        return;
    }
    const f32 scale = diameter / 48.0f;
    layOutPill(0.0f, scale);
    pStart->mTranslate.set(rCentre.x, rCentre.y, 0.0f);
    layoutGitHubMark();
}

void NebulaMainMenuButton::appearButton() {
    mIsDecided = false;
    mButton->appear();
}

void NebulaMainMenuButton::disappearButton() {
    if (!mButton->isHidden()) {
        mButton->disappear();
    }
}

void NebulaMainMenuButton::control() {
    if (mButton->isPointingTrigger()) {
        MR::startSystemSE("SE_SY_BUTTON_CURSOR_ON");
    }
    if (!mIsDecided && mButton->trySelect()) {
        mIsDecided = true;
    }
    mButton->update();
}

bool NebulaMainMenuButton::isDecided() const {
    return mIsDecided;
}

void NebulaMainMenuButton::resume() {
    mIsDecided = false;
    mButton->forceToWait();
}

void NebulaMainMenuButton::padDecide() {
    if (mButton->isHidden() || mIsDecided) {
        return;
    }
    mIsDecided = true;
}

void NebulaMainMenuButton::offerMenuFocus() {
    if (!mButton->isHidden()) {
        NebulaMenuFocus::offer(mButton);
    }
}

bool NebulaMainMenuButton::takeMenuFocus() {
    if (!mButton->isWait() && !mButton->isNotPointing()) {
        return false;
    }
    NebulaMenuFocus::setFocus(mButton);
    return true;
}