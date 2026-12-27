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
#include "NebulaGitHubOctocat.inc"
#include <galaxy/main_menu.h>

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

    struct GitHubCircleTexture {
        u8* mRecord = nullptr;
        u32 mRoom = 0u;
        Ui::TexMap mMap;
        bool mReady = false;

        void ensure() {
            if (mReady) {
                return;
            }
            const u32 kSide = 96u;
            const u32 room = NEBULA_TEXTURE_HEADER + kSide * kSide * 4u;
            mRecord = static_cast< u8* >(NebulaArena::alloc(room, 16, Arenas::permanent()));
            if (mRecord == nullptr) {
                return;
            }
            mRoom = room;
            nebula_texture_init(mRecord, kSide, kSide, 1u, NEBULA_TEXTURE_RGBA8, 0u);
            u8* pTexels = mRecord + NEBULA_TEXTURE_HEADER;
            const f32 centre = static_cast< f32 >(kSide) * 0.5f - 0.5f;
            const f32 outerR = centre - 1.0f;
            const f32 rimInner = outerR - 5.0f;
            const f32 faceR = outerR - 7.0f;
            for (u32 py = 0; py < kSide; py++) {
                for (u32 px = 0; px < kSide; px++) {
                    const f32 dx = static_cast< f32 >(px) - centre;
                    const f32 dy = static_cast< f32 >(py) - centre;
                    const f32 dist = __builtin_sqrtf(dx * dx + dy * dy);
                    u8 r = 0u;
                    u8 g = 0u;
                    u8 b = 0u;
                    u8 a = 0u;
                    if (dist <= outerR + 4.0f) {
                        const f32 shade = 0.92f + 0.08f * (1.0f - (dy + centre) / static_cast< f32 >(kSide));
                        if (dist > outerR && dist <= outerR + 4.0f) {
                            const f32 t = (dist - outerR) / 4.0f;
                            a = static_cast< u8 >((1.0f - t) * 48.0f);
                            r = g = b = 0u;
                        } else if (dist > rimInner && dist <= outerR) {
                            const f32 t = (dist - rimInner) / (outerR - rimInner);
                            r = static_cast< u8 >(80.0f + t * 60.0f);
                            g = static_cast< u8 >(200.0f + t * 40.0f);
                            b = static_cast< u8 >(245.0f);
                            a = 255u;
                        } else if (dist <= faceR) {
                            const f32 v = shade > 1.0f ? 1.0f : shade;
                            r = g = b = static_cast< u8 >(v * 255.0f + 0.5f);
                            a = 255u;
                        } else {
                            const f32 t = (dist - faceR) / (rimInner - faceR);
                            r = g = b = static_cast< u8 >((shade * 0.85f + 0.15f * t) * 255.0f + 0.5f);
                            a = 255u;
                        }
                    }
                    u8* pOut = pTexels + (py * kSide + px) * 4u;
                    pOut[0] = r;
                    pOut[1] = g;
                    pOut[2] = b;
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

    struct GitHubMarkTexture {
        u8* mRecord = nullptr;
        u32 mRoom = 0u;
        Ui::TexMap mMap;
        bool mReady = false;

        void ensure() {
            if (mReady) {
                return;
            }
            const u32 kSide = 96u;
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
                    const u8 alpha = kGitHubOctocatAlpha[py * kSide + px];
                    u8* pOut = pTexels + (py * kSide + px) * 4u;
                    pOut[0] = 31u;
                    pOut[1] = 35u;
                    pOut[2] = 40u;
                    pOut[3] = alpha;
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

    GitHubCircleTexture sGitHubCircle;
    GitHubMarkTexture sGitHubMarkTex;
};  // namespace

NebulaMainMenuButton::NebulaMainMenuButton(const char* pName, Kind kind)
    : LayoutActor(pName, true), mButton(nullptr), mCircleFace(nullptr), mGitHubMark(nullptr), mKind(kind), mIsDecided(false),
      mGitHubHighlight(0.0f), mStackLaidOut(false), mStackCentre(0.0f, 0.0f), mStackMiddleWidth(0.0f), mStackScale(1.0f) {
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
        layoutGitHubChrome(48.0f);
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

void NebulaMainMenuButton::layoutGitHubChrome(f32 diameter) {
    static const char* const cHide[] = {"PicCButton", "PicLButton", "PicRButton", "PicCFrame", "PicLFrame", "PicRFrame",
                                        "PicCShine", "PicLShine", "PicRShine", "ShaCButton", "ShaLButton", "ShaRButton"};
    for (const char* pName : cHide) {
        if (Ui::Pane* pPane = MR::getPane(this, pName)) {
            pPane->SetVisible(false);
        }
    }
    sGitHubCircle.ensure();
    sGitHubMarkTex.ensure();
    Ui::Pane* pSButton = MR::getPane(this, "SButton");
    if (pSButton == nullptr || !sGitHubCircle.mReady || !sGitHubMarkTex.mReady) {
        return;
    }
    if (mCircleFace == nullptr) {
        mCircleFace = NebulaUi::makePicture(pSButton, "NsGitHubCircle", &sGitHubCircle.mMap);
    }
    if (mGitHubMark == nullptr) {
        mGitHubMark = NebulaUi::makePicture(pSButton, "NsGitHubMark", &sGitHubMarkTex.mMap);
    }
    if (mCircleFace != nullptr) {
        mCircleFace->mSize = Ui::Size(diameter, diameter);
        mCircleFace->mTranslate.set(0.0f, 0.0f, 0.0f);
        mCircleFace->SetVisible(true);
    }
    if (mGitHubMark != nullptr) {
        const f32 mark = diameter * 0.64f;
        mGitHubMark->mSize = Ui::Size(mark, mark);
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
    if (pPicture == nullptr || pMiddle == nullptr) {
        return 40.0f;
    }
    return galaxy::main_menu::pill_height_from_authored(pMiddle->mSize.height, pPicture->mScale.y, stackScale());
}

f32 NebulaMainMenuButton::labelMiddleWidth(f32 /*scale*/) const {
    Ui::Pane* pTextParent = MR::getPane(this, "StartButtonTxt");
    if (pTextParent == nullptr) {
        return 0.0f;
    }
    Ui::TextBox* pLabel = nullptr;
    for (Ui::Pane* pChild : pTextParent->GetChildList()) {
        Ui::TextBox* pText = asTextBox(pChild);
        if (pText != nullptr && MR::isEqualStringPrefix(pText->mName, "Txt")) {
            pLabel = pText;
        }
    }
    if (pLabel == nullptr) {
        return 0.0f;
    }
    const Ui::Rect rect = pLabel->GetTextDrawRect();
    return rect.right - rect.left;
}

f32 NebulaMainMenuButton::stackScale() const {
    if (mKind == Kind_GitHub) {
        return 1.0f;
    }
    Ui::Pane* pTextParent = MR::getPane(this, "StartButtonTxt");
    Ui::TextBox* pSecondary = asTextBox(MR::getPane(this, "TxtCopy"));
    if (pTextParent == nullptr || pSecondary == nullptr) {
        return 1.0f;
    }
    Ui::TextBox* pLabel = nullptr;
    for (Ui::Pane* pChild : pTextParent->GetChildList()) {
        Ui::TextBox* pText = asTextBox(pChild);
        if (pText != nullptr && MR::isEqualStringPrefix(pText->mName, "Txt")) {
            pLabel = pText;
        }
    }
    if (pLabel == nullptr || !(pLabel->mFontSize.height > 0.0f)) {
        return 1.0f;
    }
    return pSecondary->mFontSize.height / pLabel->mFontSize.height;
}

void NebulaMainMenuButton::resetRootPane() {
    if (LayoutManager* pManager = getLayoutManager()) {
        if (pManager->mLayout != nullptr && pManager->mLayout->mpRootPane != nullptr) {
            pManager->mLayout->mpRootPane->mTranslate.set(0.0f, 0.0f, 0.0f);
            pManager->mLayout->mpRootPane->mScale.set(1.0f, 1.0f);
        }
    }
}

void NebulaMainMenuButton::layOutStackAt(const Vec2f& rCentre, f32 uniformMiddleWidth, f32 scale) {
    Ui::Pane* pStart = MR::getPane(this, "StartButton");
    Ui::Pane* pButton = MR::getPane(this, "SButton");
    if (pStart == nullptr) {
        return;
    }
    mStackLaidOut = true;
    mStackCentre = rCentre;
    mStackMiddleWidth = uniformMiddleWidth;
    mStackScale = scale;
    resetRootPane();
    layOutPill(uniformMiddleWidth, scale);
    pStart->mTranslate.set(0.0f, rCentre.y, 0.0f);
    pStart->mScale.set(scale, scale);
    if (pButton != nullptr) {
        pButton->mTranslate.x = 0.0f;
    }
}

void NebulaMainMenuButton::layOutGitHubCorner(f32 diameter) {
    Ui::Pane* pRoot = getLayoutManager()->mLayout->mpRootPane;
    Ui::Pane* pStart = MR::getPane(this, "StartButton");
    Ui::Pane* pButton = MR::getPane(this, "SButton");
    Ui::Pane* pPicture = MR::getPane(this, "PicSButton");
    Ui::Pane* pMiddle = MR::getPane(this, "PicCButton");
    Ui::Pane* pBound = MR::getPane(this, "BoxStartButton");
    if (pRoot == nullptr || pStart == nullptr || pButton == nullptr || pPicture == nullptr || pMiddle == nullptr) {
        return;
    }
    const f32 height = pMiddle->mSize.height * pPicture->mScale.y;
    const f32 startX = pStart->mTranslate.x;
    const f32 startY = pStart->mTranslate.y;
    const f32 inset = pRoot->mSize.height * 0.5f + startY - height * 0.5f;
    layoutGitHubChrome(diameter);
    if (pBound != nullptr) {
        pBound->mSize.width = diameter;
        pBound->mSize.height = diameter;
    }
    mStackLaidOut = false;
    pStart->mScale.set(1.0f, 1.0f);
    pStart->mTranslate.y = -pRoot->mSize.height * 0.5f + inset + diameter * 0.5f;
    pStart->mTranslate.x = startX;
    pButton->mTranslate.x = pRoot->mSize.width * 0.5f - inset - diameter * 0.5f - startX;
    pButton->mTranslate.y = 0.0f;
}

void NebulaMainMenuButton::applyLaidOutPlacement() {
    if (mKind == Kind_GitHub) {
        return;
    }
    if (mStackLaidOut) {
        layOutStackAt(mStackCentre, mStackMiddleWidth, mStackScale);
    }
}

void NebulaMainMenuButton::calcAnim() {
    LayoutActor::calcAnim();
    applyLaidOutPlacement();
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

void NebulaMainMenuButton::updateGitHubHighlight() {
    const bool highlighted =
        mButton->isPointing() || (NebulaMenuFocus::isActive() && NebulaMenuFocus::isFocused(mButton));
    const f32 target = highlighted ? 1.0f : 0.0f;
    mGitHubHighlight += (target - mGitHubHighlight) * 0.22f;
    if (mGitHubHighlight < 0.001f && target == 0.0f) {
        mGitHubHighlight = 0.0f;
    } else if (mGitHubHighlight > 0.999f && target == 1.0f) {
        mGitHubHighlight = 1.0f;
    }
    const f32 scale = 1.0f + 0.1f * mGitHubHighlight;
    if (Ui::Pane* pStart = MR::getPane(this, "StartButton")) {
        pStart->mScale.set(scale, scale);
    }
    if (mCircleFace != nullptr) {
        const f32 glow = 1.0f + 0.06f * mGitHubHighlight;
        mCircleFace->SetAlpha(0.88f + 0.12f * mGitHubHighlight);
        mCircleFace->mScale.set(glow, glow);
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
    if (mKind == Kind_GitHub) {
        updateGitHubHighlight();
    }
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