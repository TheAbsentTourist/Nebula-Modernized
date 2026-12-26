# Nebula-Modernized

**Nebula-Modernized** is an unofficial, in-progress, modified fork of [Nebula](https://github.com/keepvaibin/nebula) by
[keepvaibin](https://github.com/keepvaibin). The original Nebula aims to remain an accurate native PC port of
**Super Mario Galaxy**; this fork keeps that foundation while modifying selected gameplay elements, including fully rebuilt modern camera controls, optional movement changes like snappier turning, faster ground pounds, etc, and more to be added in the future. You need your own copy of the game.

**Supported platforms:** This fork **actively supports Windows PC only** at the moment. Other platform trees may remain from upstream; use [keepvaibin/nebula](https://github.com/keepvaibin/nebula) for Linux, macOS, Android, and iOS.

[Build from source](#build-from-source) ·
[Changes from upstream](#changes-from-upstream) ·
[Install](docs/using-nebula/installing-nebula.md) ·
[Controls](docs/using-nebula/keyboard-and-controller-controls.md) ·
[Modding](docs/modding/index.md) ·
[Issues](https://github.com/TheAbsentTourist/Nebula-Modernized/issues)

If you want the unmodified, accurate port or official prebuilt releases, use
[keepvaibin/nebula](https://github.com/keepvaibin/nebula) ([nebula.keepvaibin.com](https://nebula.keepvaibin.com/)).

This fork is **not affiliated with main Nebula** ([keepvaibin/nebula](https://github.com/keepvaibin/nebula)) and is not affiliated with or endorsed by keepvaibin, laihco, SMGCommunity, or Nintendo.

## Changes from upstream

Merged upstream Nebula **v2.0.0** (`f326d6add`, December 2026). Modified per GNU GPL v3.0 Section 5(a):

- Native C++ orbit camera and modernized mouse/controller camera controls, plus optional Odyssey-style movement tweaks.
- Executable names, save folders, and settings paths are still shared with upstream Nebula (`Nebula.exe`,
  `%LOCALAPPDATA%\Nebula\saves`) unless changed later.
- GitHub Actions and signed auto-updates are not configured for this fork; builds are compiled locally from source.
- Player support and documentation target **Windows PC** only; non-PC install guides were removed from this fork's docs.

## What's in Nebula 2

Nebula 1 was a static recompilation of the original executable for Windows. Nebula 2 is built directly from the
[Petari](https://github.com/SMGCommunity/Petari) C++ decompilation and replaces the console-era engine layers (graphics,
audio, loading, UI, particles, input and saves) with native ones while keeping the original gameplay, physics and
60 Hz game logic intact.

- **Windows PC (this fork):** Direct3D 12, Direct3D 11 and Vulkan in one install (Windows 7 SP1–11). Upstream v2.0.0
  also ships Linux, macOS, Android, and experimental iOS builds; see [keepvaibin/nebula](https://github.com/keepvaibin/nebula).
- **Regions and languages:** North America (RMGE01), Europe (RMGP01) and Japan (RMGJ01) discs, with Nebula's menus in
  the game's language; Korea (RMGK01) is experimental upstream.
- **Graphics:** Three looks — Original, Enhanced, and Ray Traced (on Direct3D 12 or Vulkan with inline ray queries;
  LOW–ULTRA presets; DLSS Ray Reconstruction or NVIDIA NRD denoiser downloaded once). 3D water, draw-list renderer,
  10-bit blending, stencil shadows, HDR, MSAA/SMAA/DLAA, SSAO/GTAO, dynamic resolution, curved surface smoothing,
  Dolphin-format texture packs and replacement movies (MP4, MKV, WebM).
- **Upscaling and frame rate:** DLSS, FSR 1, FSR 3, XeSS, SGSR 2, plus native frame interpolation, DLSS/FSR Frame
  Generation and NVIDIA Reflex on supported Windows GPUs.
- **Audio and text:** Native floating-point mixer at your device's sample rate with per-category volume controls (music,
  voices, cutscenes, ambience) and crisp signed-distance-field fonts.
- **Mods and setup:** No compiling during install — Nebula Setup imports your disc once into a `game.pak`, supports
  portable installs, and runs `.luma` mods with LumaKit and [LumaLink](https://github.com/keepvaibin/lumalink).

## What's in this repository

| Part | What it is | Source |
|---|---|---|
| Nebula | The game. Runs Super Mario Galaxy and includes the settings menu, mods, saves and updates. | `runtime/`, `native/`, `platform/` |
| Game module | The game code from the [Petari](https://github.com/SMGCommunity/Petari) decompilation (`smg_game.dll` on Windows). | `native/` |
| Nebula Setup | Windows installer. Installs, updates, repairs and uninstalls Nebula, or sets up a portable copy. | `installer/native/` |
| Nebula starter | The `Nebula.exe` in the install folder. Starts the installed version of the game. | `installer/native/start.cpp` |
| Game importer | Reads your disc image and cooks the game files into `game.pak`. Setup uses it. | `crates/nebula-import` |
| LumaKit | The library mod that comes with the game, built from LumaLink's source. | `installer/lumakit/` |

[LumaLink](https://github.com/keepvaibin/lumalink) is a separate app for making, checking and converting mods.

## Credits and how this project was made

- **Upstream Nebula:** [keepvaibin](https://github.com/keepvaibin) created and maintains
  [Nebula](https://github.com/keepvaibin/nebula), the native PC port this fork is based on.
- **Upstream Nebula branding:** [laihco](https://github.com/laihco) created upstream Nebula's original icons, brand
  artwork, and website (no AI was used for them). Upstream Nebula's logo, icons, and brand art are not used as
  Nebula-Modernized's branding and are being removed/replaced in this fork.
- **Code:** AI tools were used to help write and maintain parts of upstream Nebula's host, renderer, installer, tests
  and documentation, as well as changes in this fork, directed, reviewed and tested by their respective authors.
- **Game decompilation:** The game's own logic, including Mario's physics, comes from the
  [Petari](https://github.com/SMGCommunity/Petari) decompilation by SMGCommunity, adapted for native 64-bit,
  little-endian platforms.

## Requirements

- Super Mario Galaxy (revision 0) as a disc image (ISO, RVZ, WIA, WBFS, CISO, GCZ) or extracted folder: North America
  (RMGE01), Europe (RMGP01) or Japan (RMGJ01). Korea (RMGK01, revision 0 or 1) is experimental: not yet tested on a real
  disc.
- Windows 7 SP1 or later, 64-bit (Direct3D 12 needs Windows 10); a CPU with SSE4.2; 4 GB of RAM; a GPU with Direct3D 12 or
  Direct3D 11
- Linux on x86-64 with glibc 2.39 or later (for example Ubuntu 24.04 or Fedora 40) and a Vulkan 1.1 driver
- macOS 12 or later, on Apple silicon or Intel
- Android 8 or later, 64-bit ARM, with Vulkan 1.1. Tested on Qualcomm Adreno graphics; Arm Mali graphics (for example
  Mali-G57 and Mali-G720) are experimental, and the game can stop during the opening there (issues 82 and 83).
- Not tested: AMD graphics cards, the Steam Deck, Windows 7, Intel Macs, ray tracing on Intel Arc, and HDR,
  controllers, gyro and sound by hand on a Linux desktop.
## Install

- Run `Nebula-Setup.exe`, choose your game and select **Install**. Start Nebula from the Start menu.
  Choose **Portable (choose a folder)** to keep Nebula in one folder instead.

This fork does not publish signed update packages or multi-platform release downloads. Build and install newer versions from source. Upstream Nebula can check GitHub for updates at start; if your build still does, use **Settings > SYSTEM > UPDATES**. On Windows, Nebula Setup installs signed updates when you use upstream release keys and packages.

See [Installing Nebula](docs/using-nebula/installing-nebula.md) for details.

## Settings

Press **F1** on a keyboard, **View + Menu** on an Xbox controller or **Minus + Plus** on a Switch controller to open
the settings in the game.

## Saves

Each release of the game keeps its save as `<code>/Nebula.sav` in the saves folder (`RMGE` North America, `RMGP`
Europe, `RMGJ` Japan). The saves folder is `%LOCALAPPDATA%\Nebula\saves`.Europe, `RMGJ` Japan, `RMGK` Korea). On Windows the saves folder is `%LOCALAPPDATA%\Nebula\saves`; on Linux,
`~/.local/share/Nebula/saves`.
To import or export saves, open **Settings > GENERAL > SAVES**. **Import saves** reads a `.zip` exported by Nebula, a
`Nebula.sav`, a `GameData.bin` from Dolphin, a Wii or the Nintendo Switch release, or a Wii SD card save
(`data.bin`). Choose **Replace** to confirm; Nebula moves the save it replaces to a dated backup folder beside the
saves folder and restarts. **Export saves** writes all saves to one `.zip` file where you choose.

To import a Dolphin save, right-click Super Mario Galaxy in Dolphin, choose **Open Wii Save Folder**, and import the
`GameData.bin` from that folder.

## Languages

Each disc plays in its own languages, and Nebula's menus use the game's language. The North American, European and
Japanese discs hold ten language versions between them (English, French and Spanish each in a North American and a
European version).

| Disc | Languages |
|---|---|
| North America (RMGE01) | English, French, Spanish |
| Europe (RMGP01) | English, French, German, Spanish, Italian, Dutch |
| Japan (RMGJ01) | Japanese |
| Korea (RMGK01) | Korean (experimental: not yet tested on a real disc) |

## Mods

A mod is a single `.luma` file that works on every supported disc. To add one, drop it on the game
window or open **Settings > MODS**. Use [LumaLink](https://github.com/keepvaibin/lumalink) to make mods and to convert
Riivolution mods and texture packs. See the [modding documentation](docs/modding/index.md).

## Build from source

Tools:

- CMake 3.24 or later, and Ninja
- LLVM 21 or later (game module)
- Rust stable with the MSVC target (game importer)
- Visual Studio 2022 C++ tools and the Windows SDK (Windows host and Setup)

In PowerShell, run `. .\tools\enter_msvc_environment.ps1` first. CMake downloads the other dependencies from pinned
archives and checks each by SHA-256.

### Import the game

```powershell
cargo build --release --locked -p nebula-import
.\target\release\nebula-import.exe identify D:\Games\SMG.rvz
.\target\release\nebula-import.exe import D:\Games\SMG.rvz --output D:\nebula\content
```

`identify` must report RMGE01, RMGP01, RMGJ01 or RMGK01. An extracted game folder also works. The content folder then holds
`game.pak`.

### Build the host

```powershell
cmake -S . -B build\host -G Ninja -DCMAKE_BUILD_TYPE=Release -DNEBULA_VULKAN=ON -DNEBULA_D3D11=ON
cmake --build build\host --target Nebula NebulaVk NebulaD11
```

This builds one program for each renderer: `Nebula.exe` (Direct3D 12), `NebulaVk.exe` (Vulkan) and `NebulaD11.exe`
(Direct3D 11). `Nebula.exe` starts the other two when **Renderer** in **Settings** or `--renderer` asks for them. The
programs are built for AVX2. For CPUs without AVX2, configure a second folder with `-DNEBULA_HOST_BASELINE=ON`. It
builds `Nebula-x86-64-v2.exe`, `NebulaVk-x86-64-v2.exe` and `NebulaD11-x86-64-v2.exe`, which go beside the others.

### Build the game module

```powershell
.\native\build.ps1 -Petari native\petari -Build build\game
```

This builds `build\game\smg_game.dll` and `build\game\x86-64-v2\smg_game.dll` (CPUs without AVX2). Add `-Pgo` for a
release build with ThinLTO and the profile in `native/pgo`.

### Run

Put `Nebula.exe` and `smg_game.dll` in one folder, then run:

```powershell
.\Nebula.exe --pak D:\nebula\content\game.pak --saves "$env:LOCALAPPDATA\Nebula\saves"
```

### Run the tests

Every check, from one command at four levels: `--quick` (minutes), `--main`, `--long` and `--final`
(docs/plan/04-GATE-AND-MAIN.md). The runs in the game need `game.pak`:

```powershell
python tools/gate/gate.py --quick --pak D:\nebula\content\game.pak
```

The unit tests alone:

```powershell
cmake -S . -B build\host -DNEBULA_EXTRA_CMAKE=tools/test_driver/test_driver.cmake
cmake --build build\host
ctest --test-dir build\host --output-on-failure
.\native\build.ps1 -Petari native\petari -Build build\game -Target native_tests
ctest --test-dir build\game --output-on-failure
cargo test -p nebula-import -p luma-validate
```

### Build the packages

- Windows: `installer\build-native-setup.ps1` builds `Nebula-Setup.exe` and the Nebula starter.

Each script lists its arguments at the top. Each takes a folder holding `lumakit.luma` (`-ShippedMods`, `--shipped`
or `-m`): copy `installer/lumakit/lumakit.luma` there. `tools/build_lumakit.py` builds LumaKit from LumaLink's
`lumakit` folder, at the LumaLink commit in `tools/lumacore/lumalink.commit`, and checks that the file in
`installer/lumakit` is that build.

## Known issues

- Heavy background CPU load can make the audio skip.
- HD replacement movies at 4K need hardware video decoding.

Report problems with this fork on the
[Nebula-Modernized issue tracker](https://github.com/TheAbsentTourist/Nebula-Modernized/issues) rather than upstream
`keepvaibin/nebula`. If the game closes unexpectedly, attach the crash report from `%LOCALAPPDATA%\Nebula\crashes`.

## License
Nebula-Modernized and upstream Nebula are licensed under the GNU General Public License v3.0 only
([LICENSE](LICENSE)). Third-party code and its licenses are listed in [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).

If Nebula closes unexpectedly,
attach the crash report: [where it is on each system](docs/using-nebula/error-codes.md#about-error-codes).
Nebula is Copyright (C) 2026 keepvaibin and licensed under the GNU General Public License v3.0 only
([LICENSE](LICENSE)). It is open source, closed contribution: forks must keep the attribution [NOTICE](NOTICE) asks
for, and pull requests are not accepted at this time ([CONTRIBUTING.md](CONTRIBUTING.md)). Third-party code and its
licenses are listed in [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
This fork builds on [Nebula](https://github.com/keepvaibin/nebula) (keepvaibin), the Petari decompilation
(SMGCommunity), Aurora, Dusklight, SMAA, AMD FidelityFX, NVIDIA Streamline and the `nod` disc library.

"Super Mario Galaxy", "Wii" and "Nintendo" are trademarks of Nintendo.
