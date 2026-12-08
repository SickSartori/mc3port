# Third-party components

mc3port's own code is under the MIT licence ([LICENSE](LICENSE)). These parts come from others and keep their
licences:

| Component | Where | Licence |
|---|---|---|
| Dear ImGui 1.92.9b, by Omar Cornut and contributors | `third_party/imgui` | MIT, see `third_party/imgui/LICENSE.txt` |
| SDL 3.4.20, by Sam Lantinga and contributors | downloaded by CMake while building (not in the repository); its licence is in `third_party/sdl3` | zlib, see `third_party/sdl3/LICENSE.txt` |
| Recomp Achievements SDK, by Ripalda | `external/xport/third_party/rl_achievements` | Recomp Achievements License 1.0 (free for any game), see `external/xport/third_party/rl_achievements/LICENSE` |
| rcheevos, by RetroAchievements.org | `external/xport/third_party/rl_achievements/third_party/rcheevos` | MIT, see its `LICENSE` |
| cJSON, by Dave Gamble and cJSON contributors | `external/xport/third_party/rl_achievements/third_party/cjson` | MIT, see its `LICENSE` |
| Português (Brasil) translation, version 3, by refresh (https://www.nexusmods.com/midnightclub3dubeditionremix/mods/46) | `translations/pt-br.mc3patch`: differences from the disc's files, his translation carried from the PS2 game to the Xbox's files; credits in `translations/README.md` | used with the author's permission |
| Republika, by Apostrophic Laboratories | only drawn into the pictures of `hud_redrawn` (the font file is not included) | freeware, usable in any context; not to be modified for re-release or sold |
| Microsoft D3DCompiler (`d3dcompiler_47.dll`), by Microsoft | copied from the Windows SDK (`Redist\D3D\x86`) into the packages as `d3dcompiler_47_microsoft.dll`, used only under Wine | redistributable under the Windows SDK licence terms |
| Barlow Semi Condensed, by Jeremy Tribby (The Barlow Project Authors) | `third_party/fonts` | SIL Open Font License 1.1, see `third_party/fonts/OFL.txt` |
| Launcher music, by SickSartori, generated for mc3port with ElevenLabs Music through Magnific | `res/launcher_music.mp3` | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) |
| Installer, built with Inno Setup by Jordan Russell and Martijn Laan | `installer/` | Inno Setup licence (free, including commercial use) |

The fonts and the music are built into `mc3runtime.dll` as resources; SDL and the Recomp Achievements SDK are linked into it.

The launcher music was made with ElevenLabs Music: if you reuse it, the [ElevenLabs Music Terms](https://elevenlabs.io/music-terms)
apply too (for example, no film, TV, radio or commercial games, and no music libraries).

Not included, and never distributed: anything from Midnight Club 3: DUB Edition Remix. The launcher's logo and
pictures, and all of the game, are read from the player's own disc image at run time. They belong to Take-Two
Interactive / Rockstar Games.
