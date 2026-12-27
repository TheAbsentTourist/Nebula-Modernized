#include "Game/Map/NebulaFileSelectRing.hpp"

#include "Game/Map/FileSelectItem.hpp"
#include "Game/Map/FileSelector.hpp"
#include "Game/Map/NebulaFileSelectAstroCoreVisual.hpp"
#include "Game/Map/NebulaFileSelectCenterStar.hpp"
#include "Game/Map/NebulaFileSelectAstroBright.hpp"
#include "Game/System/UserFile.hpp"
#include "Game/LiveActor/LiveActorGroup.hpp"
#include "Game/Screen/NebulaFileSelectButton.hpp"
#include "Game/Screen/NebulaMenuFocus.hpp"
#include "Game/System/NebulaFrameClock.hpp"
#include "Game/Screen/LensFlare.hpp"
#include "Game/Util/MathUtil.hpp"
#include "Game/Util/MtxUtil.hpp"
#include "Game/Util/ScreenUtil.hpp"
#include <galaxy/file_select_ring.h>

namespace {
    using galaxy::file_select_ring::animation_end_focus_shortest;
    using galaxy::file_select_ring::canonicalize_resting_focus;
    using galaxy::file_select_ring::directional_focus_target;
    using galaxy::file_select_ring::normalize_animated_focus;
    using galaxy::file_select_ring::round_to_int;
    using galaxy::file_select_ring::focus_slot_from_animated;
    using galaxy::file_select_ring::ring_plane_position;
    using galaxy::file_select_ring::rotation_ease;
    using galaxy::file_select_ring::shortest_slot_delta;
    using galaxy::file_select_ring::slot_azimuth_rad;

    const f32 cItemPosRadius = galaxy::file_select_ring::kRingPlaneRadius;
    const f32 cStarHeight = 0.0f;
    const s32 cRotateAnimSteps = NebulaFrameClock::stepsOfSeconds(1) / 2;

    struct RingState {
        NebulaFileSelectCenterStar* mCenterStar = nullptr;
        f32 mAnimatedFocus = 0.0f;
        f32 mTargetFocusUnwrapped = 0.0f;
        f32 mAnimStartFocus = 0.0f;
        f32 mAnimEndFocus = 0.0f;
        s32 mAnimStepsLeft = 0;
        bool mAnimating = false;
    };

    RingState sRing;
    bool sFarRingItemFacing = false;

    void applyFlatRingPlacement(Vec3f& rPosition, f32 azimuthRad, f32 verticalOffset) {
        galaxy::file_select_ring::ring_plane_position(cItemPosRadius, azimuthRad, rPosition.x, rPosition.z);
        rPosition.y = verticalOffset;
    }

    FileSelectItem* itemAtSlot(FileSelector* pSelector, s32 slotIndex) {
        if (pSelector->mItems == nullptr || slotIndex < 0 || slotIndex >= pSelector->mItems->getObjNum()) {
            return nullptr;
        }
        return static_cast< FileSelectItem* >(pSelector->mItems->getActor(slotIndex));
    }

    s32 astroStageForSlot(FileSelector* pSelector, s32 slotIndex) {
        FileSelectItem* pItem = itemAtSlot(pSelector, slotIndex);
        if (pItem == nullptr || pItem->isNew()) {
            return 0;
        }

        const s32 fileIndex = pItem->mFileNo - 1;
        if (fileIndex < 0 || fileIndex >= NebulaFileSelectRing::kSlotCount) {
            return 0;
        }

        UserFile& rUserFile = pSelector->mUserFile[fileIndex];
        if (!rUserFile.isCreated() || rUserFile.mGameDataHolder == nullptr) {
            return 0;
        }

        return NebulaFileSelectAstroCoreVisual::openedDomeNumFromHolder(rUserFile.mGameDataHolder);
    }

    void beginFocusAnimationTo(f32 endFocus) {
        if (endFocus == sRing.mAnimatedFocus && !sRing.mAnimating) {
            sRing.mAnimatedFocus = canonicalize_resting_focus(sRing.mAnimatedFocus, NebulaFileSelectRing::kSlotCount);
            sRing.mTargetFocusUnwrapped = sRing.mAnimatedFocus;
            return;
        }
        sRing.mAnimStartFocus = sRing.mAnimatedFocus;
        sRing.mAnimEndFocus = endFocus;
        sRing.mTargetFocusUnwrapped = endFocus;
        sRing.mAnimStepsLeft = cRotateAnimSteps;
        sRing.mAnimating = true;
    }

