<div align="center">

<img src="docs/logo.png" alt="mc3port logo" width="150">

# mc3port · Midnight Club 3: DUB Edition Remix PC Port

**An unofficial native PC port of Midnight Club 3: DUB Edition Remix for the original Xbox.**<br>
True widescreen, 60 or 120 fps, up to 5K and optional modern effects, running from your own disc image.

<a href="https://recomplauncher.com/game/mc3port"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

<a href="https://ko-fi.com/sicksartori"><img alt="Support me on Ko-fi" src="https://ko-fi.com/img/githubbutton_sm.svg" height="36"></a>

[![Latest release](https://img.shields.io/github/v/release/SickSartori/mc3port?label=release)](https://github.com/SickSartori/mc3port/releases/latest)
[![Downloads](https://img.shields.io/github/downloads/SickSartori/mc3port/total)](https://github.com/SickSartori/mc3port/releases)
[![Platform](https://img.shields.io/badge/platform-Windows%20%7C%20Linux%20(Wine)-blue)](docs/INSTALLING.md)
[![Licence](https://img.shields.io/github/license/SickSartori/mc3port)](LICENSE)

**[Download](https://github.com/SickSartori/mc3port/releases/latest)** ·
[Installing](docs/INSTALLING.md) ·
[Settings](docs/SETTINGS.md) ·
[Controls](docs/CONTROLS.md) ·
[Help and FAQ](docs/HELP.md) ·
[Changelog](CHANGELOG.md)

![The title screen in the game's own 16:9 mode](docs/screenshots/title-16x9.jpg)

</div>

> [!IMPORTANT]
> **You need your own, legally obtained copy of the game.** No game data is included or distributed: mc3port reads
> everything from your disc image while it runs. Please do not ask for game files or disc images, and do not share them.
>
> mc3port is an unofficial, non-commercial fan project. It is not affiliated with, endorsed by or sponsored by Rockstar
> Games, Take-Two Interactive or Microsoft. Midnight Club is a trademark of Take-Two Interactive Software.

## How to play

1. **Have a disc image** (`.iso` or `.cci`) of your own copy of Midnight Club 3: DUB Edition **Remix** for the Xbox, the
   European or the USA release ([which ones work](docs/INSTALLING.md#which-disc-images-work)).
2. **Get mc3port** from [RecompLauncher](https://recomplauncher.com/game/mc3port), or download the installer or the portable
   zip from the [latest release](https://github.com/SickSartori/mc3port/releases/latest).
3. **Start it, choose your disc image and press PLAY.**

It needs Windows 10 or 11 (64-bit) and a graphics card with Direct3D 11; a fast processor core matters more than a powerful
graphics card. Nothing else to install, except the Media Feature Pack on Windows N editions.
More in [Installing](docs/INSTALLING.md).

## Screenshots

| mc3port's HUD | The game's own HUD |
|---|---|
| ![Driving in 16:9 with mc3port's HUD](docs/screenshots/hud-mc3port.jpg) | ![The same street with the game's own HUD](docs/screenshots/hud-original.jpg) |
| **The launcher** | **Its settings** |
| ![The launcher](docs/screenshots/launcher.jpg) | ![Launcher settings: the style above the tabs, then the Display tab](docs/screenshots/launcher-settings.jpg) |

<sub>The launcher speaks English, Italian, Portuguese and Spanish, following Windows. The game content in the screenshots
belongs to its owners.</sub>

## Features

mc3port is a port, not a remaster: it runs the original 2005 game, with its own cars, cities, physics and
soundtrack. The game's x86 code runs natively on your PC, and mc3port replaces the Xbox around it: the kernel, the
NV2A graphics chip (on Direct3D 11), the sound chip (on XAudio2) and the controllers (on SDL3).

| | Xbox | mc3port |
|---|---|---|
| Aspect ratio | 4:3, or 16:9 with a stretched HUD | **True 16:9**: the game's widescreen mode, wider view, HUD kept round |
| Frame rate | 30 fps | **60 fps**, 30 like the Xbox, or 120 on a fast processor |
| Resolution | 480p | **Up to 5K**, or as many lines as your screen, with 16x anisotropic filtering |
| Picture | as shipped | **Modern effects**, all optional: glow, sharpening, colour, vignette, ambient occlusion (F10 to compare) |
| Controllers | Xbox pads | Xbox, **PlayStation, Switch** and most USB or Bluetooth pads, or the **keyboard** with rebindable keys |

Around the game:

- **A launcher** that checks your disc, sets everything up on the first start and holds every setting.
- **An in-game menu** (F1, or Back+Start on a controller) with the same settings and controls; it pauses the game.
- **A HUD of its own**, optional: speedometer, rev counter, gear, nitrous, slipstream, special ability and damage drawn sharp at any resolution.
- **Sharp 2D pictures**: the radar's map, icons, letters and the cars' stickers enlarged with clean edges.
- **Your own music** on the game's radio: playlists made in the launcher's Music page from MP3, FLAC, WAV, WMA or M4A
  files, chosen in the game in Pause > Options > Audio Options.
- **PS2 loading-screen music**, optional, from your own WAV files: see [loading_music/README.md](loading_music/README.md).
- **Cheats** in the in-game menu: money for your career, infinite nitrous, no damage, the special ability of your choice, and the
  game's own codes with what each one does.
- **Quality of life**: frame counter, opening films skipped, readable loading screens if you want them, an update
  check with a verified download, and a crash report that fills in the bug form for you.

## Linux (experimental)

mc3port also runs on Linux through Wine or Proton, with a package that sets it up for you. It is only partly tested: see
[Linux](docs/INSTALLING.md#linux-experimental).

## Known issues

- Only the European and USA releases of the Remix are supported.
- Online play (Xbox Live) is not available. Split screen works.
- On screens wider than 16:9, choose 21:9 in the settings: the menus keep their 16:9 shape and the race's texts come in towards the middle, and films and loading screens keep bars at the sides.
- Of the Xbox sound chip's own effects only the reverb is reproduced (since 0.4.4, with Windows' own reverb taking the chip's place): the others the game loads with it are not, and the sound is in stereo only.

See the [open issues](https://github.com/SickSartori/mc3port/issues) for anything reported since.

## Questions, problems, code

- **Something does not work?** [Help and FAQ](docs/HELP.md), then
  [how to report a problem](CONTRIBUTING.md#reporting-a-problem).
- **Want to build it?** [Building from source](CONTRIBUTING.md#building-from-source).

## Code signing policy

The Windows files are code signed by the author, who publishes as **Open Source Developer Gabriel Sartori**:
[how they are built and signed](SECURITY.md#code-signing-policy).

## Privacy

No personal data collected and no telemetry; the only connection made on its own is the update check, which can be turned off:
[the details](SECURITY.md#privacy).

## How this was made

mc3port was written with heavy use of AI (Anthropic's Claude), directed and tested by the author on real hardware.
xemu and other open-source Xbox projects were studied as references only; no code was copied from them.

<details>
<summary>Credits</summary>

- [Dear ImGui](https://github.com/ocornut/imgui) by Omar Cornut, MIT licence: the launcher's interface.
- [SDL](https://github.com/libsdl-org/SDL) by Sam Lantinga and contributors, zlib licence: the controllers.
- [Barlow](https://github.com/jpt/barlow) by Jeremy Tribby, SIL Open Font License: the launcher's font.
- The launcher's background music was generated for mc3port with ElevenLabs Music (through Magnific), and is under
  [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).
- The Português (Brasil) translation is by **refresh** (translation and romhack, version 3,
  [Nexus Mods](https://www.nexusmods.com/midnightclub3dubeditionremix/mods/46)), made for the PS2 game and used with his permission; mc3port
  carries it to the Xbox's files and ships it as differences from the disc's files (`translations/README.md`). Added
  at the suggestion of [NAKADANI's video](https://youtu.be/i5IWJ2krkeo).
- The HD HUD's dials have their numbers and words in Republika by Apostrophic Laboratories (freeware); the font file is
  not in mc3port, only the pictures drawn with it (`hud_redrawn/README.md`).
- The program icon is mc3port's own, in the spirit of the game's logo.
- The launcher's backgrounds were generated for mc3port with Magnific (`backgrounds_port/README.md`); its logo was made
  from the game's, with a "PC Port" tag (`textures_port/README.md`).

</details>

## Supporting the project

[![Ko-fi](https://img.shields.io/badge/Ko--fi-buy_me_a_coffee-FF5E5B?style=for-the-badge&logo=kofi&logoColor=white)](https://ko-fi.com/sicksartori)

mc3port is free and always will be: no paid builds, no early access, no locked features. If you enjoy it and want to
say thanks, you can support its author on [Ko-fi](https://ko-fi.com/sicksartori). It is never needed to play, and it buys nothing: it gives more time for fixes,
features and the next port.

## Licence

mc3port's code in this repository is released under the [MIT licence](LICENSE), and so is the shared runtime
[xport](https://github.com/SickSartori/xport). Third-party parts keep their own licences, listed in
[THIRD_PARTY.md](THIRD_PARTY.md). The game itself, and everything read from your disc, belongs to its owners.
