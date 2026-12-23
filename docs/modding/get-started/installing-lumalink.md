---
title: Installing LumaLink
shortTitle: Install LumaLink
intro: Install LumaLink on Windows to make, check, build, test and pack Nebula-Modernized mods.
contentType: get-started
---

## About LumaLink

Nebula-Modernized modding uses **LumaLink on Windows**. LumaLink has two parts:

* The LumaLink window.
* The `lumalink` command-line tool.

LumaLink Setup installs both, with the C compiler that builds mod code (clang and lld) and LumaKit. Setup installs LumaLink for your own account only, and never asks for an administrator password.

Other LumaLink builds exist for upstream Nebula on [LumaLink releases](https://github.com/keepvaibin/lumalink/releases/latest); this fork documents Windows only.

## Choosing a Setup

| System | Setup |
|---|---|
| Windows on x64 | `LumaLink-Setup.exe` |
| Windows on ARM | `LumaLink-Setup-windows-arm64.exe` |

On Windows on ARM, `lumalink test` is not available, because its test parts are built for Windows x64 only. Every other command works.

## Installing LumaLink on Windows

1. Download `LumaLink-Setup.exe` from the [latest LumaLink release](https://github.com/keepvaibin/lumalink/releases/latest). On Windows on ARM, download `LumaLink-Setup-windows-arm64.exe`.

   To download it from PowerShell instead, run one of these commands:

   ```shell
   curl.exe -fLO https://github.com/keepvaibin/lumalink/releases/latest/download/LumaLink-Setup.exe
   curl.exe -fLO https://github.com/keepvaibin/lumalink/releases/latest/download/LumaLink-Setup-windows-arm64.exe
   ```

1. Run it, choose your options, and click **Install**.

## Setup options

| Option | Default | Effect |
|---|---|---|
| **Add LumaLink to PATH** | On | `lumalink` works in any new terminal. |
| **Start menu shortcut** | On | Lists the LumaLink window with your other programs. |
| **Desktop shortcut** | Off | Puts the LumaLink window on your desktop. |
| **Check for updates when LumaLink starts** | On | Offers new versions. For more information, see [Updating LumaLink](#updating-lumalink). |

You can also change the folder LumaLink is installed in. When you run Setup again, it keeps your last choices.

### Where LumaLink is installed

| Item | Location |
|---|---|
| Program folder | `%LOCALAPPDATA%\Programs\LumaLink` |
| The window | Start menu: **LumaLink** |
| Uninstalling | **Settings** > **Apps** > **Installed apps** |

Uninstalling LumaLink leaves your mods where they are. It removes the targets you added and the game files you imported with LumaLink.

### How Setup changes PATH

With **Add LumaLink to PATH** on, a new terminal runs `lumalink` from any folder. Terminals that are already open do not see the change, so open a new one.

Setup adds LumaLink's folder to your own PATH, not the system's. Without PATH, run LumaLink by its full path, for example `%LOCALAPPDATA%\Programs\LumaLink\lumalink.exe --help`.

### Opening .luma files

Setup adds LumaLink to the **Open with** list for `.luma` files. When Nebula is installed, opening a `.luma` file still starts Nebula.

## Installing LumaLink from a script

To install without a window, run Setup with `--silent`. Setup prints the result.

```shell
LumaLink-Setup --silent
```

| Option | Effect |
|---|---|
| `--desktop-shortcut` | Adds the desktop shortcut. |
| `--folder FOLDER` | Installs in FOLDER, given as a full path. |
| `--no-menu` | Adds no Start menu shortcut. `--no-start-menu` also works. |
| `--no-path` | Does not add LumaLink to PATH. |
| `--no-update-check` | Turns off the update check. |
| `--uninstall` | Uninstalls LumaLink. With `--silent`, uninstalls without a window. |

## Updating LumaLink

With **Check for updates when LumaLink starts** on, the window checks for a new version when it opens, at most once an hour, and the command line checks at most once a day. When a new version is out, LumaLink offers it.

To install a new version now, run:

```shell
lumalink update
```

LumaLink runs a downloaded Setup only when it is signed with the LumaLink release key and is the version the release names. It deletes anything else without running it.

## Connecting LumaLink to the game

LumaLink comes with the mod SDK of the Nebula release it was made with: the game's self-description, the headers for C mods and LumaKit. This is its target. With it, `new`, `build`, `check` and `pack` work on a computer with no Nebula installed. To see the targets LumaLink has, run:

```shell
lumalink target list
```

LumaLink finds the SDK it comes with in the `targets` folder beside its program. If you copy the programs somewhere else, copy that folder with them. Without it, `target list` shows no SDK of LumaLink's own: add one from the release's `Nebula-<version>-ModSDK.zip` with `lumalink target add` (see [lumalink target](../reference/lumalink-commands/target.md)).

The rules that read the game's own files need your game files. When the installed Nebula is the target's release, LumaLink reads its files. Otherwise, import them once from your own disc image:

```shell
lumalink import "Super Mario Galaxy.iso"
```

`lumalink run` and `lumalink test` start the installed Nebula only when it is the target's release. With another release installed, they stop and name the release to install.

To make mods for another Nebula release, add its mod SDK with `lumalink target add`. For more information, see [lumalink target](../reference/lumalink-commands/target.md) and [lumalink import](../reference/lumalink-commands/import.md).

## Next steps

* [Quickstart for Nebula mods](quickstart.md)
* [LumaLink commands](../reference/lumalink-commands/index.md)
