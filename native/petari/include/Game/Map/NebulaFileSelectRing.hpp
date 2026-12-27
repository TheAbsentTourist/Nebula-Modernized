#pragma once

#include "Game/Screen/NebulaMenuFocus.hpp"
#include <nebula_geometry.hpp>

class FileSelectItem;
class FileSelector;
class NebulaFileSelectCenterStar;

// Star-ring layout for file select: planets orbit a central Grand Star; the focused slot sits below the star.
namespace NebulaFileSelectRing {
inline constexpr s32 kSlotCount = 6;

void createCenterStar(FileSelector* pSelector);
void destroyCenterStar(FileSelector* pSelector);
void onAppear(FileSelector* pSelector);
void hideForMainMenu(FileSelector* pSelector);
void stepAnimation(FileSelector* pSelector);

// Fills mItemPositions using the animated ring (and optional vertical offset / selected-slot skip for confirm zoom).
void layoutItemPositions(FileSelector* pSelector, f32 verticalOffset);

[[nodiscard]] s32 focusSlotIndex(const FileSelector* pSelector);
[[nodiscard]] s32 slotIndexOfItem(const FileSelector* pSelector, const FileSelectItem* pItem);

void requestFocusSlot(FileSelector* pSelector, s32 slotIndex);
void requestFocusItem(FileSelector* pSelector, const FileSelectItem* pItem);
void snapFocusToItem(FileSelector* pSelector, const FileSelectItem* pItem);
[[nodiscard]] bool isAnimating();
bool applyPadRotation(FileSelector* pSelector, NebulaMenuFocus::Direction press, const void* pFocusBeforePress);
void syncMenuFocusToAnimatedSlot(FileSelector* pSelector);

void syncCenterStarHeight(FileSelector* pSelector, f32 verticalOffset);
void syncCenterStarObservatoryStage(FileSelector* pSelector);
NebulaFileSelectCenterStar* centerStar(const FileSelector* pSelector);

void setFarRingItemFacing(bool enabled);
[[nodiscard]] bool isFarRingItemFacing();
void buildFarRingItemMtx(const Vec3f& position, Pos3f& rMtx);
};  // namespace NebulaFileSelectRing