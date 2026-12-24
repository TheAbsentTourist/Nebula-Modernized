// File select controller layout and slot navigation (NebulaFileSelectLayout).
#include "Game/Screen/NebulaFileSelectLayout.hpp"
#include <cstdio>

namespace {
bool expect(bool value, const char* message) {
    if (!value) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        return false;
    }
    return true;
}

bool test_step_slot_index() {
    bool ok = true;
    ok = expect(NebulaFileSelectLayout::stepSlotIndex(0, NebulaMenuFocus::Direction_Right) == 1, "1 to 2 right");
    ok = expect(NebulaFileSelectLayout::stepSlotIndex(1, NebulaMenuFocus::Direction_Left) == 0, "2 to 1 left");
    ok = expect(NebulaFileSelectLayout::stepSlotIndex(0, NebulaMenuFocus::Direction_Down) == 2, "1 to 3 down");
    ok = expect(NebulaFileSelectLayout::stepSlotIndex(5, NebulaMenuFocus::Direction_Up) == 3, "6 to 4 up");
    ok = expect(NebulaFileSelectLayout::stepSlotIndex(0, NebulaMenuFocus::Direction_Up) == -1, "top row up clamped");
    ok = expect(NebulaFileSelectLayout::stepSlotIndex(5, NebulaMenuFocus::Direction_Down) == -1, "bottom row down clamped");
    ok = expect(NebulaFileSelectLayout::stepSlotIndex(0, NebulaMenuFocus::Direction_Left) == -1, "left column left clamped");
    ok = expect(NebulaFileSelectLayout::stepSlotIndex(1, NebulaMenuFocus::Direction_Right) == -1, "right column right clamped");
    return ok;
}

bool test_layout_positions() {
    Vec3f topLeft;
    Vec3f topRight;
    NebulaFileSelectLayout::itemPosition(0, topLeft);
    NebulaFileSelectLayout::itemPosition(1, topRight);
    bool ok = expect(topLeft.x < topRight.x, "slot 1 is left of slot 2");
    ok = expect(topLeft.z > 0.0f && topRight.z > 0.0f, "top row is in +Z");
    Vec3f midLeft;
    NebulaFileSelectLayout::itemPosition(2, midLeft);
    ok = expect(midLeft.z == 0.0f, "middle row is centered on Z");
    ok = expect(midLeft.z < topLeft.z, "slot 3 is below slot 1 in depth");
    Vec3f bottomRight;
    NebulaFileSelectLayout::itemPosition(5, bottomRight);
    ok = expect(bottomRight.z < 0.0f, "bottom row is in -Z");
    return ok;
}
}  // namespace

int main() {
    if (!test_step_slot_index() || !test_layout_positions()) {
        return 1;
    }
    std::fprintf(stdout, "native_file_select_pad_tests passed\n");
    return 0;
}