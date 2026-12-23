# Orbit Camera 0.6.0

Nebula 2 mod for Super Mario Galaxy (`galaxy.orbit.camera`). Pack the `galaxy-orbit-camera/` folder with LumaLink 2.0; do not put this README or `tools/` inside that folder (LumaLink L107).

## Changes in 0.6.0

### Keyboard vs controller (LCtrl / Q / E)
Mod `key` options bind Wii **Z** and **shake** to pointer and Star Bits. On keyboard schemes those actions still read keyboard **Z/LCtrl** and **Q/E** (crouch/spin). **0.6.0** uses `input.device(0)`:

- **Keyboard/mouse:** pointer = right click only; Star Bits = left click only; reset = middle click only.
- **Gamepad:** pointer / Star Bits / reset use the mod's `pointer`, `star_bits`, and `reset` options (defaults LT / shake / R3).

This stops keyboard crouch/spin from enabling pointer mode or firing Star Bits. The frozen transparent star during gameplay was `pointer_on = 1` at `(0,0)` from mistaken shake→Star Bits while look capture published the injected present pointer.

### Menus and left click
- **In-game menus** (title, file select, pause, etc.): unchanged mod path — left click injects Wii **A** with press edge handling.
- **Nebula Settings / HOME:** host patches on `build-main-mods`:
  - `runtime/src/luma_input.cpp`: skip `input.inject` while settings or HOME is visible so the menu gets real pointer input.
  - `runtime/src/input/live_controls_engine.cpp`: with `host_menu`, left mouse button sets **A** even when `MouseLeft` is not bound to A (`bind.keyboard.a=Space` only).

Rebuild `Nebula.exe` after pulling these host changes for Settings/HOME left click.
- **Title screen and other game menus (local fix on top of PR #2):** a mod's injection replaces the whole controller sample, so a left click only reached the game if the mod passed A on. The patched host now also adds Wii **A** after any mod injection while the game's star pointer mode is a menu (title, file select, pause, ...), when player 1's left mouse button is held. Left click in play (Star Bits) is unchanged.
- **Host link fix:** PR #2's luma_input.cpp called the renderer's native_settings_overlay_visible() / home_menu_visible(), which broke linking of runtime test programs (galaxy_live_controls_engine_tests, galaxy_input_hotplug_tests). It now reads g_mouse.menu_open, which mouse_frame sets from the same two checks.

### Gravity-up smoothing
`cam.up` slews toward `player_up()` (`slerp_up`, 14% of angle per frame, cap ~6°/frame). `parallel_transport_dir` picks a stable axis on ~180° flips. Intro locked-camera and 0.4.0 collision smoothing unchanged. A CameraChange event no longer copies the raw gravity up into cam.up or transports the heading to it, so a sudden gravity flip stays smoothed (local fix on top of PR #2).

## Tests

```shell
python3 tools/test_orbit.py
```

LumaScript tests live in `galaxy-orbit-camera/source/*.lum`.