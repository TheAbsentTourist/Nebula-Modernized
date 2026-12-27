#include "Game/Screen/NebulaMainMenu.hpp"

#include "Game/Map/FileSelector.hpp"
#include "Game/Render/RenderTexture.hpp"
#include "Game/Screen/LayoutCoreUtil.hpp"
#include "Game/Screen/LayoutManager.hpp"
#include "Game/Screen/NebulaMenuFocus.hpp"
#include "Game/Screen/NebulaPaneKit.hpp"
#include "Game/Screen/NebulaUi.hpp"
#include "Game/Screen/TitleSequenceProduct.hpp"
#include "Game/System/Arenas.hpp"
#include "Game/System/LumaCore.hpp"
#include "Game/System/NebulaArena.hpp"
#include "Game/System/UserFile.hpp"
#include "Game/Util/LayoutUtil.hpp"
#include "Game/Util/ObjUtil.hpp"
#include "Game/Util/PlayerInputUtil.hpp"
#include "Game/Util/SoundUtil.hpp"
#include "Game/Util/StarPointerUtil.hpp"
#include "Game/Util/StringUtil.hpp"
#include <Game/Ui/Layout.hpp>
#include <Game/Ui/Pane.hpp>
#include <Game/Ui/Picture.hpp>
#include <Game/Ui/TexMap.hpp>
#include <Game/Ui/TextBox.hpp>
#include <galaxy/main_menu.h>
#include <cstring>
#include <nebula_cooked_texture.h>
#include <nebula_module.h>
#include "NebulaGitHubOctocat.inc"

using namespace NebulaUi;

namespace {
    const u32 cButtonText = 0x505050FFu;
    const f32 cGitHubMarkShare = 0.64f;

    struct PaneVerticalSpan {
        f32 mMinY = 0.0f;
        f32 mMaxY = 0.0f;
        bool mValid = false;
    };

    struct PaneScreenXform {
        f32 mX = 0.0f;
        f32 mY = 0.0f;
        f32 mScaleX = 1.0f;
        f32 mScaleY = 1.0f;
    };

    bool paneHasName(const Ui::Pane* pPane, const char* pName) {
        return pPane != nullptr && pName != nullptr && pPane->mName != nullptr && MR::isEqualString(pPane->mName, pName);
    }

    bool isLogoArtPaneName(const Ui::Pane* pPane) {
        return paneHasName(pPane, "PicLogo") || paneHasName(pPane, "PicLogoGalaxy");
    }

    bool isNonLogoArtPaneName(const Ui::Pane* pPane) {
        return paneHasName(pPane, "PicNintendo") || paneHasName(pPane, "PicFlash") || paneHasName(pPane, "PicBloomA") ||
               paneHasName(pPane, "PicBloomB");
    }

    void unionSpanY(PaneVerticalSpan* pSpan, f32 bottom, f32 top) {
        if (!pSpan->mValid) {
            pSpan->mMinY = bottom;
            pSpan->mMaxY = top;
            pSpan->mValid = true;
            return;
        }
        if (bottom < pSpan->mMinY) {
            pSpan->mMinY = bottom;
        }
        if (top > pSpan->mMaxY) {
            pSpan->mMaxY = top;
        }
    }

    void unionPaneVerticalSpan(PaneVerticalSpan* pSpan, const Ui::Pane* pPane, f32 parentX, f32 parentY, f32 parentScaleX,
                               f32 parentScaleY, bool namedArtOnly, bool insideArt) {
        if (pPane == nullptr || isNonLogoArtPaneName(pPane)) {
            return;
        }
        const bool artPane = insideArt || isLogoArtPaneName(pPane);
        if (!pPane->IsVisible() && !(namedArtOnly && artPane)) {
            return;
        }
        const f32 localX = parentX + pPane->mTranslate.x * parentScaleX;
        const f32 localY = parentY + pPane->mTranslate.y * parentScaleY;
        const f32 scaleX = parentScaleX * pPane->mScale.x;
        const f32 scaleY = parentScaleY * pPane->mScale.y;
        const bool art = artPane;
        if (!namedArtOnly || art) {
            const f32 drawHeight = pPane->GetDrawSize().height * scaleY;
            if (drawHeight > 0.0f) {
                const f32 half = drawHeight * 0.5f;
                unionSpanY(pSpan, localY - half, localY + half);
            }
        }
        for (const Ui::Pane* pChild : pPane->GetChildList()) {
            unionPaneVerticalSpan(pSpan, pChild, localX, localY, scaleX, scaleY, namedArtOnly, art);
        }
    }

