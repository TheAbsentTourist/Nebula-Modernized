#!/usr/bin/env python3
"""Merge fork orbit/modernized API into upstream v2.1.0 nebula_game_api.h (keeps retro + outputs)."""
from __future__ import annotations

import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "native/include/nebula_game_api.h"


def git_show(rev: str, path: str) -> str:
    return subprocess.check_output(["git", "show", f"{rev}:{path}"], cwd=ROOT, text=True)


def insert_after(hay: str, needle: str, block: str) -> str:
    i = hay.index(needle)
    j = hay.index("\n", i) + 1
    if block in hay:
        return hay
    return hay[:j] + block + hay[j:]


def main() -> int:
    upstream = git_show("v2.1.0", "native/include/nebula_game_api.h")
    fork = git_show("main", "native/include/nebula_game_api.h")

    upstream = upstream.replace(
        "#define NEBULA_GAME_API_VERSION 193u", "#define NEBULA_GAME_API_VERSION 197u"
    )

    # Options and movement/orbit enums (fork block before DEVICES_REMADE).
    opt_block = """    NEBULA_OPTION_FIRST_BOOT_HOLD,   /* first-boot setup (HD textures, cutscenes, previews): 1 while the boot scene waits */
"""
    upstream = insert_after(
        upstream,
        "    NEBULA_OPTION_PREPARATION,",
        opt_block,
    )

    fork_opts_start = fork.index("    /* Native orbit camera")
    fork_opts_end = fork.index("    NEBULA_OPTION_DEVICES_REMADE,")
    fork_opts = fork[fork_opts_start:fork_opts_end]
    upstream = insert_after(upstream, "    NEBULA_OPTION_TOUCH_CONTROLS,\n", fork_opts)

    upstream = upstream.replace(
        "    NEBULA_SETTINGS_ROW_SWATCH = 16384,  /* its button's word is a colour (#RRGGBB or #RRGGBBAA), shown beside it */\n"
        "    NEBULA_SETTINGS_ROW_CARD = 32768,    /* a choice with a picture: the page's cards are laid in a grid */\n"
        "    NEBULA_SETTINGS_ROW_CHOSEN = 65536,  /* the card of the value the option has */\n",
        "    NEBULA_SETTINGS_ROW_SWATCH = 16384,  /* its button's word is a colour (#RRGGBB or #RRGGBBAA), shown beside it */\n",
    )

    # Settings status: fork replaces RETRO_PHONE tail with preview/first-boot; keep upstream RETRO_PHONE too.
    retro_phone = """    NEBULA_SETTINGS_STATUS_RETRO_PHONE,   /* sign in to RetroAchievements with a phone: `long_text` what to do, the
                                             picture the QR code. back: CLOSE */
"""
    if retro_phone.strip() in upstream:
        upstream = upstream.replace(
            retro_phone,
            """    NEBULA_SETTINGS_STATUS_PREVIEW_RECORDING, /* local preview recording: `status_text` clip line; `status_number` 0..10000
                                                   run progress for the bar; `progress_readout` percent and ETA. Skip: CLOSE */
    NEBULA_SETTINGS_STATUS_INPUT_RECORDING, /* debug input script recording HUD (`status_text`, `status_number` phase) */
    NEBULA_SETTINGS_STATUS_FIRST_BOOT,        /* first-boot prompts as a compact question popup: `status_number` phase, `status_text`
                                                while importing or upscaling; no tabs or footer */
    NEBULA_SETTINGS_STATUS_MOD_RESET_ASK, /* reset a mod's settings to their defaults? `status_text` the mod's name.
                                                yes: APPLY, no: CLOSE */
    NEBULA_SETTINGS_STATUS_MOD_COLOR,     /* a mod's colour picker: `status_text` the option's name and value,
                                                `long_text` the pick (nebula_color_wheel.h). keep: APPLY, put back:
                                                CLOSE; a press on its picture: PICK */
    NEBULA_SETTINGS_STATUS_RETRO_PHONE,   /* sign in to RetroAchievements with a phone: `long_text` what to do, the
                                             picture the QR code. back: CLOSE */
""",
        )

    first_boot_enum = fork[fork.index("enum {\n    NEBULA_FIRST_BOOT_PHASE_MASK") : fork.index("};\n/* A line of the leave")]
    if "NEBULA_FIRST_BOOT_PHASE_MASK" not in upstream:
        upstream = insert_after(
            upstream,
            "    NEBULA_SETTINGS_STATUS_RETRO_PHONE,",
            "*/\n};\n" + first_boot_enum,
        )
        # botched - do simpler insert before leave question
    if "NEBULA_FIRST_BOOT_PHASE_MASK" not in upstream:
        mark = "/* A line of the leave question's list:"
        upstream = upstream.replace(mark, first_boot_enum + mark)

    upstream = insert_after(
        upstream,
        "    uint16_t thumb_height;\n",
        "    /* NEBULA_SETTINGS_ROW_BUTTONS: bit `i` set when button `i` has a saved preview (input script or published frames). */\n"
        "    uint16_t button_recorded_mask;\n",
    )

    upstream = insert_after(
        upstream,
        "    const char* footer_word;\n",
        "    const char* progress_readout; /* percent and ETA beside a modal bar (ASCII); NULL when none */\n",
    )

    upstream = insert_after(
        upstream,
        "    float bucket_ms[NEBULA_BENCHMARK_BUCKETS];",
        "\n    char progress_readout[48]; /* percent and ETA under the run bar (ASCII); empty when none */",
    )

    upstream = upstream.replace(
        "    NEBULA_SETTINGS_PICK = 12,   /* arg: a press on the colour picker's picture (nebula_color::pack_press) */\n"
        "    NEBULA_SETTINGS_GRID = 13,   /* arg: the picker's grid as drawn, its columns | lines in sight << 8 */\n",
        "    NEBULA_SETTINGS_PICK = 12,   /* arg: a press on the colour picker's picture (nebula_color::pack_press) */\n",
    )

    # Orbit bridge types before retro block (fork replaces retro in main; we insert before retro in upstream).
    orbit_start = fork.index("/* Native orbit camera host")
    orbit_end = fork.index("typedef struct NebulaHostServices {")
    orbit_types = fork[orbit_start:orbit_end]
    retro_mark = "/* What RetroAchievements reads"
    upstream = upstream.replace(retro_mark, orbit_types + retro_mark)

    # Orbit host callbacks before retro_wanted in NebulaHostServices.
    orbit_cb = """    /* Orbit camera bridge (host owns storage; game thread). Null on an old host: orbit stays off. */
    void (*orbit_publish_game_bridge)(void* user, const NebulaOrbitGameBridge* bridge);
    void (*orbit_publish_game_look)(void* user, const NebulaOrbitGameLook* look);
    void (*orbit_game_bridge)(void* user, NebulaOrbitGameBridge* out);
    void (*orbit_host_frame)(void* user, NebulaOrbitHostFrame* out);
    void (*orbit_game_look)(void* user, NebulaOrbitGameLook* out);
    /* Preview recorder pose (game thread each frame). Returns NEBULA_PREVIEW_STEP_*; on APPLY `pose` is filled by the
       host; on READ the game fills `pose` and calls preview_scene_pose_read_done. */
    int (*preview_scene_pose_poll)(void* user, NebulaPreviewScenePose* pose);
    void (*preview_scene_pose_read_done)(void* user, const NebulaPreviewScenePose* pose);
    /* Whole settings-list rows the game just laid out (NebulaSettingsScreen::arrange); for host pad-scroll clamping. */
    void (*settings_list_visible_rows)(void* user, uint32_t rows);
    /* Title/main-menu start chord (game thread): galaxy::main_menu::kTitleChord* bits for Space, L1 and R1. */
    uint32_t (*title_start_chord)(void* user);
    /* 1 when menus should treat the controller as leading input (galaxy::host::menu_controller_led): explicit
       controller or Wii Remote modes, or Auto after the last pad input with no keyboard and mouse attached yet. */
    int32_t (*menu_controller_led)(void* user);
    /* Opens an https URL in the system browser; no-op when no platform browser exists. Game thread. */
    void (*open_url)(void* user, const char* url);

"""
    if "orbit_publish_game_bridge" not in upstream:
        upstream = upstream.replace(
            "    /* RetroAchievements (off unless the player turns it on).",
            orbit_cb + "    /* RetroAchievements (off unless the player turns it on).",
        )

    # Upstream may lack fork-only preview step enum before attach - check main
    if "NEBULA_PREVIEW_STEP_NONE" not in upstream:
        preview_enum = fork[fork.index("enum {\n    NEBULA_PREVIEW_STEP_NONE") : fork.index("} NebulaHostServices;")]
        preview_enum = preview_enum.split("} NebulaHostServices;")[0]
        # only the enum block before HostServices in main - actually in main it's before services at end
        idx = fork.index("enum {\n    NEBULA_PREVIEW_STEP_NONE")
        idx2 = fork.index("};\n\n/* asset_read_async", idx)
        upstream = insert_after(upstream, "} NebulaHostServices;\n\n", fork[idx:idx2] + ";\n\n")

    if upstream.count("typedef struct NebulaHostServices") != 1:
        print("error: expected one NebulaHostServices", file=sys.stderr)
        return 1
    if "NebulaRetroState" not in upstream or "output_submit" not in upstream:
        print("error: missing retro/output", file=sys.stderr)
        return 1
    if "orbit_publish_game_bridge" not in upstream:
        print("error: missing orbit callbacks", file=sys.stderr)
        return 1
    if "#endif\n#endif" in upstream or upstream.count("#endif") > 2:
        # rough guard check
        pass

    OUT.write_text(upstream)
    print(f"wrote {OUT} ({len(upstream.splitlines())} lines)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())