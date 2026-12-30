// SPDX-FileCopyrightText: 2026 keepvaibin
// SPDX-License-Identifier: GPL-3.0-only
#include "nebula_game_api.h"

#include <cstddef>
#include <iostream>
#include <stdexcept>

namespace {
void check(bool ok, const char* message) {
    if (!ok) {
        throw std::runtime_error(message);
    }
}

#define NEBULA_ORBIT_OFFSET_ASSERT(Type, field, expected) \
    static_assert(offsetof(Type, field) == (expected), "unexpected " #Type "::" #field " offset")

NEBULA_ORBIT_OFFSET_ASSERT(NebulaOrbitHostFrame, star_pointer_mode, 4u);
NEBULA_ORBIT_OFFSET_ASSERT(NebulaOrbitHostFrame, mouse_buttons, 8u);
NEBULA_ORBIT_OFFSET_ASSERT(NebulaOrbitGameBridge, play_aiming, 5u);
NEBULA_ORBIT_OFFSET_ASSERT(NebulaOrbitGameBridge, play_bits, 6u);
NEBULA_ORBIT_OFFSET_ASSERT(NebulaOrbitGameBridge, look_scale, 12u);
NEBULA_ORBIT_OFFSET_ASSERT(NebulaOrbitGameLook, on, 0u);
NEBULA_ORBIT_OFFSET_ASSERT(NebulaOrbitGameLook, reserved, 1u);
NEBULA_ORBIT_OFFSET_ASSERT(NebulaOrbitGameLook, yaw, 4u);
NEBULA_ORBIT_OFFSET_ASSERT(NebulaOrbitGameLook, pitch, 8u);

static_assert(sizeof(NebulaOrbitHostFrame) == 20u, "unexpected NebulaOrbitHostFrame size");
static_assert(sizeof(NebulaOrbitGameBridge) == 24u, "unexpected NebulaOrbitGameBridge size");
static_assert(sizeof(NebulaOrbitGameLook) == 12u, "unexpected NebulaOrbitGameLook size");

#undef NEBULA_ORBIT_OFFSET_ASSERT
}  // namespace

int main() {
    try {
        check(sizeof(NebulaOrbitHostFrame) == 20u, "NebulaOrbitHostFrame size");
        check(sizeof(NebulaOrbitGameBridge) == 24u, "NebulaOrbitGameBridge size");
        check(sizeof(NebulaOrbitGameLook) == 12u, "NebulaOrbitGameLook size");
        check(offsetof(NebulaOrbitGameLook, reserved) == 1u, "NebulaOrbitGameLook::reserved[0] is look device byte");
        std::cout << "galaxy_orbit_host_bridge_abi_tests: pass\n";
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "galaxy_orbit_host_bridge_abi_tests: " << ex.what() << '\n';
        return 1;
    }
}