    void beginFocusAnimationShortest(s32 toSlot) {
        if (toSlot < 0 || toSlot >= NebulaFileSelectRing::kSlotCount) {
            return;
        }
        const f32 endFocus = animation_end_focus_shortest(sRing.mAnimatedFocus, toSlot, NebulaFileSelectRing::kSlotCount);
        beginFocusAnimationTo(endFocus);
    }

    void advanceDirectionalFocus(s32 padDelta) {
        const f32 endFocus = directional_focus_target(sRing.mTargetFocusUnwrapped, padDelta);
        beginFocusAnimationTo(endFocus);
    }

    void syncMenuFocusToAnimatedSlot(FileSelector* pSelector) {
        const s32 slot = focus_slot_from_animated(sRing.mAnimatedFocus, NebulaFileSelectRing::kSlotCount);
        FileSelectItem* pFocusItem = itemAtSlot(pSelector, slot);
        if (pFocusItem != nullptr && NebulaMenuFocus::isActive()) {
            NebulaMenuFocus::setTargetFocus(pFocusItem);
        }
        if (pSelector != nullptr) {
            pSelector->mPointCandidate = pFocusItem;
        }
    }

    void snapFocusToSlot(s32 slotIndex) {
        if (slotIndex < 0 || slotIndex >= NebulaFileSelectRing::kSlotCount) {
            return;
        }
        const f32 resting = static_cast< f32 >(slotIndex);
        sRing.mAnimatedFocus = resting;
        sRing.mTargetFocusUnwrapped = resting;
        sRing.mAnimating = false;
        sRing.mAnimStepsLeft = 0;
    }

