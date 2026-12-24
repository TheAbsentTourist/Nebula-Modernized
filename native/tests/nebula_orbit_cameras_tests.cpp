// SPDX-License-Identifier: GPL-3.0-only
// Orbit camera type policy (Game/Camera/NebulaOrbitCameras.hpp): idle drift vs native-view yield.
#include "Game/Camera/NebulaOrbitCameras.hpp"

#include <stdio.h>

namespace {
int sFailures;

void expect(bool ok, const char* pWhat) {
    if (!ok) {
        printf("FAIL %s\n", pWhat);
        sFailures++;
    }
}
}  // namespace

int main() {
    using namespace NebulaOrbit;

    expect(!angleLocked("CAM_TYPE_FOLLOW", false, false), "follow cameras do not drift");
    expect(!angleLocked("CAM_TYPE_TOWER", false, false), "tower cameras do not drift");
    expect(angleLocked("CAM_TYPE_POINT_FIX", false, false), "fixed cameras drift when idle");
    expect(angleLocked("CAM_TYPE_XZ_PARA", false, false), "parallel drifts only when rounding is off");
    expect(!angleLocked("CAM_TYPE_XZ_PARA", true, false), "parallel with rounding stays unlocked");

    expect(!nativeSceneCamera("CAM_TYPE_FOLLOW"), "follow is not a native scene camera");
    expect(!nativeSceneCamera("CAM_TYPE_XZ_PARA"), "parallel is not a native scene camera");
    expect(!nativeSceneCamera("CAM_TYPE_POINT_FIX"), "fixed eye is not a native scene camera");
    expect(!nativeSceneCamera("CAM_TYPE_2D_SLIDE"), "2D slide is not a native scene camera");
    expect(nativeSceneCamera("CAM_TYPE_TALK"), "talk is a native scene camera");
    expect(nativeSceneCamera("CAM_TYPE_DPD"), "pointer camera is a native scene camera");
    expect(nativeSceneCamera("CAM_TYPE_DEAD"), "death camera is a native scene camera");
    expect(nativeSceneCamera("CAM_TYPE_ANIM"), "anim camera is a native scene camera");

    // Playtest path: walking a bridge in star pointer mode 25, no menu, no demo, no event camera.
    const bool play_yield_parallel =
        orbitYieldsToNativeView(true, false, false, false, "CAM_TYPE_XZ_PARA");
    expect(!play_yield_parallel, "gameplay parallel camera keeps orbit view");
    expect(orbitLookOn(true, true, play_yield_parallel, false),
           "gameplay parallel camera keeps mouse look on");

    const bool play_yield_fix = orbitYieldsToNativeView(true, false, false, false, "CAM_TYPE_POINT_FIX");
    expect(!play_yield_fix, "gameplay fixed camera keeps orbit view");
    expect(orbitLookOn(true, true, play_yield_fix, false), "gameplay fixed camera keeps mouse look on");

    const bool play_yield_follow = orbitYieldsToNativeView(true, false, false, false, "CAM_TYPE_FOLLOW");
    expect(!play_yield_follow, "follow camera keeps orbit view");
    expect(orbitLookOn(true, true, play_yield_follow, false), "follow camera keeps mouse look on");

    const bool talk_yield = orbitYieldsToNativeView(true, false, false, false, "CAM_TYPE_TALK");
    expect(talk_yield, "talk camera yields to native view");
    expect(!orbitLookOn(true, true, talk_yield, false), "talk camera drops mouse look");

    const bool event_yield = orbitYieldsToNativeView(true, false, false, true, "CAM_TYPE_FOLLOW");
    expect(event_yield, "event camera yields to native view");
    expect(!orbitLookOn(true, true, event_yield, false), "event camera drops mouse look");

    const bool menu_yield = orbitYieldsToNativeView(true, true, false, false, "CAM_TYPE_FOLLOW");
    expect(menu_yield, "menu pointer context yields to native view");
    expect(!orbitLookOn(true, true, menu_yield, false), "menu pointer context drops mouse look");

    const bool demo_yield = orbitYieldsToNativeView(true, false, true, false, "CAM_TYPE_FOLLOW");
    expect(demo_yield, "demo or cannon yield keeps native view");

    expect(!orbitLookOn(true, true, false, true), "mod holding main drops mouse look");
    expect(!orbitLookOn(false, true, false, false), "disabled orbit drops mouse look");

    expect(blueStarPullPointerScene(true, false, false), "guidance cube turns pull-star pointer scene on");
    expect(!blueStarPullPointerScene(false, false, false), "outside the cube is normal gameplay");
    expect(!blueStarPullPointerScene(true, true, false), "dome guidance off suppresses pull-star pointer");
    expect(!blueStarPullPointerScene(true, false, true), "talk suppresses pull-star pointer");
    expect(!blueStarPullGameView(false, true, false, false), "no player never enables pull-star view");
    expect(!blueStarPullGameView(true, false, false, false), "outside cube is not pull-star view");

    const bool parallel_play =
        orbitYieldsToNativeView(true, false, false, false, "CAM_TYPE_XZ_PARA");
    expect(!parallel_play, "PR #37: gameplay parallel camera keeps orbit view");
    expect(!orbitGameView(true, false, false, false, "CAM_TYPE_XZ_PARA", false, false, false),
           "outside cube keeps gameplay orbit on parallel");
    expect(orbitLookOn(true, true, false, false), "outside cube keeps mouse look on parallel");

    const bool fix_play = orbitYieldsToNativeView(true, false, false, false, "CAM_TYPE_POINT_FIX");
    expect(!fix_play, "PR #37: gameplay fixed camera keeps orbit view");
    expect(!orbitGameView(true, false, false, false, "CAM_TYPE_POINT_FIX", false, false, false),
           "outside cube keeps gameplay orbit on fixed eye");
    expect(orbitLookOn(true, true, false, false), "outside cube keeps mouse look on fixed eye");

    const bool follow_play = orbitYieldsToNativeView(true, false, false, false, "CAM_TYPE_FOLLOW");
    expect(!follow_play, "follow camera keeps orbit view");
    expect(!orbitGameView(true, false, false, false, "CAM_TYPE_FOLLOW", false, false, false),
           "outside cube keeps gameplay orbit on follow");

    const bool pull_game_view =
        orbitGameView(true, false, false, false, "CAM_TYPE_POINT_FIX", true, false, false);
    expect(pull_game_view, "guidance cube yields native game view on locked dome camera");
    expect(!orbitLookOn(true, true, pull_game_view, false), "guidance cube drops mouse look for free pointer");

    expect(pointerMenuYieldsCamera(false, true), "game sphere-selector mode yields camera without host menu");
    expect(pointerMenuYieldsCamera(true, false), "host sphere-selector mode yields camera");
    expect(!pointerMenuYieldsCamera(false, false), "gameplay pointer modes keep camera yield off");

    const bool selector_yield =
        orbitYieldsToNativeView(true, pointerMenuYieldsCamera(false, true), false, false, "CAM_TYPE_FOLLOW");
    expect(selector_yield, "sphere selector yields native view even if host menu context is late");
    expect(!orbitLookOn(true, true, selector_yield, false), "sphere selector drops mouse look so the cursor is not pinned");

    expect(orbitCutsToNativeInterpolator(true, false), "event camera cuts to the native interpolator");
    expect(orbitCutsToNativeInterpolator(false, true), "sphere selector cuts to the native interpolator");
    expect(!orbitCutsToNativeInterpolator(false, false), "talk and pull-star keep the game-view blend");

    const bool locked_play =
        orbitYieldsToNativeView(true, false, false, false, "CAM_TYPE_POINT_FIX");
    expect(!locked_play, "PR #37: locked gameplay camera still keeps orbit without selector or event");

    if (sFailures != 0) {
        printf("nebula_orbit_cameras_tests: %d failure(s)\n", sFailures);
        return 1;
    }
    printf("nebula_orbit_cameras_tests: pass\n");
    return 0;
}
