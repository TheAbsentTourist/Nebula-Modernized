# Orbit Camera 0.7.0

Nebula 2 mod for Super Mario Galaxy (`galaxy.orbit.camera`). Pack the `galaxy-orbit-camera/` folder with LumaLink 2.0; do not put this README or `tools/` inside that folder (LumaLink L107).

## Changes in 0.7.0

### Camera basis on curved gravity (sphere follow, wake-up, flips)
- **`smooth_cam_up`** now rotates **`cam.dir`** by the same incremental step that moves **`cam.up`** toward `player_up()` (once per frame in `calcPose`, not twice).
- **`update_free_cam`** no longer re-transports `dir` when `cam.up` is already synced (fixes the no-op parallel transport after smoothing).
- **180° gravity flips** use a flip axis perpendicular to up and view (`cross(up, dir)`), avoiding gimbal roll and `picture_up` snap.
- **Wake-up / cutscene resume:** `release_camera()` only clears `cam.ready`; regaining control seeds `up` and `dir` from current `player_up()` and the game pose instead of world `(0,1,0)`.

### Host input (apply `host-0.7.0.patch` or use this branch)
- **`mod_actions`:** Pad chord defaults (e.g. pointer `"pad": "z"`) no longer hide keyboard **Z** when a keyboard default exists (`mouse:right`). Fixes crouch (**LCtrl** / **RCtrl** / **Z**).
- **`luma_input`:** `input.inject` **holds** the last injected sample across multiple `game_read` calls per frame so **Q/E** spin edges are not dropped after the first read.

Earlier **0.6.0** behavior is preserved: `acos_of()`, Hungry Luma / Launch Star gameplay, `reset_step_dir` 0.35 easing, `input.device(0) == input.DEVICE_PAD`, `g_mouse.menu_open`, title/menu **A** fallback, no `guard let` on `input.device(0)`.

## Tests

```shell
python3 tools/test_orbit.py
```

C++ unit tests (`galaxy_mod_actions_tests`, `galaxy_live_controls_engine_tests`) require a full Nebula native build.

LumaScript tests live in `galaxy-orbit-camera/source/*.lum`.