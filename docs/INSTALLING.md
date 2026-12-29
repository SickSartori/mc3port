[README](../README.md) · **Installing** · [Settings](SETTINGS.md) · [Controls](CONTROLS.md) · [Help and FAQ](HELP.md) · [Changelog](../CHANGELOG.md)

# Installing mc3port

[What you need](#what-you-need) · [Ways to install](#ways-to-install) · [First start](#first-start) ·
[Disc images](#which-disc-images-work) · [Your files](#where-your-files-are) · [Linux](#linux-experimental)

## What you need

- **Windows 10 or 11, 64-bit**, or **Linux** through Wine ([experimental](#linux-experimental)). Nothing else to
  install: the Visual C++ runtime is built in, and Direct3D 11 and XAudio2 are part of Windows. On Windows **N**
  editions, install the Media Feature Pack first.
- **A graphics card with Direct3D 11** (feature level 11_0). A fast processor core matters more than a powerful
  graphics card: see [Performance](SETTINGS.md#performance).
- **A disc image** (`.iso` or `.cci`) of **Midnight Club 3: DUB Edition Remix** for the Xbox: the **European**
  (En, Fr, De, Es, It) or the **USA** release ([which ones work](#which-disc-images-work)).

Optional: a controller (see [Controls](CONTROLS.md)), and an internet connection for the update check only (it can
be switched off, see [Privacy](../SECURITY.md#privacy)). Without an audio device the game simply runs silent.

## Ways to install

| Way | How | Updates |
|---|---|---|
| **[RecompLauncher](https://recomplauncher.com/game/mc3port)** (easiest) | Find mc3port in the catalog and install it. The launcher checks your disc, keeps the main settings on the game's page and starts the game straight away. | Automatic |
| **Installer** | Download `mc3port-<version>-windows-setup.exe` from the [latest release](https://github.com/SickSartori/mc3port/releases/latest) and run it. It installs for your user only (no administrator rights), with Start menu and desktop shortcuts. | The launcher tells you; its Update button downloads and checks the new installer, then you press Install |
| **Portable** | Download `mc3port-<version>-windows-portable.zip`, extract it anywhere and start `mc3port\mc3.exe`. | Extract the new version over the old one |
| **Linux (Wine)** | Download `mc3port-<version>-linux-wine.tar.gz`: see [Linux](#linux-experimental). | Run `install.sh` again |

Every package contains `README.txt`, a short guide, and `CHANGELOG.md`. To check a download, compare its SHA-256 with
the release's `SHA256SUMS`. From 0.4.0 the files are code signed (see [Code signing policy](../SECURITY.md#code-signing-policy));
the certificate is new, so browsers may still warn about the download ("Keep") and Windows SmartScreen may still ask
once whether you trust them ("More info", then "Run anyway").

## First start

The launcher opens and asks for your disc image. Choose the `.iso` (or `.cci`): mc3port checks it and remembers where
it is. Pick a style, **Original** or **Enhanced**, and press **PLAY**. Next time the launcher opens on its main page,
and **PLAY** (or Enter, or A on a controller) starts the game.

## Which disc images work

XISO and full Redump dumps both work, in one file or split in parts (`name.1.iso`, `name.2.iso`: choose any part),
and so does the compressed CCI format (`.cci`, also split). mc3port checks the game's executable and tells you if
the disc is a different version:

| Release | `default.xbe` SHA-256 |
|---|---|
| Europe (En, Fr, De, Es, It) | `29d866afda9c54590a854fdfa98cf6e69d871dd3fc02da20bbbf76c3582c7b09` |
| USA | `0b3d81a02834e57864a601d473d5296cc0a2463e4b837373d91030f751fa51a3` |

A copy whose executable differs only in its header or certificate (region-free or re-signed) works too. Other
games and releases (the original DUB Edition, for example) are not supported.

## Where your files are

Settings (`mc3port.ini`), saves (`xbox_hdd`), logs (`logs`) and the shader cache live in **`Documents\mc3port`**, so
updates and uninstalling never touch them, with RecompLauncher too. A `portable.txt` (or an earlier `mc3port.ini`)
next to `mc3.exe` keeps them in the game's own folder instead.

- To keep everything next to `mc3.exe` instead (a USB stick, say), create an empty file named `portable.txt` there.
- Versions up to 0.3.0 kept the files in `%LOCALAPPDATA%\mc3port`: they keep working there, and at each start the
  launcher asks whether to move them, until you do.
- Your profiles are in `xbox_hdd\Partition1\UDATA\54540079`, laid out like the Xbox's hard disk; the launcher's
  **About** page opens that folder. For a backup, copy the whole `xbox_hdd` folder.

## Linux (experimental)

mc3port is a Windows program that also runs on Linux through **Wine**. There is no native Linux build: the Linux
package, `-linux-wine.tar.gz`, holds the same Windows build as the zip, with a script that installs and starts it
under Wine; RecompLauncher runs the Windows zip through Proton instead. It has been tested on one machine with Wine 11
under WSL2, where the whole game worked, sound included, and a player has reported it working well through
RecompLauncher. Players have since reported it working through Proton and DXVK, from RecompLauncher and from Steam,
with NVIDIA cards; since 0.4.4 mc3port compiles its shaders with Microsoft's compiler there too (see below). **Not
tested by me yet**: real Linux graphics drivers, controllers, the Steam Deck, the installer and the update check. If something goes wrong, please
[open an issue](https://github.com/SickSartori/mc3port/issues).

### How to set it up

- **A recent Wine with 32-bit support** (tested: Wine 11.0; mc3port is a 32-bit program). On Debian and Ubuntu this
  means the `i386` architecture and the 32-bit OpenGL and Vulkan libraries (`libgl1:i386`, `libegl1:i386`,
  `libvulkan1:i386`); without them Wine has no Direct3D 11 and the window stays black. The packages from
  [WineHQ](https://gitlab.winehq.org/wine/wine/-/wikis/Download) bring the rest. On Arch, `wine` needs `libpulse` too, or
  the game has no sound (`pacman -S wine libpulse`).
- **The Linux package**, `mc3port-<version>-linux-wine.tar.gz`: extract it and run `sh mc3port/install.sh`. It copies
  mc3port to `~/.local/share/mc3port`, makes a Wine prefix of its own there, checks that Direct3D 11 starts (and says
  what to install if it does not), and adds the `mc3port` command and an applications menu entry. Run it again to update. Settings and saves are in that one folder; the script says how to
  remove it.
- **Or the portable zip**, by hand: extract it, put your `.iso` in the `mc3port` folder (it is found there without
  asking) or choose it in the launcher, then run `wine mc3.exe` from that folder. Your files are then in
  `~/.wine/drive_c/users/<you>/Documents/mc3port`. With Steam, "Add a non-Steam game" pointing at `mc3.exe` starts
  it through Proton (players have reported it working).
- **Keep `d3dcompiler_47_microsoft.dll` next to `mc3.exe`**: it is Microsoft's shader compiler, which mc3port uses
  under Wine because Wine's own makes some shaders wrong (black car paint, films and menu text, issue 49).
