# Orbit Camera

Nebula 2 mod for Super Mario Galaxy. Drop `galaxy-orbit-camera/` into the game's mods, or pack that folder with LumaLink and import the `.luma`.

The game camera keeps running. In **free** follow areas this mod keeps your chosen view direction in world space instead of snapping when Galaxy's auto-camera turns or when you walk into a new camera zone. **Locked** cameras smoothly blend toward the game's pose. **0.4.0** wall pull-in smoothing is unchanged.

## Install

1. Use a Nebula 2 build that includes mods (for example `build-main-mods`).
2. Build with LumaLink from the same Nebula release as your game (`lumalink build`, `pack`, `verify`).
3. In Nebula, open Settings → MODS, import the folder or `.luma`, turn the mod on, and allow **Controls**.

## Controls

| Action | Controller | Mouse |
|---|---|---|
| Orbit | Right stick | Move the mouse |
| Pointer mode | Hold LT | Hold right click |
| Star Bits | RT | Left click |
| Reset camera | R3 | Middle click |

Stick up looks up. Mouse right and stick right orbit the view right unless **Invert camera yaw** is on.

In menus (title, file select, pause, galaxy map, yes/no, dialogue, and other star-pointer menu modes), **left click sends Wii A** with a clean press edge so layouts respond like `MR::testPointerMenuPadDecideTrigger`. Star Bits stay on left click only during gameplay orbit.

## What changed in 0.5.0

### Menu left click

Root cause: menu coverage and gameplay routing were too narrow.

- `menu_active()` only knew pause/home audio and talk, not file select, title, scenario select, galaxy map, yes/no, and similar **star-pointer menu modes**.
- `menu_select_now()` treated **`look.on != 0` as “in menu”** during gameplay, and when `look.on == 0` in real menus it often returned false, so **`inject_menu_or_raw` never set `BUTTON_A`**.
- Gameplay with a stale `look.on` could run `inject_game` instead, mapping left click to **Star Bits (B)** rather than A.
- Galaxy menus decide on **`testTriggerA` / `testPointerMenuPadDecideTrigger` (rising edge)**; the mod now pulses A on press as well as holding it when appropriate.

Fix: `pointer_menu_context()` (window focus, no player, pause/talk, `MR::isStarPointer2PTransparencyMode`, and related checks), **`hold_look(false)`** in menus, and **`menu_select_pressed`** for the A edge. No Nebula host change is required for in-game menus; `input.mouse_state()` still clears buttons only when Nebula's own settings/HOME overlay is open (`g_mouse.menu_open`).

### Camera snapping

- **`CameraChange`** no longer zeroes orbit offset or hard-resets damp state.
- Free areas use a **decoupled heading** (`OrbitCam.dir` / distance) with **parallel transport** over curved gravity, smooth distance blending, and **no follow fighting** when the base camera spins.
- Locked zones **blend** toward the game pose; true **watch teleports** (>1000 units) snap once.

## Tests

```shell
python3 tools/test_orbit.py
lumalink test galaxy-orbit-camera
```

LumaScript `test` blocks in `source/orbit.lum`, `source/modes.lum`, and `source/cameras.lum` cover the math.

## Options

Look speed (default 0.4), pointer speed, invert yaw/pitch, pull camera in at walls.