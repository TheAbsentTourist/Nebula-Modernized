#pragma once

#include "Game/Screen/NebulaMenuFocus.hpp"
#include <nebula_geometry.hpp>

// Save-slot grid for file select controller navigation (2 columns × 3 rows, slots 1–6).
namespace NebulaFileSelectLayout {
inline constexpr s32 kSlotCount = 6;
inline constexpr s32 kColumns = 2;
// Centered in the original ring footprint (radius 5000): z in about [-4200, +4200].
inline constexpr f32 kColHalf = 2400.0f;
inline constexpr f32 kRowStep = 4200.0f;

inline void itemPosition(s32 slotIndex, Vec3f& rPosition) noexcept {
    const s32 row = slotIndex / kColumns;
    const s32 col = slotIndex % kColumns;
    const f32 x = (col == 0 ? -1.0f : 1.0f) * kColHalf;
    const f32 z = static_cast< f32 >(1 - row) * kRowStep;
    rPosition.set(x, 0.0f, z);
}

[[nodiscard]] inline s32 stepSlotIndex(s32 fromIndex, NebulaMenuFocus::Direction direction) noexcept {
    if (fromIndex < 0 || fromIndex >= kSlotCount) {
        return -1;
    }
    const s32 row = fromIndex / kColumns;
    const s32 col = fromIndex % kColumns;
    switch (direction) {
    case NebulaMenuFocus::Direction_Up:
        return row > 0 ? fromIndex - kColumns : -1;
    case NebulaMenuFocus::Direction_Down:
        return row + 1 < kSlotCount / kColumns ? fromIndex + kColumns : -1;
    case NebulaMenuFocus::Direction_Left:
        return col > 0 ? fromIndex - 1 : -1;
    case NebulaMenuFocus::Direction_Right:
        return col + 1 < kColumns ? fromIndex + 1 : -1;
    default:
        return -1;
    }
}
};  // namespace NebulaFileSelectLayout