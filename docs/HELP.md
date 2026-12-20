[README](../README.md) · [Installing](INSTALLING.md) · [Settings](SETTINGS.md) · [Controls](CONTROLS.md) · **Help and FAQ** · [Changelog](../CHANGELOG.md)

# Help and FAQ

[Something does not work](#troubleshooting) · [Questions](#faq) · [Known issues](../README.md#known-issues) · [Report a problem](../CONTRIBUTING.md#reporting-a-problem)

## Troubleshooting

- **"Cannot load mc3runtime.dll"**: the file must be next to `mc3.exe`. If it is there, the message says what is
  missing: on Windows N editions install the Media Feature Pack; an antivirus may also have quarantined the file
  (check it against `SHA256SUMS`).
- **The program closes at once, or the game crashes**: start it again and press **Report** in the notice, or open the
  launcher's **About** page and press **Log folder**: `mc3port.log` says what happened last.
- **The game is not smooth**: choose 30 fps, a lower internal resolution, or the **Original** style.
- **Very low frame rate with MSI Afterburner or RivaTuner (RTSS) running**: add `mc3.exe` to RTSS with "Application
  detection level: None", or close them while playing.
- **No sound**: the game uses the output device that is the Windows default when it starts.
- **The sound is quiet**: check Volume in Settings (100 is the loudest), then the Windows volume.
- **The disc is refused**: only the European and USA releases of the Remix are supported; the launcher's message
  says what it found.
- **The update fails**: download the installer from the [latest release](https://github.com/SickSartori/mc3port/releases/latest)
  and run it; settings and saves are kept.

Still stuck? [Report it](../CONTRIBUTING.md#reporting-a-problem).

## FAQ

**Is mc3port an emulator?**
No. An emulator imitates the whole console. mc3port runs the game's own x86 code directly on your processor and only
replaces the Xbox's hardware and system around it, which is why it can run at 60 fps in 16:9 on modest PCs.

**Does it include the game?**
No. You need your own disc image of Midnight Club 3: DUB Edition Remix for the Xbox. mc3port contains none of the
game's files.

**Can I play the PS2 or PSP version with it?**
No. mc3port works only with the Xbox Remix, European or USA release.

**Is it safe? My antivirus flagged it.**
The files are built by GitHub from this repository, and each release lists their SHA-256 in `SHA256SUMS`. Some
antivirus engines flag new programs that load code at runtime, and from 0.4.0 the files are
[code signed](../SECURITY.md#code-signing-policy); Microsoft reviewed `mc3runtime.dll` 0.3.4
and confirmed it is not malware. Check your download against `SHA256SUMS`, and report a flag in
[#9](https://github.com/SickSartori/mc3port/issues/9).

**Does it work on Steam Deck?**
Not tested yet. It runs on Linux through Wine, so it may: please report how it goes.
