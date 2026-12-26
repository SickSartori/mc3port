[README](../README.md) · [Installing](INSTALLING.md) · **Settings** · [Controls](CONTROLS.md) · [Help and FAQ](HELP.md) · [Changelog](../CHANGELOG.md)

# Settings

Everything is in the launcher's **Settings** page, in the in-game menu (F1), and in `mc3port.ini`, where each key is
explained. Language, frame rate, aspect ratio and resolution apply the next time the game starts; the others at
once.

[Styles](#styles) · [Display](#display) · [Graphics](#graphics) · [Effects](#effects) · [Game](#game) · [Audio](#audio) ·
[Only in the settings file](#only-in-the-settings-file) · [Pictures](#replacement-pictures) · [Mods](#mods) ·
[Performance](#performance)

## Styles

The quickest choice: the **Style** tab shows the three styles side by side with what each one sets.

- **Enhanced** (the default): 60 fps, 16:9, your screen's resolution, 16x texture filter, modern effects, mc3port's
  HUD, sharp pictures, slightly brighter headlights, no opening films, no wait on loading screens.
- **Original**: the game as on the Xbox: 30 fps, 4:3, 480p, speed blur and light streaks, the Xbox's headlights, the
  game's HUD, opening films, loading screens of 8 seconds.
- **Custom**: your own values, kept while you try another style. Language, volumes, window mode, speed unit and keys
  are never touched by a style.

## Display

**Automatic setup**, at the top, fits the settings to your screen and graphics card when you press Apply (the launcher does
it by itself at the first start).

| Setting | What it does |
|---|---|
| Aspect ratio | 16:9 (the game's widescreen mode), 4:3, or 21:9: your screen's own shape when it is wider than 16:9 (21:9, 32:9), with the view widened to the sides; films and loading screens stay 16:9, with bars at the sides |
| Field of view | how wide the camera sees, 75% to 130% of the game's own (100%, the default); it changes at once, also from the in-game menu |
| Window mode | in a window, or full screen without a border (Alt+Tab is instant); F11 or Alt+Enter while playing |
| Frames per second | 60, 30 like the Xbox, or 120 for a fast processor and a screen of 120 Hz or more |
| VSync | off by default: more frames per second, but the picture can tear (a horizontal line where two frames meet). On: it never tears, but a PC that cannot keep up may drop to 30 fps |

## Graphics

| Setting | What it does |
|---|---|
| Internal resolution | Auto (as many lines as your screen; at most 1080 on integrated graphics), SD 480p (like the Xbox), HD 720p, Full HD 1080p, 2K 1440p, 4K 2160p or 5K 2880p |
| Texture filter | anisotropic filtering, 1x to 16x |
| Sharp pictures | the radar's map, the icons, the letters and the cars' stickers enlarged with clean edges; on by default |
| Sharp textures | the textures of roads, buildings and cars enlarged two times with clean edges, for when you see them from close: nothing is added that the game does not have, and from afar the picture is the game's own. They sharpen a few seconds after a place loads and take more graphics memory; off by default |
| Vertices on the graphics card | on by default; switch it off only to troubleshoot |

## Effects

| Setting | What it does |
|---|---|
| Gamma and brightness | the 3D scene's, with the modern effects on or off (the HUD, menus and films stay as they are): gamma 0.8 to 1.4 (1, the default, is the game's), brightness 80 to 120% (more lifts the dark parts) |
| Headlights | how much light your car's headlights cast, 80% to 160%, with the modern effects on or off: 100% is the Xbox's, 120% the default |
| Modern effects | glow, sharpening, colour, vignette and ambient occlusion, on or off (F10 while playing); under them every value by itself, speed blur and light streaks too |

## Game

| Setting | What it does |
|---|---|
| Game language | English, French, German, Spanish, Italian or Português (Brasil); by default like Windows. Português (Brasil) is refresh's translation: the first time, mc3port makes its files from your disc (about 1.1 GB in `translations\pt-br` in the data folder, some seconds) |
| HUD | the game's, or mc3port's: speedometer, rev counter, gear, nitrous, slipstream, special ability, damage and the radar's ring drawn again, sharp at any resolution, in mph or km/h (the radar's map stays the game's) |
| Loading screens | how long the game waits before loading, with the screen animating: 2 seconds (off, the default), or 4, 8 or 12; any other number in `mc3port.ini` (`loading_screen_seconds`), never less than 2 |
| Skip the opening films | the Rockstar logos and the game's intro, straight to the title screen; on by default |
| Frame counter | frames per second in a corner while playing; off by default |
| Pause in the background | opens the in-game menu (and pauses) when you switch to another window; on by default |
| Controller rumble | how strongly the controllers rumble, 0 to 100% of what the game asks (100%, the default); 0 turns it off |

## Audio

| Setting | What it does |
|---|---|
| Volume | the game's sound, 0 to 100; even at 100 there is room for many sounds at once without distortion |
| Reverb | the game's echo, in the places of the city where the game sets one (it picks a kind of room, from a concert hall to an alley, and turns it on and off as you drive), as the Xbox's sound chip plays it; on by default, off for the drier sound of earlier versions |
| Launcher music | how loud the launcher's own background music is; 0 turns it off |

## Only in the settings file

In `mc3port.ini` (see [where your files are](INSTALLING.md#where-your-files-are)):

| Setting | What it does |
|---|---|
| `hud_aspect` | in 16:9 and wider, the HUD, the map, the menus and the loading screens keep their shape (1, the default) or are stretched as on a widescreen TV (0) |
| `film_fill` | in 16:9 and wider, the films (cutscenes, tutorials, rewards) are enlarged to fill the picture's width, a little of their top and bottom cut (1, the default), or keep the black bars at their sides as on the Xbox (0) |

## Replacement pictures

A PNG or JPG in a folder `textures_replace` next to `mc3port.ini`, named after a
picture's hash (16 hex digits, for example `83E5DF1E4AC28289.png`), is drawn instead of the game's picture, at any
size: the HUD's pictures and the textures of roads, buildings and cars alike. Starting the game with the environment
variable `MC3_DUMP_TEXTURE=all` saves every texture it draws with as `textures_dump\<hash>.png` next to `mc3port.ini`:
enlarge or redraw them with a tool of your own (most of the game's are 128 x 128 pixels) and put them in
`textures_replace` under the same name. `MC3_DUMP_2D=1` saves only the HUD's (see [DEVELOPMENT.md](DEVELOPMENT.md), in Italian). For a picture
with a palette (the dials) a PNG with a palette of its own keeps the game's colours: its pixels are taken as the
same palette's entries, so the HUD colour you chose still applies. Pictures in a
folder `launcher_backgrounds` (PNG, JPG and the other formats Windows reads) become the launcher's backgrounds
instead of mc3port's; the left part goes under the menu.

## Mods

A file in a folder `mods` next to `mc3port.ini`, with the path it has on the disc (for example
`mods\flash\bg_main.xbck`), is read instead of the disc's. The same goes for the files inside the game's archives
(`assets_x.dat` to `assets_x.dat_5`), with their path in the archive: `mods\tune\vehicle\vehicle.lst`, or a car's
`mods\resources\vehicle\vp_350z_04\vp_350z_04.xbck`. A file the archives do not have is added, into the archive
with the deepest of its folders (a new car's folder under `resources\vehicle\` goes beside the others): a new car
comes as its files and the whole `vehicle.lst` with its block added at the end (the list's order is the saves' order,
so never in the middle). The launcher's About page opens the folder (Mods folder), and `mc3port.log` names every file
taken from it and when the game first reads it. A car's file bigger than the game's may not load: the game keeps cars in
blocks of a fixed size.

mc3port includes no such pictures or files: the folders do not exist until you make them.

## Performance

The game itself is light: most of the work is turning the Xbox's graphics commands into Direct3D 11, which the
processor does mostly on one thread. **One fast processor core matters more than a powerful graphics card.** If the
game is not smooth on your PC, choose 30 fps, a lower internal resolution or the **Original** style, and please tell
us how it runs.

The graphics shaders seen while mc3port was tested come compiled with it (`shader_cache` next to `mc3.exe`). One it
has not seen is compiled the first time it is needed, which can cause a short pause, and kept in your own
`shader_cache` folder, so later runs do not pause for it.
