---
title: Installing Nebula
shortTitle: Install Nebula
intro: Install Nebula-Modernized on Windows from your own Super Mario Galaxy disc image.
contentType: how-tos
---

## About installing Nebula

Nebula-Modernized plays Super Mario Galaxy on **Windows PC**. This fork does not ship Linux, macOS, Android, or iOS builds; use [upstream Nebula](https://github.com/keepvaibin/nebula) for those platforms.

Build Windows binaries from [the README build steps](https://github.com/TheAbsentTourist/Nebula-Modernized#build-from-source), or install with `Nebula-Setup.exe` after you build the Windows installer from source.

The installer reads the disc image you choose and prepares the game from it. Nebula reads the North American (RMGE01), European (RMGP01) and Japanese (RMGJ01) discs, as an ISO, RVZ or WBFS file or an extracted disc folder.

Each disc plays in its own languages: the North American disc in English, French and Spanish; the European disc in English, French, German, Spanish, Italian and Dutch; the Japanese disc in Japanese. Nebula's own menus are in all 14 of the game's languages.

## Requirements

| Item | Requirement |
|---|---|
| OS | Windows 7 SP1 or later, 64-bit (Direct3D 12 needs Windows 10) |
| GPU | Direct3D 11 or Direct3D 12 |
| CPU | SSE4.2 |
| RAM | 4 GB |
| Game | Your own Super Mario Galaxy (revision 0) disc image or extracted folder |

### Preparing the game

Nebula prepares the game from your disc below normal priority and leaves one processor free, so you can keep using the computer meanwhile. To choose the number of workers yourself, from 1 to 64, set the environment variable `NEBULA_IMPORT_WORKERS` before you run Nebula Setup, or pass `--import-workers N` to `Nebula-Setup.exe`, or `--workers N` to `nebula-import`.

## Installing on Windows

1. Build `Nebula-Setup.exe` with `installer\build-native-setup.ps1` (see the repository README), or use a setup build you already made.
1. Run `Nebula-Setup.exe`.

   The file may be unsigned, so Windows SmartScreen can show "Unknown publisher". Click **More info**, then **Run anyway**.

   > [!IMPORTANT]
   > Windows 11 **Smart App Control** is a different thing. Where it is on, Windows refuses to start Setup, and there is no **Run anyway** button. You can turn it off in **Windows Security** > **App & browser control** > **Smart App Control settings**. An up-to-date Windows 11 can turn it on again in the same place; it then blocks Nebula too. It is fine to leave it on and not install Nebula on that PC.
   >
   > If Windows says that the **side-by-side configuration is incorrect**, `Nebula-Setup.exe.manifest` lies next to Setup. Delete it: only updates read that file, on GitHub.

1. Select your game and click **Install**.

   The [ray tracing denoiser](#the-ray-tracing-denoiser) is selected for download in Setup. Clear its checkbox to install without it, which needs no internet connection.

1. Start **Nebula** from the Start menu.

On Windows 7 and 8.1, Setup asks for the Universal C Runtime update (KB2999226) when Windows Update has not installed it. On Windows 7, mods' own shaders on Direct3D 11 also need the shader compiler update (KB4019990).

Nebula Setup also updates, repairs and uninstalls Nebula. Each update keeps the version before it. To go back to it, open Nebula Setup and choose **Restore Nebula VERSION**.

### Windows on ARM

Nebula runs on Windows on ARM through Windows' x64 emulation. Install it with `Nebula-Setup.exe` as on any other Windows PC.

## Updates

This fork does not configure signed auto-updates or GitHub release packages. Install a newer build the same way you installed the current one.

Upstream Nebula checks GitHub for updates at start. If you run a build that still has that behavior, open **Settings** > **SYSTEM** > **UPDATES** > **Check for updates**, or turn **Check at start** off.

### The ray tracing denoiser

The **Ray Traced** look needs NVIDIA's denoiser plug-in. Nebula downloads it during Setup or import when you leave the denoiser option on. See upstream [Nebula](https://github.com/keepvaibin/nebula) release notes if you install without it and add the archives later.

## Further reading

* [Command-line arguments](command-line-arguments.md)
* [Keyboard and controller controls](keyboard-and-controller-controls.md)