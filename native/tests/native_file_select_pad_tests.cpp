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
    Vec3f a;
    Vec3f b;
    NebulaFileSelectLayout::itemPosition(0, a);
    NebulaFileSelectLayout::itemPosition(1, b);
    bool ok = expect(a.x < b.x, "slot 1 is left of slot 2");
    Vec3f c;
    NebulaFileSelectLayout::itemPosition(2, c);
    ok = expect(c.z < a.z, "slot 3 is below slot 1 in depth");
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