    FileSelectItem* itemForFocusKey(FileSelector* pSelector, const void* pKey) {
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
}  // namespace

namespace NebulaFileSelectRing {
void createCenterStar(FileSelector* /*pSelector*/) {
    if (sRing.mCenterStar != nullptr) {
        return;
    }
    sRing.mCenterStar = new NebulaFileSelectCenterStar("NebulaFileSelectCenterStar");
    sRing.mCenterStar->initWithoutIter();
}

void destroyCenterStar(FileSelector* /*pSelector*/) {
    MR::clearLensFlareDrawScale();
    MR::clearLensFlareAreaOverride();
    if (sRing.mCenterStar != nullptr) {
        sRing.mCenterStar->kill();
        sRing.mCenterStar = nullptr;
    }
    sRing = RingState();
    sFarRingItemFacing = false;
}

void onAppear(FileSelector* /*pSelector*/) {
    sRing.mAnimatedFocus = 0.0f;
    sRing.mTargetFocusUnwrapped = 0.0f;
    sRing.mAnimating = false;
    sRing.mAnimStepsLeft = 0;
    if (sRing.mCenterStar != nullptr && sRing.mCenterStar->isLoaded()) {
        sRing.mCenterStar->showForFileSelect();
        syncCenterStarHeight(pSelector, 0.0f);
        MR::setLensFlareAreaOverride(0xFFFF);
        MR::setLensFlareDrawScale(kFileSelectLensFlareDrawScale);
        MR::pauseOffLensFlare();
    }
}

void hideForMainMenu(FileSelector* /*pSelector*/) {
    MR::clearLensFlareDrawScale();
    MR::clearLensFlareAreaOverride();
    if (sRing.mCenterStar != nullptr && sRing.mCenterStar->isLoaded()) {
        sRing.mCenterStar->hideForMainMenu();
    }
}

void stepAnimation(FileSelector* pSelector) {
    if (!sRing.mAnimating || sRing.mAnimStepsLeft <= 0) {
        sRing.mAnimating = false;
        return;
    }
    const s32 step = cRotateAnimSteps - sRing.mAnimStepsLeft;
    const f32 rate = rotation_ease(static_cast< f32 >(step) / static_cast< f32 >(cRotateAnimSteps));
    sRing.mAnimatedFocus = sRing.mAnimStartFocus + (sRing.mAnimEndFocus - sRing.mAnimStartFocus) * rate;
    sRing.mAnimStepsLeft--;
    if (sRing.mAnimStepsLeft <= 0) {
        sRing.mAnimatedFocus = sRing.mAnimEndFocus;
        const f32 canonical = canonicalize_resting_focus(sRing.mAnimatedFocus, kSlotCount);
        sRing.mAnimatedFocus = canonical;
        sRing.mTargetFocusUnwrapped = canonical;
        sRing.mAnimating = false;
        syncMenuFocusToAnimatedSlot(pSelector);
    } else {
        syncMenuFocusToAnimatedSlot(pSelector);
    }
}

void syncCenterStarHeight(FileSelector* /*pSelector*/, f32 verticalOffset) {
    if (sRing.mCenterStar == nullptr || !sRing.mCenterStar->isLoaded()) {
        return;
    }
    sRing.mCenterStar->mPosition.set(0.0f, verticalOffset + cStarHeight, 0.0f);
}

void layoutItemPositions(FileSelector* pSelector, f32 verticalOffset) {
    if (pSelector->mItemPositions == nullptr || pSelector->mItems == nullptr) {
        return;
    }
    syncCenterStarHeight(pSelector, verticalOffset);
    syncCenterStarObservatoryStage(pSelector);
    for (int i = 0; i < pSelector->mItems->getObjNum(); i++) {
        if (pSelector->mSelectedItem != nullptr && pSelector->mSelectedItem == pSelector->mItems->getActor(i)) {
            continue;
        }
        const f32 azimuth = slot_azimuth_rad(i, sRing.mAnimatedFocus, kSlotCount);
        Vec3f& rPosition = pSelector->mItemPositions[i];
        ::applyFlatRingPlacement(rPosition, azimuth, verticalOffset);
    }
}

void syncCenterStarObservatoryStage(FileSelector* pSelector) {
    if (sRing.mCenterStar == nullptr || !sRing.mCenterStar->isLoaded()) {
        return;
    }

    const s32 focusSlot = focusSlotIndex(pSelector);
    const s32 stage = ::astroStageForSlot(pSelector, focusSlot);
    sRing.mCenterStar->setTargetObservatoryStage(stage);
}

s32 focusSlotIndex(const FileSelector* /*pSelector*/) {
    return focus_slot_from_animated(sRing.mAnimatedFocus, kSlotCount);
}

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

void requestFocusSlot(FileSelector* pSelector, s32 slotIndex) {
    if (slotIndex < 0 || slotIndex >= kSlotCount) {
        return;
    }
    beginFocusAnimationShortest(slotIndex);
    layoutItemPositions(pSelector, 0.0f);
    syncMenuFocusToAnimatedSlot(pSelector);
}

void requestFocusItem(FileSelector* pSelector, const FileSelectItem* pItem) {
    const s32 slot = slotIndexOfItem(pSelector, pItem);
    if (slot >= 0) {
        requestFocusSlot(pSelector, slot);
    }
}

void snapFocusToItem(FileSelector* pSelector, const FileSelectItem* pItem) {
    const s32 slot = slotIndexOfItem(pSelector, pItem);
    if (slot < 0) {
        return;
    }
    ::snapFocusToSlot(slot);
    layoutItemPositions(pSelector, 0.0f);
}

bool isAnimating() {
    return sRing.mAnimating;
}

bool applyPadRotation(FileSelector* pSelector, NebulaMenuFocus::Direction press, const void* pFocusBeforePress) {
    if (press != NebulaMenuFocus::Direction_Left && press != NebulaMenuFocus::Direction_Right) {
        return false;
    }
    if (pSelector->mCornerBackButton != nullptr && pFocusBeforePress == pSelector->mCornerBackButton->getButton()) {
        return false;
    }
    if (pSelector->mSettingsButton != nullptr && pFocusBeforePress == pSelector->mSettingsButton->getButton()) {
        return false;
    }

    const s32 delta =
        press == NebulaMenuFocus::Direction_Right ? galaxy::file_select_ring::pad_delta_for_screen_right()
                                                  : galaxy::file_select_ring::pad_delta_for_screen_left();
    advanceDirectionalFocus(delta);
    syncMenuFocusToAnimatedSlot(pSelector);
    return true;
}

void syncMenuFocusToAnimatedSlot(FileSelector* pSelector) {
    ::syncMenuFocusToAnimatedSlot(pSelector);
}

NebulaFileSelectCenterStar* centerStar(const FileSelector* /*pSelector*/) {
    return sRing.mCenterStar;
}

void setFarRingItemFacing(bool enabled) {
    sFarRingItemFacing = enabled;
}

bool isFarRingItemFacing() {
    return sFarRingItemFacing;
}

void buildFarRingItemMtx(const Vec3f& position, Pos3f& rMtx) {
    Vec3f toCamera(
        galaxy::file_select_ring::kFarCameraEyeX - position.x,
        galaxy::file_select_ring::kFarCameraEyeY - position.y,
        galaxy::file_select_ring::kFarCameraEyeZ - position.z);
    MR::normalize(&toCamera);

    const Vec3f worldUp(0.0f, 1.0f, 0.0f);
    MR::makeMtxFrontUpPos(&rMtx, toCamera, worldUp, position);
}
};  // namespace NebulaFileSelectRing