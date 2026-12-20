# Contributing to mc3port

The most useful help is a good report: what you did, what you saw, and the log.

## Reporting a problem

Press **Report a problem** in the launcher's bottom bar (or in the in-game menu): it opens the form on GitHub with
your version and PC filled in, and the folder with `mc3port.log` to attach. After a crash, the launcher says so at
the next start, makes `mc3port-crash-report.zip` and offers to report it. Nothing is sent by itself; the log holds
your Windows user name in its paths. On Linux, please also give the distribution, the Wine or Proton version and the
graphics driver.

Before you write, a look at [Help and FAQ](docs/HELP.md) and at the
[open issues](https://github.com/SickSartori/mc3port/issues) may save you time. Please do not ask for game files or disc
images, and do not attach any.

## Building from source

mc3port's game-specific code is here; the shared runtime it builds on (the Xbox kernel, memory and threads, the
graphics chip's registers and textures, disc reading) is an open-source library shared with
[sm2port](https://github.com/SickSartori/sm2port): [xport](https://github.com/SickSartori/xport), a git
submodule in `external/xport`.

You need Visual Studio 2022 or newer with "Desktop development with C++" (MSVC x86 tools, Windows
SDK, CMake tools), `git submodule update --init`, then from a Developer PowerShell in the project folder:

```
cmake -S . -B build/pc-x86 -A Win32
cmake --build build/pc-x86 --config Release
ctest --test-dir build/pc-x86 -C Release
```

`pwsh -File tools/package.ps1` builds the release zip, the installer (with [Inno Setup](https://jrsoftware.org/isinfo.php)
6.6 or newer) and their `SHA256SUMS` in `dist/`. Technical notes, test switches and debugging tools are in
[docs/DEVELOPMENT.md](docs/DEVELOPMENT.md) (in Italian).