    bool measureTitleLogoArt(Ui::Pane* pLogoPane, f32* pHeight, f32* pCenterY) {
        if (pLogoPane == nullptr || pHeight == nullptr || pCenterY == nullptr) {
            return false;
        }
        const Vec3f savedTranslate = pLogoPane->mTranslate;
        const Vec2f savedScale = pLogoPane->mScale;
        pLogoPane->mTranslate.set(0.0f, 0.0f, 0.0f);
        pLogoPane->mScale.set(1.0f, 1.0f);

        PaneVerticalSpan span;
        for (const Ui::Pane* pChild : pLogoPane->GetChildList()) {
            unionPaneVerticalSpan(&span, pChild, 0.0f, 0.0f, 1.0f, 1.0f, true, false);
        }
        pLogoPane->mTranslate = savedTranslate;
        pLogoPane->mScale = savedScale;

        if (span.mValid) {
            *pHeight = span.mMaxY - span.mMinY;
            *pCenterY = (span.mMinY + span.mMaxY) * 0.5f;
            return *pHeight > 0.0f;
        }
        const f32 height = pLogoPane->mSize.height;
        if (height > 0.0f) {
            *pHeight = height;
            *pCenterY = 0.0f;
            return true;
        }
        return false;
    }

    PaneScreenXform parentScreenXform(const Ui::Pane* pPane) {
        PaneScreenXform out;
        if (pPane == nullptr) {
            return out;
        }
        const Ui::Pane* pParent = pPane->GetParent();
        if (pParent == nullptr) {
            return out;
        }
        const PaneScreenXform ancestor = parentScreenXform(pParent);
        out.mX = ancestor.mX + pParent->mTranslate.x * ancestor.mScaleX;
        out.mY = ancestor.mY + pParent->mTranslate.y * ancestor.mScaleY;
        out.mScaleX = ancestor.mScaleX * pParent->mScale.x;
        out.mScaleY = ancestor.mScaleY * pParent->mScale.y;
        return out;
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
        if (paneHasName(pSubtree, pName)) {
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
            const bool keep = paneSubtreeContains(pChild, pLogoPane) || paneSubtreeHasName(pChild, "PicFlash") ||
                              paneSubtreeHasName(pChild, "PicNintendo");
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
        if (Ui::Pane* pNintendo = MR::getPane(pLogo, "PicNintendo")) {
            MR::showPaneRecursive(pNintendo);
            pNintendo->SetVisible(true);
        }
    }

    void applyCopyrightPaneTransform(LayoutActor* pLogo, const galaxy::main_menu::VerticalLayout& rLayout, f32 authoredScaleX,
                                     f32 authoredScaleY) {
        Ui::Pane* pNintendo = MR::getPane(pLogo, "PicNintendo");
        if (pNintendo == nullptr) {
            return;
        }
        pNintendo->SetVisible(true);
        const PaneScreenXform parent = parentScreenXform(pNintendo);
        pNintendo->mScale.set(galaxy::main_menu::copyright_pane_local_scale(authoredScaleX, parent.mScaleX),
                              galaxy::main_menu::copyright_pane_local_scale(authoredScaleY, parent.mScaleY));
        pNintendo->mTranslate.set(galaxy::main_menu::copyright_pane_local_x(parent.mX, parent.mScaleX),
                                  galaxy::main_menu::copyright_pane_local_y(rLayout.copyright_center_y, parent.mY, parent.mScaleY), 0.0f);
    }

    void applyTitleLogoPaneTransform(LayoutActor* pLogo, const galaxy::main_menu::VerticalLayout& rLayout, f32 artCenterY,
                                     f32 copyrightScaleX, f32 copyrightScaleY) {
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

        const f32 logoScale = rLayout.logo_scale > 0.0f ? rLayout.logo_scale : 1.0f;
        pLogoPane->mScale.set(logoScale, logoScale);
        pLogoPane->mTranslate.set(0.0f, galaxy::main_menu::logo_pane_translate_y(rLayout.logo_center_y, artCenterY, logoScale), 0.0f);
        applyCopyrightPaneTransform(pLogo, rLayout, copyrightScaleX, copyrightScaleY);
    }

    void refreshTitleLogoDrawMatrices(LayoutManager* pManager) {
        if (pManager == nullptr || pManager->mLayout == nullptr) {
            return;
        }
        pManager->mLayout->CalculateMtx(pManager->mDrawInfo);
        pManager->copyPaneMtxRefs();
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

    void offerTargetAt(const void* pKey, f32 layoutX, f32 layoutY) {
        Vec2f screen;
        MR::convertLayoutPosToScreenPos(&screen, Vec2f(layoutX, layoutY));
        NebulaMenuFocus::offerTarget(pKey, screen);
    }

    void applyLogoGlow(LayoutActor* pLogo, const f32 alpha) {
        if (pLogo == nullptr) {
            return;
        }
        MR::setPaneAlphaFloat(pLogo, "PicFlash", alpha);
        MR::setPaneAlphaFloat(pLogo, "PicBloomA", alpha);
        MR::setPaneAlphaFloat(pLogo, "PicBloomB", alpha);
    }
};  // namespace

void NebulaMainMenuDetail::LogoLayout::setPlacement(const galaxy::main_menu::VerticalLayout& layout, const bool enabled) {
    mPlacement = layout;
    mPlacementEnabled = enabled;
}

void NebulaMainMenuDetail::LogoLayout::setLogoArtMetrics(const f32 artCenterY, const f32 copyrightScaleX, const f32 copyrightScaleY) {
    mLogoArtCenterY = artCenterY;
    mCopyrightScaleX = copyrightScaleX;
    mCopyrightScaleY = copyrightScaleY;
}

void NebulaMainMenuDetail::LogoLayout::calcAnim() {
    LayoutActor::calcAnim();
    if (!mPlacementEnabled) {
        return;
    }
    applyTitleLogoPaneTransform(this, mPlacement, mLogoArtCenterY, mCopyrightScaleX, mCopyrightScaleY);
    refreshTitleLogoDrawMatrices(getLayoutManager());
}

NebulaMainMenuScreen::NebulaMainMenuScreen()
    : LayoutActor("NebulaMainMenuScreen", true), mTextKit(nullptr), mButtonKit(nullptr), mRoot(nullptr), mPlay(nullptr), mSettings(nullptr),
      mQuit(nullptr), mGitHub(nullptr), mGitHubFace(nullptr), mGitHubMark(nullptr), mLayout(), mHovered(galaxy::main_menu::MenuButton::Play),
      mFocused(galaxy::main_menu::MenuButton::Play), mDecided(galaxy::main_menu::MenuButton::Play), mPrevHovered(galaxy::main_menu::MenuButton::Play),
      mGitHubHighlight(0.0f), mPillWidth(galaxy::main_menu::kPillMinWidth), mBuilt(false), mHasHover(false), mHasFocus(false), mHasDecide(false),
      mScreenAlpha(1.0f) {
    lumacore::setClass(this, lumacore::kClassId< NebulaMainMenuScreen >);
}

void NebulaMainMenuScreen::init(const TableIter& /*rIter*/) {
    initLayoutManager("InformationWindow", 0);
    LayoutManager* pManager = getLayoutManager();
    static const char cLayoutName[] = "NebulaMainMenu";
    delete[] pManager->mLayoutName;
    pManager->mLayoutName = new char[sizeof(cLayoutName)];
    memcpy(pManager->mLayoutName, cLayoutName, sizeof(cLayoutName));
    MR::connectToSceneLayout(this);

    mTextKit = new NebulaPaneKit();
    mButtonKit = new NebulaPaneKit();
    mPlay = new Chip();
    mSettings = new Chip();
    mQuit = new Chip();
    memset(static_cast< void* >(mPlay), 0, sizeof(Chip));
    memset(static_cast< void* >(mSettings), 0, sizeof(Chip));
    memset(static_cast< void* >(mQuit), 0, sizeof(Chip));

    Pane* pRoot = pManager->mLayout != nullptr ? pManager->mLayout->mpRootPane : nullptr;
    Kits kits = {mTextKit, nullptr, mButtonKit};
    if (pRoot == nullptr || !mTextKit->init(pManager->mLayoutHolder, "InformationWindow", pManager->mLayout) ||
        !mButtonKit->init("BackButton", pManager->mLayout)) {
        nebula_log("NebulaMainMenuScreen: a layout or pane is missing\n");
        kill();
        return;
    }
    for (Ui::Pane* pChild : pRoot->GetChildList()) {
        pChild->SetVisible(false);
    }
    mRoot = makeScreenRoot(pRoot, "MmRoot");
    if (mRoot == nullptr || !makeChip(kits, mRoot, mPlay, "MmPlay", false, galaxy::main_menu::kPillTextSize, cButtonText) ||
        !makeChip(kits, mRoot, mSettings, "MmSet", false, galaxy::main_menu::kPillTextSize, cButtonText) ||
        !makeChip(kits, mRoot, mQuit, "MmQuit", false, galaxy::main_menu::kPillTextSize, cButtonText)) {
        nebula_log("NebulaMainMenuScreen: a menu pill is missing\n");
        kill();
        return;
    }
    mGitHub = makeGroup(mRoot, "MmGitHub");
    sGitHubCircle.ensure();
    sGitHubMarkTex.ensure();
    if (mGitHub == nullptr || !sGitHubCircle.mReady || !sGitHubMarkTex.mReady) {
        nebula_log("NebulaMainMenuScreen: the GitHub circle is missing\n");
        kill();
        return;
    }
    mGitHubFace = makePicture(mGitHub, "MmGhFace", &sGitHubCircle.mMap);
    mGitHubMark = makePicture(mGitHub, "MmGhMark", &sGitHubMarkTex.mMap);
    if (mGitHubFace == nullptr || mGitHubMark == nullptr) {
        nebula_log("NebulaMainMenuScreen: the GitHub pictures are missing\n");
        kill();
        return;
    }
    setInfluencedAlphaRecursive(mRoot, 0);
    mBuilt = true;
    kill();
}

f32 NebulaMainMenuScreen::pillHeight() const {
    return galaxy::main_menu::kPillHeight;
}

void NebulaMainMenuScreen::setLabels(const char16_t* pPlay, const char16_t* pSettings, const char16_t* pQuit) {
    if (!mBuilt) {
        return;
    }
    setText(mPlay->mText, pPlay);
    setText(mSettings->mText, pSettings);
    setText(mQuit->mText, pQuit);
    f32 playW = 0.0f;
    f32 playH = 0.0f;
    f32 settingsW = 0.0f;
    f32 settingsH = 0.0f;
    f32 quitW = 0.0f;
    f32 quitH = 0.0f;
    measure(mPlay->mText, 400.0f, &playW, &playH);
    measure(mSettings->mText, 400.0f, &settingsW, &settingsH);
    measure(mQuit->mText, 400.0f, &quitW, &quitH);
    f32 width = playW;
    if (settingsW > width) {
        width = settingsW;
    }
    if (quitW > width) {
        width = quitW;
    }
    width += galaxy::main_menu::kPillLabelPad;
    if (width < galaxy::main_menu::kPillMinWidth) {
        width = galaxy::main_menu::kPillMinWidth;
    }
    mPillWidth = width;
}

void NebulaMainMenuScreen::setLayout(const galaxy::main_menu::ScreenLayout& layout) {
    mLayout = layout;
    layoutControls();
}

void NebulaMainMenuScreen::placeChip(Chip& rChip, const galaxy::main_menu::HitRect& rRect, const bool focused) {
    rChip.mFocusLevel += ((focused ? 1.0f : 0.0f) - rChip.mFocusLevel) * 0.35f;
    const f32 grow = 1.0f + (galaxy::main_menu::kPillFocusScale - 1.0f) * rChip.mFocusLevel;
    rChip.mRoot->mTranslate = Vec3f(rRect.center_x, rRect.center_y, 0.0f);
    rChip.mRoot->mScale = Vec2f(grow, grow);
    rChip.mWidth = rRect.width;
    rChip.mHeight = rRect.height;
    shapeChip(rChip, rRect.width, rRect.height);
    rChip.mLayers[LayerShine]->SetVisible(rChip.mFocusLevel > 0.02f);
    rChip.mLayers[LayerShine]->SetAlpha(rChip.mFocusLevel * 0.7f);
}

void NebulaMainMenuScreen::layoutControls() {
    if (!mBuilt || mRoot == nullptr) {
        return;
    }
    const bool playFocus = (mHasHover && mHovered == galaxy::main_menu::MenuButton::Play) ||
                           (mHasFocus && mFocused == galaxy::main_menu::MenuButton::Play);
    const bool settingsFocus = (mHasHover && mHovered == galaxy::main_menu::MenuButton::Settings) ||
                               (mHasFocus && mFocused == galaxy::main_menu::MenuButton::Settings);
    const bool quitFocus = (mHasHover && mHovered == galaxy::main_menu::MenuButton::Quit) ||
                           (mHasFocus && mFocused == galaxy::main_menu::MenuButton::Quit);
    const bool githubFocus = (mHasHover && mHovered == galaxy::main_menu::MenuButton::GitHub) ||
                             (mHasFocus && mFocused == galaxy::main_menu::MenuButton::GitHub);
    placeChip(*mPlay, mLayout.play, playFocus);
    placeChip(*mSettings, mLayout.settings, settingsFocus);
    placeChip(*mQuit, mLayout.quit, quitFocus);

    const f32 target = githubFocus ? 1.0f : 0.0f;
    mGitHubHighlight += (target - mGitHubHighlight) * 0.22f;
    if (mGitHubHighlight < 0.001f && target == 0.0f) {
        mGitHubHighlight = 0.0f;
    } else if (mGitHubHighlight > 0.999f && target == 1.0f) {
        mGitHubHighlight = 1.0f;
    }
    const f32 githubScale = 1.0f + (galaxy::main_menu::kGitHubHighlightScale - 1.0f) * mGitHubHighlight;
    mGitHub->mTranslate = Vec3f(mLayout.github.center_x, mLayout.github.center_y, 0.0f);
    mGitHub->mScale = Vec2f(githubScale, githubScale);
    mGitHubFace->mSize = Ui::Size(mLayout.github.diameter, mLayout.github.diameter);
    mGitHubFace->mTranslate.set(0.0f, 0.0f, 0.0f);
    mGitHubFace->SetAlpha(0.88f + 0.12f * mGitHubHighlight);
    const f32 mark = mLayout.github.diameter * cGitHubMarkShare;
    mGitHubMark->mSize = Ui::Size(mark, mark);
    mGitHubMark->mTranslate.set(0.0f, 0.0f, 0.0f);
}

void NebulaMainMenuScreen::calcAnim() {
    LayoutActor::calcAnim();
    layoutControls();
}

void NebulaMainMenuScreen::showScreen() {
    if (!mBuilt) {
        return;
    }
    mHasDecide = false;
    mHasHover = false;
    mGitHubHighlight = 0.0f;
    appear();
    layoutControls();
}

void NebulaMainMenuScreen::hideScreen() {
    mHasDecide = false;
    mHasHover = false;
    mScreenAlpha = 1.0f;
    if (!MR::isDead(this)) {
        kill();
    }
}

void NebulaMainMenuScreen::setScreenAlpha(const f32 alpha) {
    mScreenAlpha = alpha;
    if (mBuilt && mRoot != nullptr) {
        mRoot->SetAlpha(alpha);
    }
}

void NebulaMainMenuScreen::readPointer(f32* pX, f32* pY, bool* pValid) const {
    *pValid = false;
    if (!MR::isStarPointerInScreen(PLAYER_1)) {
        return;
    }
    Vec2f screen = MR::getStarPointerScreenPositionOrEdge(PLAYER_1);
    Vec2f layout;
    MR::convertScreenPosToLayoutPos(&layout, screen);
    *pX = layout.x;
    *pY = layout.y;
    *pValid = true;
}

void NebulaMainMenuScreen::offerFocus() {
    if (!mBuilt || MR::isDead(this)) {
        return;
    }
    offerTargetAt(mPlay, mLayout.play.center_x, mLayout.play.center_y);
    offerTargetAt(mSettings, mLayout.settings.center_x, mLayout.settings.center_y);
    offerTargetAt(mQuit, mLayout.quit.center_x, mLayout.quit.center_y);
    offerTargetAt(mGitHub, mLayout.github.center_x, mLayout.github.center_y);
}

bool NebulaMainMenuScreen::takeFocus(galaxy::main_menu::MenuButton button) {
    mFocused = button;
    mHasFocus = true;
    const void* pKey = mPlay;
    if (button == galaxy::main_menu::MenuButton::Settings) {
        pKey = mSettings;
    } else if (button == galaxy::main_menu::MenuButton::Quit) {
        pKey = mQuit;
    } else if (button == galaxy::main_menu::MenuButton::GitHub) {
        pKey = mGitHub;
    }
    NebulaMenuFocus::setTargetFocus(pKey);
    return true;
}

void NebulaMainMenuScreen::decide(galaxy::main_menu::MenuButton button) {
    mDecided = button;
    mHasDecide = true;
    MR::startSystemSE("SE_SY_BUTTON_DECIDE");
}

bool NebulaMainMenuScreen::takeDecided(galaxy::main_menu::MenuButton* pButton) {
    if (!mHasDecide) {
        return false;
    }
    if (pButton != nullptr) {
        *pButton = mDecided;
    }
    mHasDecide = false;
    return true;
}

void NebulaMainMenuScreen::updateHighlight() {
    layoutControls();
}

void NebulaMainMenuScreen::control() {
    if (!mBuilt || MR::isDead(this)) {
        return;
    }
    f32 pointerX = 0.0f;
    f32 pointerY = 0.0f;
    bool pointerValid = false;
    readPointer(&pointerX, &pointerY, &pointerValid);
    galaxy::main_menu::MenuButton hit = galaxy::main_menu::MenuButton::Play;
    const bool hovering = pointerValid && galaxy::main_menu::hit_menu_button(mLayout, pointerX, pointerY, &hit);
    if (hovering) {
        if (!mHasHover || mPrevHovered != hit) {
            MR::startSystemSE("SE_SY_BUTTON_CURSOR_ON");
        }
        mHovered = hit;
        mPrevHovered = hit;
        mHasHover = true;
        if (!NebulaMenuFocus::isActive()) {
            takeFocus(hit);
        }
    } else {
        mHasHover = false;
    }

    if (NebulaMenuFocus::isActive()) {
        if (NebulaMenuFocus::isTargetFocused(mPlay)) {
            mFocused = galaxy::main_menu::MenuButton::Play;
            mHasFocus = true;
        } else if (NebulaMenuFocus::isTargetFocused(mSettings)) {
            mFocused = galaxy::main_menu::MenuButton::Settings;
            mHasFocus = true;
        } else if (NebulaMenuFocus::isTargetFocused(mQuit)) {
            mFocused = galaxy::main_menu::MenuButton::Quit;
            mHasFocus = true;
        } else if (NebulaMenuFocus::isTargetFocused(mGitHub)) {
            mFocused = galaxy::main_menu::MenuButton::GitHub;
            mHasFocus = true;
        }
    }

    if (!mHasDecide && MR::testPointerMenuPadDecideTrigger()) {
        if (NebulaMenuFocus::isActive() && mHasFocus) {
            decide(mFocused);
        } else if (mHasHover) {
            decide(mHovered);
        } else if (mHasFocus) {
            decide(mFocused);
        }
    }
    updateHighlight();
}

NebulaMainMenu::NebulaMainMenu()
    : mOwner(nullptr), mLogo(nullptr), mScreen(nullptr), mFocused(galaxy::main_menu::MenuButton::Play), mPendingAction(Action::None), mActive(false),
      mEntrance(galaxy::main_menu::MenuEntrance::None), mEntranceFrame(0), mMeasuredLogoArtHeight(0.0f), mMeasuredLogoArtCenterY(0.0f),
      mMeasuredCopyrightHeight(0.0f), mCopyrightAuthoredScaleX(1.0f), mCopyrightAuthoredScaleY(1.0f), mCopyrightAuthoredSaved(false), mScreenLayout() {}

NebulaMainMenu::~NebulaMainMenu() {
    kill();
}

void NebulaMainMenu::init(FileSelector* pOwner) {
    mOwner = pOwner;
    mLogo = new NebulaMainMenuDetail::LogoLayout();
    mLogo->kill();
    mScreen = new NebulaMainMenuScreen();
    mScreen->initWithoutIter();
    refreshPlayLabel();
}

void NebulaMainMenu::refreshPlayLabelText() {
    if (mOwner == nullptr || mScreen == nullptr) {
        return;
    }
    MR::Text16 play;
    MR::Text16 settings;
    MR::Text16 quit;
    NebulaUi::getText(play, playTextId(mOwner));
    NebulaUi::getText(settings, "SettingsTitle");
    NebulaUi::getText(quit, "Quit");
    mScreen->setLabels(play.c_str(), settings.c_str(), quit.c_str());
}

void NebulaMainMenu::refreshPlayLabel() {
    refreshPlayLabelText();
    layoutAll();
}

void NebulaMainMenu::syncLayout() {
    if (!mActive) {
        return;
    }
    layoutAll();
}

void NebulaMainMenu::measureLogoArt() {
    if (mLogo == nullptr) {
        return;
    }
    Ui::Pane* pLogoPane = MR::getPane(mLogo, "SMGTitleLogo");
    if (pLogoPane != nullptr) {
        f32 artHeight = 0.0f;
        f32 artCenterY = 0.0f;
        const bool measured = measureTitleLogoArt(pLogoPane, &artHeight, &artCenterY);
        mMeasuredLogoArtHeight = galaxy::main_menu::retained_measure(mMeasuredLogoArtHeight, artHeight, measured);
        if (measured) {
            mMeasuredLogoArtCenterY = artCenterY;
        }
    }
    if (!mCopyrightAuthoredSaved) {
        if (Ui::Pane* pNintendo = MR::getPane(mLogo, "PicNintendo")) {
            const Vec3f savedLogoTranslate = pLogoPane != nullptr ? pLogoPane->mTranslate : Vec3f(0.0f, 0.0f, 0.0f);
            const Vec2f savedLogoScale = pLogoPane != nullptr ? pLogoPane->mScale : Vec2f(1.0f, 1.0f);
            if (pLogoPane != nullptr) {
                pLogoPane->mTranslate.set(0.0f, 0.0f, 0.0f);
                pLogoPane->mScale.set(1.0f, 1.0f);
            }
            mCopyrightAuthoredScaleX = pNintendo->mScale.x;
            mCopyrightAuthoredScaleY = pNintendo->mScale.y;
            const PaneScreenXform parent = parentScreenXform(pNintendo);
            const f32 drawHeight = pNintendo->GetDrawSize().height * parent.mScaleY * pNintendo->mScale.y;
            mMeasuredCopyrightHeight =
                galaxy::main_menu::retained_measure(mMeasuredCopyrightHeight, drawHeight, drawHeight > 0.0f);
            mCopyrightAuthoredSaved = mMeasuredCopyrightHeight > 0.0f;
            if (pLogoPane != nullptr) {
                pLogoPane->mTranslate = savedLogoTranslate;
                pLogoPane->mScale = savedLogoScale;
            }
        }
    }
}

void NebulaMainMenu::recomputeScreenLayout() {
    galaxy::main_menu::ScreenLayoutInput input;
    f32 screenWidth = 0.0f;
    f32 screenHeight = 0.0f;
    NebulaUi::readScreen(&screenWidth, &screenHeight);
    input.screen_width = screenWidth;
    input.screen_height = screenHeight;
    input.vertical.screen_half_height = screenHeight * 0.5f;
    input.vertical.pill_height = mScreen != nullptr ? mScreen->pillHeight() : galaxy::main_menu::kPillHeight;
    input.vertical.stack_gap = galaxy::main_menu::stack_gap_for_pill(input.vertical.pill_height);
    input.vertical.logo_art_height = mMeasuredLogoArtHeight;
    input.vertical.copyright_height = mMeasuredCopyrightHeight;
    input.pill_width = mScreen != nullptr ? mScreen->pillWidth() : galaxy::main_menu::kPillMinWidth;
    input.github_diameter = input.vertical.pill_height;
    mScreenLayout = galaxy::main_menu::compute_screen_layout(input);
}

void NebulaMainMenu::layoutAll() {
    measureLogoArt();
    recomputeScreenLayout();
    if (mScreen != nullptr) {
        mScreen->setLayout(mScreenLayout);
    }
    applyTitleLogoPlacement();
}

void NebulaMainMenu::applyTitleLogoPlacement() {
    if (mLogo == nullptr || !mActive) {
        return;
    }
    const bool placementReady = mMeasuredLogoArtHeight > 0.0f;
    mLogo->setLogoArtMetrics(mMeasuredLogoArtCenterY, mCopyrightAuthoredScaleX, mCopyrightAuthoredScaleY);
    mLogo->setPlacement(mScreenLayout.vertical, placementReady);
    if (placementReady) {
        applyTitleLogoPaneTransform(mLogo, mScreenLayout.vertical, mMeasuredLogoArtCenterY, mCopyrightAuthoredScaleX, mCopyrightAuthoredScaleY);
        refreshTitleLogoDrawMatrices(mLogo->getLayoutManager());
    }
}

void NebulaMainMenu::finishEntrance() {
    if (mEntrance == galaxy::main_menu::MenuEntrance::None) {
        return;
    }
    mEntrance = galaxy::main_menu::MenuEntrance::None;
    mEntranceFrame = 0;
    if (mLogo != nullptr) {
        MR::startAnim(mLogo, "Appear", 0);
        MR::setAnimFrameAndStopAtEnd(mLogo, 0);
        MR::setLayoutAlphaFloat(mLogo, 1.0f);
        applyLogoGlow(mLogo, 1.0f);
        mLogo->calcAnim();
    }
    if (mScreen != nullptr) {
        mScreen->setScreenAlpha(1.0f);
    }
}

void NebulaMainMenu::stepEntrance() {
    if (mEntrance == galaxy::main_menu::MenuEntrance::None) {
        return;
    }
    const galaxy::main_menu::EntranceVisuals visuals = galaxy::main_menu::menu_entrance_visuals(mEntrance, mEntranceFrame);
    if (mScreen != nullptr) {
        const f32 buttonAlpha = mEntrance == galaxy::main_menu::MenuEntrance::ReturnFromFileSelect ? visuals.uniform_alpha : visuals.button_alpha;
        mScreen->setScreenAlpha(buttonAlpha);
    }
    if (mLogo != nullptr) {
        if (mEntrance == galaxy::main_menu::MenuEntrance::ReturnFromFileSelect) {
            MR::setLayoutAlphaFloat(mLogo, visuals.uniform_alpha);
        } else {
            MR::setLayoutAlphaFloat(mLogo, visuals.logo_layout_alpha);
            applyLogoGlow(mLogo, visuals.logo_glow_alpha);
            if (MR::isAnimStopped(mLogo, 0)) {
                MR::startAnim(mLogo, "Appear", 0);
                MR::setAnimFrameAndStopAtEnd(mLogo, 0);
            }
        }
    }
    if (!visuals.active) {
        finishEntrance();
        return;
    }
    mEntranceFrame++;
}

void NebulaMainMenu::appear(const galaxy::main_menu::MenuEntrance entrance, const bool resetFocusToPlay) {
    mActive = true;
    mPendingAction = Action::None;
    mEntrance = entrance;
    mEntranceFrame = 0;
    mFocused = galaxy::main_menu::menu_focus_after_appear(resetFocusToPlay, mFocused);
    refreshPlayLabelText();
    mLogo->appear();
    MR::startAnim(mLogo, "Appear", 0);
    if (mEntrance == galaxy::main_menu::MenuEntrance::FirstFromTitle) {
        applyLogoGlow(mLogo, 0.0f);
        MR::setLayoutAlphaFloat(mLogo, 0.0f);
    } else {
        MR::setAnimFrameAndStopAtEnd(mLogo, 0);
        MR::setLayoutAlphaFloat(mLogo, mEntrance == galaxy::main_menu::MenuEntrance::ReturnFromFileSelect ? 0.0f : 1.0f);
        applyLogoGlow(mLogo, 1.0f);
    }
    mLogo->calcAnim();
    layoutAll();
    if (mScreen != nullptr) {
        mScreen->showScreen();
        mScreen->setLayout(mScreenLayout);
        if (mEntrance == galaxy::main_menu::MenuEntrance::FirstFromTitle ||
            mEntrance == galaxy::main_menu::MenuEntrance::ReturnFromFileSelect) {
            mScreen->setScreenAlpha(0.0f);
        } else {
            mScreen->setScreenAlpha(1.0f);
        }
    }
    stepEntrance();
    focusButton(mFocused);
}

void NebulaMainMenu::restoreFocus() {
    if (!mActive) {
        return;
    }
    if (mScreen != nullptr) {
        mScreen->offerFocus();
    }
    focusButton(mFocused);
}

void NebulaMainMenu::disappear() {
    finishEntrance();
    mActive = false;
    mLogo->setPlacement(mScreenLayout.vertical, false);
    mLogo->kill();
    if (mScreen != nullptr) {
        mScreen->hideScreen();
    }
}

void NebulaMainMenu::kill() {
    disappear();
}

bool NebulaMainMenu::isActive() const {
    return mActive;
}

bool NebulaMainMenu::focusButton(galaxy::main_menu::MenuButton button) {
    mFocused = button;
    return mScreen != nullptr && mScreen->takeFocus(button);
}

void NebulaMainMenu::applyPadNavigation() {
    const NebulaMenuFocus::Direction press = NebulaMenuFocus::getPress();
    int deltaX = 0;
    int deltaY = 0;
    if (press == NebulaMenuFocus::Direction_Down) {
        deltaY = 1;
    } else if (press == NebulaMenuFocus::Direction_Up) {
        deltaY = -1;
    } else if (press == NebulaMenuFocus::Direction_Right) {
        deltaX = 1;
    } else if (press == NebulaMenuFocus::Direction_Left) {
        deltaX = -1;
    }
    if (deltaX == 0 && deltaY == 0) {
        return;
    }
    const galaxy::main_menu::MenuButton next = galaxy::main_menu::menu_neighbor(mFocused, deltaX, deltaY);
    if (next != mFocused) {
        focusButton(next);
    }
}

void NebulaMainMenu::update(FileSelector* pOwner) {
    (void)pOwner;
    if (!mActive || mScreen == nullptr) {
        return;
    }
    stepEntrance();
    mScreen->offerFocus();
    applyPadNavigation();
    galaxy::main_menu::MenuButton decided = galaxy::main_menu::MenuButton::Play;
    if (!mScreen->takeDecided(&decided)) {
        return;
    }
    if (mEntrance != galaxy::main_menu::MenuEntrance::None) {
        finishEntrance();
    }
    switch (decided) {
    case galaxy::main_menu::MenuButton::Play:
        mPendingAction = Action::Play;
        break;
    case galaxy::main_menu::MenuButton::Settings:
        mFocused = galaxy::main_menu::MenuButton::Settings;
        mPendingAction = Action::Settings;
        break;
    case galaxy::main_menu::MenuButton::Quit:
        mPendingAction = Action::Quit;
        break;
    case galaxy::main_menu::MenuButton::GitHub:
        mPendingAction = Action::GitHub;
        break;
    }
}

NebulaMainMenu::Action NebulaMainMenu::takeAction() {
    const Action action = mPendingAction;
    mPendingAction = Action::None;
    return action;
}
