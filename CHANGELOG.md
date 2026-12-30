# Changelog

## 0.4.7 (2026-12-31)

### Fixed

- **The game no longer stops for good as a song of your own playlist ends** (issue 74). The game's music code could end up
  with two of its threads each waiting for the other, when a playlist's next song was started just as the last one was
  being stopped. On a fast drive it came down to a few milliseconds, so most changes of song went well; with a slow one
  imitated here, the first change was enough. The game's own music never did it.
- **The Controller menu's last rows are whole again** in widescreen with the game's HUD (issue 75): each letter low on the
  screen went its own way, towards the sides, apart from the rest of its line. The panel's foot, which ended below the
  screen, shows too.
- **The replay's list of buttons keeps the shape of its letters and its place by the left side** in widescreen (issue 76),
  as the radar and "To Skip" before a race: it was a tenth too narrow and stood where the 4:3 picture has it.
- **The ends of "Follow Vanessa!" stay with the rest as it fades** in widescreen with the game's HUD (issue 77): the text
  grows as it goes, and its first and last letters, the tallest, were taken for pieces of the HUD.
- **The pause menu is known by its own panel** in widescreen, whatever else is drawn on the left of the screen: taken for
  another kind of menu it came out squished, as in the picture of issue 73. What was on the left there is not known yet.
- **The subtitles over the game's films and the race editor's texts are no longer squished** in widescreen: they were a
  tenth narrower than the Xbox draws them, as the replay's list was. In the editor that is the box at the top and its help.
  A checkpoint's letter stays over its point there, where it slid towards the middle of the screen.
- **A long song title in split screen keeps the shape of its letters** in widescreen with the game's HUD: the ones on its
  left and right came out wider than those in the middle.
- **The game's own dials no longer flash with mc3port's HUD** as a race or a drive begins: for one frame they were there
  in place of mc3port's, with the nitrous and the special ability's gauges.
- **In split screen the song's title waits for the race** with mc3port's HUD, as the game's own does: it was shown over
  "Player 1 press START", and by the time both players had pressed it was gone, or nearly.
- **mc3port starts from a folder with any letters in its name.** A Windows user name or a folder with letters the PC's
  language does not have (Cyrillic or Japanese on an English Windows, or the Polish ł) closed it at the first start
  without a word, and again each time a setting was saved. Needs Windows 10 version 1903 or later.
- **Settings and playlists are kept when the disk fills up while they are written**: a file cut short could take the place
  of the good one.
- **Your settings no longer get lost** when the window is moved or resized at the moment the launcher saves something else:
  `mc3port.ini` could be left with a few lines only, and the disc, the style and the rest went back to their defaults.
- **Play no longer hangs for 21 seconds on a network that does not answer**, where the launcher was still waiting for its
  update check: about 8 now.

## 0.4.6 (2026-12-29)

### Fixed

- **HUD mc3port shows the car's real speed and revs.** It read them from the game's needles as if every car had the same
  dials: the speed was 8% low, and 36% in the fastest cars, whose dial goes to 250 mph (198 mph showed as 127). The
  speedometer now ends at 180, 200 or 250 mph and the rev counter where the car's engine does.
- **Fewer stops of the picture while driving on some PCs** (issues 29 and 68): the game reads its music from the disc
  image while it makes the picture, 360 KB every 20 seconds or so, and in the logs of both issues each of those reads
  stood still for 200 ms, on fast drives, for a reason not known yet. mc3port now reads a song's next piece ahead, on a
  thread of its own, and keeps it in memory, for the last four songs. In the last of those logs that covers 31 of the 40 long reads of the
  music: the first piece of a song can't be known before, and the voices and some of the city's data can still stop the
  picture as before. Tried here with a delay added to the reads: it never happened by itself on our PCs.
- **The camera shake no longer builds up above 30 fps** (issue 67): with the game's camera shake on, each frame's shake
  was added to what the frames before had left, and at 120 fps the camera swung more than three times as far as at 30
  fps, up to showing the car's side when a turbo starts. The shake near top speed was stronger too.
- **The flights over the city in the menus last as long at any frame rate** (issue 67): a second and a half, as at 60
  fps. At 120 fps they took half of it, at 30 fps twice as long.
- **A film's voices stay with the picture after a gap in the sound**: when a busy PC let the sound run out for a moment
  during one of the game's films, it resumed from where it was, and stayed that late on the picture to the film's end. It
  now skips what the gap took, for gaps of up to 0.3 seconds.
- **The squares behind LOADING reach its letters again** (issue 36): in 16:9 and 21:9 the box and the word had their right
  shape and the squares behind them did not, so they were wider and started halfway through the word. They are square
  again, and there they fill the whole box: the Xbox leaves its left side and its corners black, and so does 4:3 here.
- **A sound's voice the game could lose is given back**: when a sound of the street starts in the place of one that has
  just ended, as in a big crash, the game can forget the voice the old one held, one of 168. It happened here once in four
  minutes of driving; made to happen at every sound, it used up the voices in 15 seconds and the sounds went missing, and
  now it doesn't. It may be part of what some players hear after a long session, when sounds go missing: in the logs of
  four of them nearly all the voices were gone. Those logs show more than this explains.
- **HUD mc3port no longer flickers on a slow PC, nor goes away when the game stops for a moment**: when frames took longer
  than a tenth of a second, the last picture, shown again meanwhile, counted as new frames, and the dials and the radar went
  away until the next one. On an overloaded PC, at 7 to 17 fps, they did so 22 times in 48 seconds, and now not once.
- **At a low volume, loud effects no longer cover the music** (issue 71): mc3port turns down the effects when crashes and
  scraping pile up, so that the music stays audible, but it did so after applying the volume, and at a low one it never
  stepped in: at 5%, in that issue's log, scraping reached nine times the level it should have next to the music. The
  balance is now the same at every volume. At 100 nothing changes. It may not be all of the popping that issue is about.
- **With Wine the picture is right**: old pictures showed through the sky and the cars' paint, and HUD mc3port had no
  dials, because Wine leaves out the way mc3port cleared the picture. Proton was not touched by it.
- **Without Vulkan under Proton, mc3port says what is missing** instead of closing with nothing on the screen.
- **The Linux package's script installs all of the package**: the ready-made shaders, the HUDs' pictures, the launcher's
  backgrounds and the Brazilian Portuguese translation were left out.

### Changed

- **On RecompLauncher** the game's page has a button for the mods folder and says what PC the game needs, and a crash is no
  longer explained as Direct3D 11 not starting: the two ended with the same exit code.
- **The log says what holds the game's sound voices** when few of them have been free for ten seconds, for the reports of
  sounds that go missing.

## 0.4.5 (2026-12-26)

### Added

- **Three new cheats** in the in-game menu's Cheats page: infinite nitrous (the bottles never run out, and every car has
  at least one), no damage, and the special ability of your choice, Zone, Agro or Roar, for every vehicle from the next
  race, unlocked or not. They last until the game closes, nothing of them is saved, and in network games the nitrous and
  the ability stay as the game gives them.

- **The strength of the headlights is a setting** (issue 31), on the Effects page of the settings: 100% is the light the
  game has on the Xbox, and it goes from 80% to 160%. The default is 120% again, as up to 0.4.2: 0.4.3 and 0.4.4 had
  160%. Style Original now has the Xbox's 100%.

### Changed

- **The styles show what they set**: Style is the first tab of the settings, with Original, Enhanced and Custom side by
  side and, row by row, the value each gives every setting they differ in (frame rate, shape, resolution, HUD, effects
  and the rest). Custom shows the values choosing it brings back. The first-run guide has the same table.
- **The map's texts sit by the left side in widescreen**: the title, the legend and "Tutorials" keep the distance they
  have in 4:3 instead of moving towards the middle with the map.
- **The Cheats page says less**: one line for the whole tab, and next to none under each cheat.
- **Less work for the thread that reads the game's drawing commands**, the one that limits slower PCs: about 10% less
  time per draw in a race on the PC used for the measurements. Each time the game went back to the start of its command
  buffer, the commands before that point were read one word at a time; they are now read in blocks like the others.

### Fixed

- **The road reflects the city again** (issue 59): buildings, signs and street lamps mirrored on the asphalt, as on the
  Xbox. mc3port took the pass that adds them for a motion blur and faded it with the Motion blur setting, which is 0 by
  default. That setting now only covers the blur at high speed.
- **The headlights no longer spread a glow round trees, lampposts, railings and people** (issue 31), nor one that
  shimmers as you drive past them. The light is made of steps, which show as rings on the road above 1x, and since 0.4.3
  mc3port blurred it to hide them, past the outlines of what it falls on too. It is now smoothed along each surface only:
  outlines and leaves are as sharp as in 0.4.2, and the rings on the road are fainter than in 0.4.4.
- **The faint vertical lines near the right edge at speed are gone** (issue 32), with Motion blur on and above 1x: the
  thick ones went in 0.4.4, these were already there in 0.4.2. The speed blur lays shrunk copies of the picture over it,
  and the right edge of each took in a little of the unused strip beside the picture in memory, where the Xbox stops at
  the picture. Seen in one drive above 150 mph, with and without the change taking turns.
- **No dark rim round the shadow under the traffic** with Ambient occlusion on: that shadow is a flat shape a little above
  the road, and its edge was darkened like a step. The tyres still darken the road they stand on, and with Ambient
  occlusion off nothing changes.
- **In Portuguese, leaving the performance shop with a Mercedes SL55 AMG or CL55 AMG no longer crashes** (issue 62): in
  those two cars' translated menu file a changed address had been written one byte before another one. The other 743
  files of the translation are as before. mc3port makes the translated files again by itself at the next start.
- **Changing songs in a playlist of your own no longer freezes the game** (0.4.4): XACT reads a song stopped with the
  D-pad on to its end, but the game has already closed a custom song's file, and the game's WMA decoder went round
  without end on reads that failed. After 64 empty tries the stopped song now ends with an error, and the next one plays.
- **The game no longer runs in slow motion when the PC misses the chosen frame rate** (issue 58): its time step stayed a
  whole 1/60 s (1/120 s at 120 fps) until frames came much slower, so 90 fps out of 120 meant 75% of the speed. The step
  is now the frames' real time, and still exactly 1/60 or 1/120 s at a steady pace. In races below 30 fps with uneven
  frames too, where the time of the longest ones was lost. The scene before a race's start still goes by the chosen
  rate, so that a replay starts as its race did (issue 30): on a slower PC it lasts longer, and B skips it.
- **Pedestrians walk at their own speed above 30 fps** (issue 57): their animation, which also moves them, went on by a
  fixed amount every frame, so in the city they walked twice as fast at 60 fps and four times at 120. They now walk
  about 1 m/s at any frame rate, as at 30 fps.
- **The camera follows hills and speed in the same time at any frame rate** (issue 41): the tilt on slopes and the
  distance at speed moved a fixed share of the way every frame, so at 120 fps they reacted four times as fast.
- **The map's lower lines keep their shape in 16:9** (issue 36): opened while driving, with the game's HUD, the legend's
  last line sat too far left and "Back" was stretched, its letter away from its button. They were taken for the
  "To Skip" prompt before a race, which goes to the screen's corner.
- **The map opens in shape in widescreen** (issue 36): for two or three frames its picture and texts were still wide, some
  words split, and the line at the bottom jumped. The radar and the dials counted as still up over it.
- **More texts keep their shape in widescreen** (issue 36): the title of the garage's help was drawn twice, a little
  apart; the prompt over a race's car was squeezed for a frame after the map or the pause menu; the legal screen's logo
  and text were too wide in their first frames, as were the subtitles of a tutorial's film; as the map's tutorials or its
  "Set race as target?" closed, icons were out of place and out of shape for a moment. With the game's HUD, the messages
  in the middle of a race ("Prepare to Race", "Meet ... at the Race!") had their first and last letters stretched, and
  now and then a single letter or number came out narrower for a frame.
- **The game's own legal screen no longer stays half faded in on a fast PC** (issue 36): it stopped fading in as soon as
  the game had loaded, which on the Xbox came much later. The whole screen stayed dim, with a black line across the text
  near the top and near the bottom. mc3port's own legal screen, the default, did not have this.
- **"Vanessa is looking for a challenger!" keeps its shape as it slides in** in widescreen (issue 36): the letters of the
  name came out much wider than the others as they passed a little off the middle.
- **No faint vertical line beside the "Press Back" tip** that comes up when somebody is looking for a challenger (issue
  36): the right edge of its picture took in a little of the left one.
- **mc3port's HUD no longer reads the dials while they are being replaced**: one thread could draw from the last frame's
  values as another freed them. Found while looking for the single letters above; no crash was traced to it.
- **With mc3port's HUD, a race's time, lap and place keep their shape in 16:9 and wider**: 0.4.4 gave the game's HUD its
  shape back, but with mc3port's, the default, these texts were still a third too wide. They now have the same shape and
  place with both. With the game's HUD, the first figure of the time was wider than the others from 10 minutes up and, at
  21:9, in some races: no more.
- **The replay's list of buttons keeps its shape in 16:9 with the game's HUD** (0.4.4): "Frame Advance" lost its capitals
  to the line above, and "Replay" was stretched. The list was taken for the "To Skip" prompt before a race, which goes to
  the screen's corner, but only from a height that cuts through its lines.
- **Closing the in-game menu (F1) no longer disturbs the game's own menus and HUD**: the pause menu under it came back
  too wide for a frame, and mc3port's HUD went away half a second after F1 was pressed. The frames shown while the game
  is held no longer count as new ones.
- **The window can't be made smaller than 800x585**, where the in-game menu's page covered the logo and its last lines.
- **Adding $10,000 no longer lowers a career's money** above $999,999: the button stopped at that figure even when there
  was more. Now it leaves the money as it is.
- **A loading screen missing from the disc image no longer closes the game** (issue 52): the game doesn't check that the
  file opened, and crashed. Another of its loading screens is shown, and the log names the missing file.
- **With a Steam Controller, Steam's own keys no longer reach the game** (issue 61): Steam can turn that controller into a
  keyboard for the desktop, and since 0.4.4 the keyboard works next to a controller, so moving the left stick could also
  press the D-pad, whose up opens and closes the map. The keyboard's own keys work as before. Not tried with the
  controller itself; the log now tells where each press of the D-pad and Back comes from.
- **The game no longer stops for good at a loading or a race's start when the PC's sound output is stuck**: Windows listed
  the device as working but it played nothing, and the game waited for sounds that never ended. It now goes on without
  sound, and the log says so.

## 0.4.4 (2026-12-20)

### Added

- **The game's reverb** (setting `reverb`, on by default; a row in the launcher's Audio page): the game picks one of
  ten kinds of room for its echo (concert hall, alley, stone corridor and others) and turns it on and off as you drive
  through the city, which the Xbox's sound chip played and mc3port ignored. Now Windows' own I3DL2 reverb plays that
  part, inside mc3port's mixer, on the sounds the game sends to it (the cars' engines, the traffic, the wind), with the
  game's own values. Heard against a console or xemu: not yet. The log says every 10 seconds how loud the reverb was
  next to the effects (`reverb peak`, `effects peak`); `MC3_AUDIO_FX=1` logs what the game asks of the sound chip's
  effects and saves the effects program it loads (`logs/effects-image.bin`).

- **Automatic setup in the launcher**: at the first start, and with Apply in Settings > Display, the launcher fits the
  settings to the screen its window is on and to the graphics card the game draws with: the internal resolution of
  the screen (720p on integrated graphics), its shape when wider than 16:9, 120 fps on a screen of 120 Hz or more with
  a card of its own. A line says what it found and what it set; the rest stays as you or the style left it. The
  first-run guide applies it after a style other than Original.

### Changed

- **The wider aspect ratio is always offered, and follows the screen the game is on**: the launcher showed the third
  shape (21:9, 32:9) only when it opened on a screen wider than 16:9, and the game then took the shape of the primary
  screen. With a 16:9 screen and a wider second one, the choice is there and the game takes the shape of the screen
  its window is on when it starts. On a 16:9 screen the choice draws as 16:9. Not tried with two screens.

- **New launcher backgrounds**: four night streets of the game's cities (San Diego, Atlanta, Detroit, Tokyo), drawn
  for mc3port in the look of the game's own graphics and sharp at any window size, in place of the disc's small
  artwork enlarged (the folder `backgrounds_port`). Pictures of your own in `launcher_backgrounds` are still shown
  instead.

- **The launcher's choices follow your PC**: the internal resolution list marks the ones above your screen's lines
  as "supersampling" (all of them can still be chosen, for a sharper picture or a bigger second screen); the third
  shape is named as your screen is when it is wider than 16:9 (21:9 or 32:9); the frame rate row says how many Hz
  your screen runs at and what suits it.

- **Quit and Back to the launcher ask first**, in the launcher and in the in-game menu, and so do the default keys in
  Controls: Cancel is selected, and B or Esc cancels. Esc or B on the launcher's first page asks too.
- **After a crash the launcher says so at the next start**: a notice over the page, with Report (the form on GitHub and
  the crash report to attach) and Close. Before, only a row and the button over the bar told it.
- **The launcher and the in-game menu are tidier**: the menu on the left is split into three groups, the Display,
  Graphics and Game settings into named sections, the style's three choices take the whole width under its name, the
  controls line up on the right, and the effects' values fade while Modern effects is off. The selected row, tab and
  choice slide to the next one, a tab's content comes in from its own side, and a row lights up under the mouse.
  LB and RB (Q and E) change the tab on every page that has tabs; on About and Cheats they changed the page too.
- **The icon in the logo's style at every size**: "PC PORT" in large white letters on the badge, without the plate
  around them, and the small icon of the taskbar is the same badge and "MC3", no longer red letters over a bar. The
  installer's pictures are new too: mc3port's San Diego street under the same letters.
- **Smaller touches in the launcher**: a "Your PC" card on the Play page (graphics card and screen, with Edit to
  the automatic setup); the Cheats page lists mc3port's cheats outside the game too, with where to use them;
  sliders show how far along they are; the mods folder's line fits beside its button; a garbled Spanish word fixed.

- **Compiled shaders come with mc3port again** (the `shader_cache` folder next to `mc3.exe`, 1.7 MB): the first drive
  through a city no longer compiles them while you play. In a test drive from a clean install, the city's first
  seconds compiled 105 shaders and about 5,500 draws waited for them or were left out for a frame; with the shipped
  ones, none. A shader not among them is still compiled in the background and kept in your own `shader_cache`.
- **A little less work for each thing the game draws**: its vertices go from the game's memory straight into the
  queue for the thread that draws (one copy instead of two), and its matrices, lights and vertex-program values are
  copied only when they changed. Measured on a laptop (i7-1360P) driving through the city at 120 fps: 3 to 5% less
  time on the GPU thread for each draw, a few tenths of a millisecond a frame at most. On a PC that drops frames in the
  city at 120 fps, 60 fps is still the setting that holds.
- **The drawing thread no longer keeps a processor core busy while it waits for work** (xport 0.2.34): it spun for a
  while each time it ran out of draws, which in the city was a good part of its time. It now sleeps sooner and is woken
  in batches, when it has a processor core of its own (from three cores up). Measured alternating both in one drive
  on a laptop (i7-1360P): a quarter to a third fewer processor cycles on that thread, and the graphics thread waits
  about as long as before when it needs the frame finished. With two cores and four threads it shares a core with the
  graphics thread and waits as before: asleep there it fell behind and more frames were late.
- **The window remembers where it was and how big**, and whether it was maximized: at the next start it opens there
  (settings `window_left`, `window_top`, `window_width`, `window_height`, `window_maximized`). If that place is on a
  monitor no longer connected, it opens centred as before; if it is larger than the monitor's usable area, it is
  made to fit. If a monitor is unplugged or its resolution lowered while playing, the window comes back into view.
- **Full screen without a border, better kept**: F11 and Alt+Enter now remember the mode for the next start (they did
  not; only the launcher did). Started in full screen, the framed window no longer shows for an instant first. In
  full screen the mouse pointer hides after two seconds without moving and comes back with the mouse. If the
  resolution or the monitors change while in full screen, the window covers its monitor again. Back to the window, it
  returns as it was, also if it had been minimized.
- **Updating from the launcher without the browser**: in a copy installed with the setup, Update downloads the new
  installer, keeps it only if its SHA-256 is the release's and it is signed by the same publisher as the running
  program, and starts it when you press Install. If that cannot be done, your browser downloads it as before. The
  portable and Linux packages are updated as before. It shows from the update after this one.
- **The nitrous gauge of mc3port's HUD is cut into the car's bottles**, as many as it holds, so what is left is seen
  at a look. It sits on the speedometer's inner side as the special ability's bar on the radar's, at the same height,
  its N2O mark at the top end as the SP.
- **The log records each press of the D-pad's left and right in the city and races** (they change the song), and each
  song the game picks at random with what its music player read just before, to look into songs that change by
  themselves (issue 43).
- **The map, the pause menu, the garage and the loading screens keep their shape in 16:9** (issue 36): their letters
  and icons are as wide as in 4:3, no longer a third wider, nor are the replay's controls or the "To Skip" hint in the camera before a race (issue 34). The pause and replay menus,
  their confirmation boxes and a tournament's standings keep to the right side, a little narrower. With `hud_aspect = 0`
  they stay as before. In 16:9 the garage is laid over the whole screen as the game lays it in 4:3: its frame reaches
  both sides (it left a black band on the left and ran off the right), what is on the left stays on the left, the money
  and the buttons on the right, the titles in the middle. On wider screens it is shown whole as on a 16:9 screen in
  the middle, the scene behind it over the whole screen; its frame runs off the right of that as the game lays it, and
  the black panel and grey squares left of it are widened to the screen's left side.
- **The films fill the picture's width in 16:9**: the game draws its films (cutscenes, tutorials and rewards, all 4:3
  pictures) 640 pixels wide on a frame of 720, which left a black bar down each side. They are now enlarged, the shape
  the game gives them kept, until they reach the sides; a little of their top and bottom is cut. The black bands of the
  few films that have their own (the intro's, the last tournament's) stay. On a screen wider than 16:9 the films stay
  16:9, with bars at the sides of the screen as before. `film_fill = 0` in `mc3port.ini` brings back the bars.
  The tutorials' subtitles, written by the game over the red band of the film's own picture, move with the enlarged
  film: they had stayed in place, in the band's upper part. Seen in the navigation system's tutorial, against the
  same film with `film_fill = 0`.
- **The game's legal screen again, with the port's credit** (issue 40): its scrolling notices, its squares and the fade
  to black, as on the Xbox. mc3port draws it again from the pieces on your disc (its letters, its squares, its
  pictures), with one more paragraph at the end of the scroll, "Unofficial PC port by SickSartori." in the game's
  language. The game's own, without it, is a choice in the launcher (Legal screen) or `legal_screen = 0`, and is what
  shows with the USA disc or a mod's legal screen. The still one of 0.4.3 is gone.
- **The logo on the legal and title screens** is always mc3port's, with PC Port under: the choice of 0.4.2 and 0.4.3
  (the launcher's Logo, `port_logo`) is gone, and a `port_logo = 0` left in the settings file is not read. A logo of
  your own in `textures_replace` still wins. mc3port's is redrawn too: "PC Port" is now a
  small tag under "REMIX", in the same style.
- **The game's HUD keeps its shape in 16:9** (with `hud_aspect`, on by default): the times, the
  lap and the place, the arrow and the side arcs are no longer stretched, each goes towards its side as the radar
  and the dials already did, as far from the screen's edges, for the same height of picture, as in 4:3. The
  nitrous arc now ends beside the rev counter instead of behind it, the two side arcs are as far from their sides,
  and the "To Skip" prompt before a race goes to its corner too. Wider than 16:9 the HUD stays where the narrowing
  puts it. Lines across the middle of the screen keep the game's place, and so does a race's prompt floating over its car.
- **The port's line on the legal screen stands out**: drawn white among the game's grey notices, and the scroll slows
  down at the end so the line stays up, above the dark at the foot, until the fade (in English it went by in half a
  second).
- **The menus on the city's buildings come a little nearer on a wide screen**: their camera's angle is 87% of the
  game's, so the main menu, Arcade and the others fill more of the width, with less empty city beside them. The
  city, races, the garage and 4:3 keep their view.
- **The pause menu is a little larger on a wide screen**: the panel on the right (pause, options, confirmations) is
  15% larger, across and down alike, its right side kept.

### Improved

- **Enlarging the pictures (setting `sharp_2d`) takes about a third of the time.** In the city a picture the game
  redraws every few seconds (probably a car's stickers: 256x256, a size that is enlarged four times; not checked) kept
  the enlarging thread busy almost all the time. The work is now two to three times faster in a test of its own
  (128x128: 105 to 36 ms, 256x256: 373 to 136 ms), and the thread's busy time in the city fell from hundreds of
  milliseconds a second to about a hundred. The enlarged pictures are the same but for one level of 255 in some
  values, where a calculation fell exactly between two. The picture is still enlarged again each time it changes.
- **The graphics thread no longer reads the clock and does an atomic exchange for every draw** (a check for the debug
  window that is nearly always off): it was about 3% of its samples before.
- **The shader constants are queued for the drawing thread only when the game changed them** (xport 0.2.25): each draw
  copied 2.4 to 3.6 KB of them, almost always the same as the draw before.

### Fixed

- **Some cars' vinyls stayed coarse in the city even with Sharp pictures on**: mc3port draws a vinyl from the garage's
  larger picture only when the colours it works out for it match what the game shows, and for some vinyls (seen with
  a white one on a Scion tC) the opacity it worked out was wrong, so it kept the game's coarse picture. It now tries
  again with opaque colours, which a vinyl's always are. Seen on the tC in the city, now sharp; the other cars were
  not checked, and vinyls that exist only in the city's size stay as the game draws them.

- **No sound device no longer freezes the game**: with no speakers or headphones plugged in (or all disabled),
  the game froze when a race or the career started, waiting for sounds that never played. The sounds now move on in
  time, silently. Seen in a scripted Arcade race with the device check forced off: before, frozen at the race's start;
  after, it ran on at 50-60 fps.
- **The music no longer changes when someone speaks** (issue 43): after a few songs were changed with the D-pad or
  stopped, every pedestrian's or rival's line cut the song and the radio jumped to another. A stopped song kept the
  last pieces XACT sent it, so XACT never got that song's voice back; with all of them gone, a voice line took the
  music's. Those pieces now go back to XACT as played at the next audio update. Seen in a scripted drive: before, the
  three lines after twelve song changes each skipped the song; now none of sixteen did, at the same frame rate.
- **One game at a time**: starting mc3port again while it was already running (a second click on the shortcut,
  a script run twice) opened a second game on the same settings, saves and log, and the two halved each other's
  frame rate. The second start now says that mc3port is already running and closes. A copy in another folder still
  starts; restarting from the in-game menu is not affected.
- **The rewards screen frames the whole reward**: after a race, the panels of a key, a club or an item ended under
  the picture, with the text and the OK button on the bare scene, while the money panel was framed down to its button.
  The game hands each reward its layout for 5 frames, and the reward sets its height from its text only from its
  fourth frame: at the port's 60 fps the 5 frames ran out first (they lasted twice as long at the Xbox's 30). It now
  hands it for 10 frames, the same time as on the Xbox. Seen with a key and a club challenge.
- **Hitches of a tenth of a second while driving**: a stream the game reads as you drive is filled a block ahead by its
  own thread; when the game caught up with it, it waited 100 ms before looking again, and the picture stopped for that
  long (twice: 200 ms). It now looks again after 1 ms. Found with a log of where the game's threads were during such a
  hitch; not yet checked over a long session.
- **No pause at start when the window opens behind others** (issue 49): with `pause_in_background = 1`, a window
  that opened without focus (Wine under XWayland) was told so at once and paused the game before it was ever shown.
  The game now pauses in the background only after its window has been in front once. On Windows a window going to
  the background pauses as before; not tried under Wine.

- **The camera shake no longer jitters several times too fast above 30 fps** (issue 41): with the game's camera shake
  on, driving near top speed (from 75% of the car's) shakes the camera, part of it with a random offset that the game
  drew anew every frame: 30 times a second in a race on the Xbox, 120 at 120 fps. It now changes once every Xbox
  frame of time, at any frame rate; the steady part of the shake already followed time. Tried with the shake forced on
  at 120 fps (30 changes a second, as on the Xbox); not compared by eye with the Xbox, and not tried in the player's
  own setup.

- **The launcher's problem report opens GitHub's form again** (discussion 44): it filled in the system from the log,
  where Windows' own version texts ("Microsoft® Windows®") are not written as UTF-8, and GitHub answered that address
  with HTTP ERROR 400 on every Windows PC. They are made UTF-8 first.

- **Black car paint, films and menu text on Linux (Wine, Proton)** (issue 49): Wine's own shader compiler makes some of
  the shaders mc3port writes for the game wrong. The packages now hold Microsoft's compiler, from the Windows SDK, as
  `d3dcompiler_47_microsoft.dll`; mc3port uses it only under Wine (the log says which compiler it uses) and, the first
  time, removes the shaders cached with the other one. On Windows nothing changes. Not tried under Wine yet.

- **The launcher opens about 1.7 seconds sooner on laptops with a dedicated graphics card asleep**: for the log,
  mc3port asked Windows how much of the card's memory programs may use, and that question woke the card first (1.7 s
  on an RTX A500). It is now asked aside and written to the log when the answer comes.

- **Garbled or missing drawing after a load, and the log's "unknown push buffer command"**: when Direct3D waited for
  the GPU to free room in its command buffer, the wait could end on a wake-up meant for an earlier wait, before the
  GPU had read the commands there, and the game wrote new ones over them. The wait now also waits for its own
  marker. In a test leaving the garage for the city, 5 runs in 12 showed the error before, none in 7 after.

- **The installer now installs mc3port's logo** (the folder `textures_port`): from 0.4.2 it was only in the zip, so
  an installed mc3port showed the game's own logo whatever the Logo setting said.

- **The launcher's logo at the first start**: before a disc was chosen only the game's name was written; mc3port's
  logo, which comes with the port, is now shown there too.

- **The garage in 16:9, laid where the game draws it**: its menus were narrowed from the pieces seen on screen, so
  the first frames in the garage, a text coming in, an icon sliding or the help panel opening showed pieces out of
  place for a frame. The narrowing is now done in the game's own menu player, from the menu's objects themselves
  before they are drawn: each group (a title, a list, an icon with its label) keeps its size and place as in 4:3
  from the first frame, the frame and the panels still reach both sides. Seen in scripted garage runs in 16:9 (entry,
  vehicle options, help, the exit dialog, customize vehicle); 16:10, the song change and leaving the garage not yet
  looked at frame by frame.

- **The garage's stats and confirmations lined up in 16:9**: the titles of the acceleration, top speed and handling
  bars (one clip) were narrowed towards the first while each bar kept its place, so "Handling" came over the top
  speed bar; in a confirmation the highlight moved right of its arrow and its text. What lies within half the
  screen's width is now narrowed as one. Seen in a scripted garage run in 16:9 (Buy Vehicles, the exit question);
  the buy question itself not, the save used owns every car.

- **The garage's left side in 16:9 covered again**: the black panel between the screen's left side and the garage's
  frame was narrowed towards its far end, off the screen, so a column of the scene showed there down to the lower
  corner. It is now laid as the game lays it. Seen in a scripted garage run in 16:9 (vehicle options, vehicle
  changes, help).

- **The garage's grey squares flashing on a wide screen**: the game now and then draws a frame without them, and on
  the next one they were taken for letters and narrowed, for a frame. They are now told by the frame before too.

- **From the loading screen to the garage, no more jumps**: the loading screen's picture narrowed for its last
  second (the garage's screens load while it is still up and it was taken for the garage), and on screens wider
  than 16:9 the garage's first frame was laid as the loading screen before it. Both are now told by the frame being
  drawn. Seen in dumps of scripted runs at 16:9 and 21:9.

- **The iris out of a menu keeps the screen's shape** (screens wider than 16:9): on the way to a loading screen the
  game stops drawing the city and closes an iris over the last picture; that picture was squeezed into a 16:9 box in
  the middle for those frames. It now stays as wide as the screen until the iris has closed to black, and the
  loading screen after it opens at 16:9 as before. Seen in dumps of a scripted run at 21:9.

- **The pause menu no longer jumps** (seen on screens wider than 16:9): now and then, for a frame,
  its panel was drawn further left and wider, as the game lays it. A menu's frames were told apart by the frames
  shown, but the game starts the next frame before the last one is shown, so a frame could hold only part of the
  menu. They are now told apart by the buffer each is drawn into. Seen in dumps of a scripted run at 21:9: a jump every
  4 to 8 frames before, none in about 1000 frames after.

- **Smoke at 60 and 120 fps**: the game's smoke faded and changed its pictures by whole steps a frame, written for the
  Xbox's frame rate. At 120 fps (and at times at 60) the fading step rounded to nothing, so the smoke of the tyres,
  the burnouts and the surfaces could stay solid and vanish at once at the end of its life (read in the game's code),
  and its pictures turned two or four times too fast. One kind of tyre smoke was also emitted once a frame, twice or
  four times as much as on the Xbox. These now follow the game's time: measured in the log, the smoke systems take the
  same number of steps a second at 30, 60 and 120 fps. Not yet looked at on screen next to the Xbox; that tyre smoke
  was not seen in the runs, only its switch. `MC3_TRACE_SMOKE=1` logs the counts every 10 seconds.

- **A stray word in the GPU's commands no longer stops the game** (issue 47, "GPU generated an error", a stop at
  0041B77A; reported on Linux with Wine or Proton, and seen once in 18 starts on Windows): the game's Direct3D stops
  with that error when a software method of a kind it has no code for reaches it, which it never sends itself, so the
  port's reading of the commands was probably out of step. Such a method is now skipped, and `mc3port.log` says where
  the GPU was reading and the words around it. This is a safeguard, not a fix: the cause of the stream going out of
  step is not found yet (not reproduced in 40 test starts, nor with a slowed-down drawing thread), so if the game
  still misbehaves after one of those log lines, send the log. The same words are now written when the commands are
  read out of step in another way (a call inside a call, a command the GPU does not know, a jump outside the memory):
  once in a test drive at 21:9 that made the game freeze, with lines like these in the log since November.
- **On screens wider than 16:9 the menus, the race's texts and the loading screens keep the shape they have in
  16:9** (21:9 setting): their letters and icons were as much wider as the screen. The map and the garage are laid
  as in 16:9 in the middle of the picture, the pause and options menus stay at the right side, the race's prompts,
  time and place come in towards the middle, and the loading and legal screens, shown 16:9 with bars at the sides,
  are narrowed as there. The radar and the dials stay at the sides. With `hud_aspect = 0` all stay as before; in
  16:9 the legal screen with the port's credit now keeps the game's width then, as the game's own does.
- **The map opens with its texts and buttons whole** in 16:9 (issue 36 again). With the game's own dials, the words
  low on the right and the OK button stayed narrowed for 30 frames (a second at 30 fps). With any HUD, those on the
  left were split for more frames the higher the frame rate. Both now end a frame or two after the map opens.
  The same happened as a tournament's standings opened: a few digits showed aside for a moment (issue 45).
- **Crashes no longer make the music jump and the volume pump**: in a pile-up dozens of effect voices add up to four
  to six times full scale, and the one limiter on the whole mix took the music down with them, by up to 14 dB,
  bringing it back over a fifth of a second. The effects now have a limiter of their own, and the songs, the voices'
  lines and the videos' sound do not go through it: in a scripted race the music goes down by 2 dB at most, briefly.
  A crash's loudest peaks are a little softer than before, to leave it room.
- **The nitrous no longer shows full after a pause**: the gauge of mc3port's HUD took what was left when the game
  came back for a full one.
- **mc3port's HUD goes away with the game's** when the pause menu or another screen opens, not half a second (a
  second at 30 fps) later.
- **A sound bank that failed to load no longer ends the game** (a crash seen in the garage, at 00407027): the game
  unloaded it as if it had loaded. Its sounds are missing until it loads again. Why loading fails is not known yet:
  the log now says when it does, with XACT's voice counts.
- **The game no longer quits at start when its hard disk file cannot be opened** (issue 42): when another program
  holds `Partition0.raw` (cloud sync of the Documents folder, an antivirus) or it is read-only, mc3port waits a moment
  and then uses an empty one for that session. The log says which Windows error it was.
- **No halo round what the headlights light** (issue 32): since 0.4.3 the headlights' light spilled past lit pedestrians,
  lamp posts and railings as a soft white halo. It is now enlarged from the game's own size as on the Xbox, with
  almost no blur: smooth on the road above 1x, and kept on what it lights.
- **No more pale lines down the right edge of the screen at speed** (issue 32): the game keeps its glow in a half-size
  copy of the picture, 384 pixels across of which it uses 360. Since 0.4.3 mc3port's blur of that copy also took in
  the unused strip on its right, where light gathered from frame to frame, and brought it into the picture's right
  edge, which the speed blur then streaked into white vertical lines. The blurs now stop at the picture the game uses
  and fill the strip with its edge. Seen in a drive at 180-220 km/h with the motion blur on, the old and the new blur
  taking turns every 10 seconds: the lines with the old one, none with the new.
- **The song's title in the game's own lettering again** (issue 34): with the game's HUD the game writes the title and
  artist itself, as on the Xbox and with its proportions, as in the replays, a little smaller (0.9). A long line no
  longer runs over the radar or the speedometer, nor leaves letters behind there: it is then made a little smaller,
  alike across and down. mc3port's own title is now only with mc3port's HUD.
- **The nitrous and ability meters as on the Xbox with the game's HUD** (issue 40): their size is the game's again.
  They sit a little higher than there, clear of the gear's dial and the radar's ring.
- **A press of Start or Back no longer lost now and then** (issue 35): 0.4.3 covered quick taps, but a press a little
  longer than the moment mc3port waits to tell it from Back+Start reached the game for a few milliseconds only, and
  one let go while the game was busy could be over before it looked. The press now waits for the game to read
  it, for up to a second.
- **The keyboard works with a controller connected** (issue 48): it was controller 1 only while no controller was
  there, so a pad left plugged in, a wheel or a virtual pad from Steam Input made the keyboard do nothing. Keys and
  controller 1 now work together.

## 0.4.3 (2026-12-02)

### Added

- **Ready for Recomp Achievements**: started from RecompLauncher, mc3port lets its achievements watch the game, so
  they unlock as you play once the game has a list there. Outside RecompLauncher nothing changes. The money button
  in the in-game menu makes the unlocks that follow Casual, not Ranked.

### Improved

- **The song's title redrawn**: on a song change the title and the artist are drawn by mc3port, sharp at any
  resolution, in place of the game's letters, with every HUD. With mc3port's HUD it is in its style, in a dark band
  low between the radar and the dials; with the game's HUD and the HD one it is written as the game's own (two gold
  lines in small capitals, in the same place), with a soft dark halo for contrast.
- **The side arcs end above the radar and the dials with the game's HUD too**, as they already did with the HD one,
  instead of running under them; the nitrous's fill now shrinks with its arc.
- **Smooth headlights at any internal resolution** (issue 31): the light on the road around the car showed as rings
  with hard edges above 1x. The game adds that light in steps, which only the Xbox's small picture blurred; mc3port
  now blurs them itself.
- **No grid over the glow of lamps, signs and headlights above 1x** (issue 32): the game blurs its glow with samples
  one of its own pixels apart, which left a comb of fine lines at a higher internal resolution; mc3port blurs it once
  more at the game's size before it is added to the picture.
- **The car in the garage turns by dragging the mouse**: hold the left button and drag. On a keyboard it turned with
  J and L only, far from the other keys; those and a controller's right stick work as before.
- **mc3port's own logo**, the game's with "PC Port" under it, in the launcher and on the game's legal and title
  screens. It is a picture in the new folder `textures_port`; a logo of your own in `textures_replace` still wins.
- **Sharp vinyls on the road**: a car's vinyl was sharp in the garage and coarse in the city and the races, where
  the game uses a picture a quarter the size. With Sharp pictures on, mc3port now draws it from the garage's picture
  there too, in the colours you chose; scratches stay as the game draws them.
- **The legal screen drawn by mc3port**: the logo, the game's own notices (read from your disc, in the game's
  language) and mc3port's, laid out to fit any window, over red tiles like the game's. It lasts as long as the game's
  screen did. After the demo film the game's text ran over the logo: that is gone. With "skip the films" on, the
  intro film no longer starts at all: half a second of it was seen and heard before.
- **A new icon**, "MC3" over "PC Port" in the style of mc3port's logo, for the program, its window, the installer and
  the Linux menu.
- **Shorter credits in the launcher**: the translation, Dear ImGui, SDL and the music. The fonts' licences stay in
  `docs\licenses` and in THIRD_PARTY.md.
- **LB and RB instead of White and Black**: the game showed the original Xbox's round White and Black buttons (Change
  colour in the dealership, its hints), which are LB and RB on today's controllers; with the HUD mc3port or HD they
  are drawn as LB and RB bumpers. The controls page (Options) shows the triggers as LT and RT instead of the game's
  "sx" and "dx" in Italian and "G" and "D" in French. The game's own HUD keeps the original pictures. The small
  symbol in the game's prompts ("Press LB to start" at a race) is a bumper too, with every HUD.
- **Less processor time for the same frames**: while waiting for the drawing to catch up, the game kept one core
  busy checking over and over (half of its core's time at 60 fps); it now sleeps until the drawing gets there. In a
  drive through the city at 60 fps the game's core is busy a quarter to a third of the time instead of over half, and
  mc3port as a whole uses about a tenth less processor time, with the same frame rate.
- **A tidier settings page in RecompLauncher**: the settings under Display, Graphics, Game and Audio headings; volume,
  loading music volume and field of view on sliders; speed units only with mc3port's HUD and the loading music's
  volume only with the music on; buttons to open the saves and logs folders and to clear the shader cache. The game's
  page also says it needs Windows 10 and Direct3D 11.

### Fixed

- **No more hitch when the song changes** (issue 29): the frame rate dropped for a moment at every song change.
  When the old song stopped, mc3port handed each piece of music the game gave it straight back, so the game took it
  as free and decoded the next: forty to sixty pieces in a row before it let the song go. The stopped music now keeps
  them until then.
- **The song's title is no longer stretched in the camera before a race** (issue 34), nor are its brackets pushed
  away from the words ("(feat. ...)"): the title is now drawn by mc3port (see above).
- **A quick tap of Start or Back is no longer lost now and then** (issue 35): the tap that mc3port holds back for a
  moment, to tell it from Back+Start, reached the game for one reading of the controller only.
- **The map's texts are whole as it opens** (issue 36): for a second the words low on the left were split, their
  first letters pulled aside as if they were pieces of the radar.
- **Replays at 60 and 120 fps** (issue 30) no longer stop after a second or two. The game replays a race by playing
  it again from the same inputs and ends the replay at the first difference from the race; at 60 and 120 fps the
  race's start and its frame steps followed the loading screen and the frames shown, which the replay did not repeat.
  The start of a race now runs at the frame rate's step, and the steps after it are recorded with the replay.
- **mc3port's HUD chosen while playing** now shows its own radar at once; it needed a restart (the game's radar
  stayed).
- **The HUD in split screen**: in 16:9 the upper player's radar was oval and further right than the lower one's, as
  keeping the HUD round reached only the lower one; both are now round and in the same place. With
  mc3port's HUD each radar has its N, and the gear is shown in mc3port's disc instead of the game's being left behind
  the dial. With the game's HUD the gear's digit no longer sits outside its disc.
- **Ambient occlusion** (issue 33) no longer leaves grey copies of pedestrians and dark streaks beside lamp posts
  and benches, nor lines on shutters and at people's feet: an object in front of a wall is no longer taken for a
  corner, and the shading is smoothed. It is a little lighter overall.
- **The log's line about the session before** no longer says "froze" after a session that ended normally: it read
  that session's own line about the one before it.

### Changed

- **The Linux package is now `mc3port-<version>-linux-wine.tar.gz`** (issue 38): it was named `-linux`, yet it holds
  the Windows build with a script that sets it up under Wine, not a native Linux build. The README says so.
- **Car liveries** are enlarged four times with "Sharp 2D" (twice before): their stripes have smaller steps close up.
- **Short hitches at the same places of every race** (issue 29) are not gone in 0.4.2 for everyone: the music's
  reads no longer wait for other reads, yet some still take 80 to 200 ms. A slow read now says in the log how long
  the read itself took, precisely, which thread made it, at what priority, and how much of that time the thread ran.
- **The log says where a late frame's time went**: for each frame shown late, how long the emulated graphics chip
  waited for the game's commands, for the screen and for the drawing, and how long it decoded; and the same on
  average every 600 frames on time. A drop in the frame rate then shows whether the game, the decoding or the drawing
  fell behind.

## 0.4.2 (2026-11-28)

### New

- **Mods inside the game's archives**: a file in the folder `mods` with the path it has inside `assets_x.dat` to
  `assets_x.dat_5` (the game's tuning, texts, cars, cities) is read instead of the archive's, as the disc's files
  already were: `mods\tune\vehicle\vehicle.lst`, `mods\resources\vehicle\vp_350z_04\vp_350z_04.xbck`. A file the
  archives do not have is added, into the archive with the deepest of its folders: a new car's files beside the
  others, with the whole `vehicle.lst` and its block added at the end; `mc3port.log` names each one.
- **Mods folder** in the launcher's About page: opens the folder, made empty the first time.

### Changed

- **mc3port's HUD, new layout**: the speedometer mirrors the radar (same size, same height, on the other side);
  nitrous and slipstream have sectors of their own on its ring, marked N2O and >>; the damage is a small dashed bar
  between them with every piece shown, lit or not, and a percentage. The radar has a ring of its own in the dials'
  style (folder `hud_mc3port`), its icons whole on the edge, the N small and partly clear. The special ability has a
  bar beside the radar that fills as you drive, as the game's does, with the charges you have stored along it and
  SP lit when one is ready.
- **A log that tells more**: every line has the time since the start, the first lines say how the session before
  ended (a crash, a freeze, closed normally), and every 5 minutes one line sums up the frame rate and the hitches.
- **Português (Brasil) is now refresh's translation** (version 3, made for the PS2 game and carried to the Xbox's
  files, with his permission), in place of the one before: every menu, tutorial and loading screen, the letters
  Ã, Õ, Â and Ê drawn into the fonts, and the navigation system's title. The strings the Xbox words differently
  (its buttons, saves and Xbox Live) are in Portuguese too. Choosing it again makes the new files from your disc.

### Fixed

- **Much lighter on the processor**: waiting for the graphics card, the game's core now sleeps instead of checking
  over and over. In a drive at 60 fps it is busy about 40% of the time, from about 70% in 0.4.1: room that slower
  processors, laptops and handhelds need to hold 60 fps without stutters.
- **The game's HUD, the special ability's bar**: in 16:9 its green fill was drawn beside the curve, not on it.
- **Smoother where the city is busy**: the drawing thread no longer checks the game's memory for changed textures
  itself (another thread does, as often): about 80 ms of its work a second less while driving.
- **Settings that apply at once**: the texture filter and the HUD (mc3port's or the game's) change while you play;
  only the HD HUD still needs a restart.
- **No more short hitches at the same places of every race** (issue 29): the music's reads from the disc image no
  longer wait for the city's; each part of the game reads the image on its own. A read that still holds the game up
  says in the log how much of its time it waited for another.
- **The game no longer freezes switching cars in the garage** (or opening the pause menu): the game's graphics code
  could go to sleep waiting for a signal that, with the drawing on its own thread, had already gone by.
- **No more flicker at 21:9**: at high frame rates some frames of a race were taken for a loading screen and shown
  at 16:9 for an instant (the game draws the next frame while the last one waits to be shown).

## 0.4.1 (2026-11-26)

### New

- **Português (Brasil)** as the game's language (settings, Game; also RecompLauncher): João13 e cia's translation
  of the Xbox game, with their credits in the About page and in `translations/README.md` (CC BY-NC 4.0), added at
  the suggestion of NAKADANI's video. The first time it is chosen, mc3port makes the translated files from your disc
  (about 1.1 GB in `translations\pt-br` in the data folder, some seconds); the European and the USA discs both work.
  The redrawn HUD has its start word too.
- **Controller rumble** in the settings (Game), also in the in-game menu: how strongly the controllers rumble, from 0
  (off) to 100% of what the game asks, the default. It changes at the game's next rumble.
- **Gamma and brightness** in the settings (Effects), also in the in-game menu, for a screen that shows the game too
  dark or too light: they change the 3D scene only, at once, with the modern effects on or off; the HUD, the menus and
  the films stay as they are. No style changes them.

- **A third HUD, HD: the game's own redrawn**: in the settings (Game) the HUD is now the game's, HD or
  mc3port's. HD is the game's HUD with its pictures drawn again sharp, in the folder `hud_redrawn` beside mc3port:
  the dials of the Jetta and the McLaren, the radar, the arrows, the digits, the countdown, the side arcs and the
  start's word in each language. The other dials and the fonts stay the game's for now.
  Its side arcs (the special ability's over the radar, the slipstream's and the nitrous's beside the dials) are
  smaller, so they end above the radar and the dials instead of running under them.

### Improved

- **Report the crash stands out**: after a crash, the button over the bar has an amber border and a ring that
  widens and fades every second and a half, so the report is not missed.
- **A setup step on RecompLauncher**: after your disc image is checked, the launcher makes sure Direct3D 11 starts
  on this PC (a few seconds, no window), so a graphics card or a Wine without it is named at setup instead of
  with a black window at the first start. The game's page also lists the disc image the newer way (named inputs),
  which RecompLauncher 1.0 will need.
- **mc3port's HUD, the radar**: its ring is drawn again in the dials' style, a dark band with a line in the HUD's
  colour, and the N in a disc like the gear's, turning with the map as the game's tab does. The map and its icons
  stay the game's.
- **More settings on RecompLauncher's page**: 120 frames per second, 21:9, the field of view, the texture filter,
  sharp textures, the modern effects and the frame counter, which the launcher and the in-game menu already had.
- **Replacement pictures with the game's colours**: a PNG with a palette in `textures_replace`, for a picture of the
  game that has one (the speedometer, the rev counter), is coloured from the game's palette. A redrawn dial keeps the
  HUD colour chosen in the garage.

### Fixed

- **The window mode in the settings after F11 or Alt+Enter**: the row showed the mode in `mc3port.ini`, not the
  window's own, so after F11 the in-game menu could say "Window" in full screen. It now shows the window as it is.
  The settings also say that full screen has no border, which it always had: Alt+Tab is instant.
- **mc3port's HUD, the special ability**: the arc over the radar that charges Zone, Agro or Roar is now drawn by the
  new HUD too, sharp at any resolution and in the HUD's colour; it stayed the game's thin one. The arc beside the
  speedometer that was described as the special ability is the slipstream turbo (it fills behind an opponent and is
  used with the nitrous button): it is named so now. The marks of the charges you have stored stay the game's.
- **mc3port's HUD, the damage meter**: the red pieces that light one by one around the speedometer as the car takes
  heavy hits were left out, taken for a rev limiter light. The new HUD draws them again, at the lower left of its
  speedometer.

## 0.4.0 (2026-11-25)

### New

- **21:9** (issue 18): a third aspect ratio next to 4:3 and 16:9 in the launcher's and the in-game menu's settings. On a
  screen wider than 16:9 (21:9, 32:9) the game takes your screen's shape and sees more to the sides, as it does in 16:9
  compared with 4:3; the radar and the dials stay round. Films and loading screens are made for 16:9 and keep bars
  at the sides. The game's own texts and prompts come out a little wider than they should.
- **Field of view**, in the same settings: how wide the camera sees, from 75% to 130% of the game's own. It changes at
  once, also from the in-game menu.

- **120 frames per second**: a third choice next to 30 and 60 in the launcher's and the in-game menu's settings. The
  game runs at the same speed, with twice the frames of 60. It needs a fast processor (one of its cores does the
  work twice as often) and a screen of 120 Hz or more to show them; where the PC cannot keep up, the game stays smooth
  at the frames it reaches.
- **Sharp textures** (off by default, in the same settings): the textures of roads, buildings and cars enlarged two
  times with their edges kept, as Sharp pictures does for the HUD. It shows from close: signs and markings lose their
  steps. Nothing is added that the game does not have, and from afar the picture is the game's own. The textures
  sharpen a few seconds after a place loads, and take more graphics memory.
- **PS2 loading-screen music** (#24, by Nekoniria), optional: the PS2 version's loading music on the loading screens,
  from WAV files you supply (none come with mc3port), best with a longer loading-screen duration. The launcher's Music
  page has a PS2 Loading Music tab: import a folder with `1.wav` to `18.wav`, or the PS2 disc's own `1.raw` to `18.raw`
  (#25, converted to WAV as they are imported), the volume, the fade-out, the order (in
  order, random, or weighted by each track's own weight) and a preview. The files go in `loading_music` in the game's
  data folder; `docs/loading_music/README.md` in the package says how. RecompLauncher's page turns it on and off and
  sets its volume.

### Improved

- **More natural light and colour from the modern effects**: the glow, contrast, saturation and vignette now apply to
  the 3D scene before the HUD is drawn, so the HUD keeps its own colours. Contrast follows a curve that keeps
  detail in the darkest and brightest parts (before, night scenes lost their dark detail and lights burnt
  out), and the glow around lights is softer and wider.
- **The launcher's buttons**: Report a problem and Support the project sit above the bottom bar, on every page and in
  the in-game menu, and a speaker at the left of the bar turns the launcher's music off and on (`launcher_mute` in
  `mc3port.ini`; the game's volume stays in the settings). The hints' keys are drawn as keyboard keys. Support goes to
  Ko-fi only.
- **First start**: after the disc and the style the launcher opens its menu, with every page, instead of starting the
  game. The style is chosen from three cards that say what each one turns on.
- **Drawing on two threads**: one reads the game's drawing commands, the other makes the picture with Direct3D; before,
  one thread did both and was the limit of the frame rate. On the PC it was measured on, with the two ways taking
  turns in the same race: 50 frames a second instead of 37 in two-player split screen, 68 instead of 54 with one
  player at 120 fps. It needs four processor threads or more; `render_thread = 0` in `mc3port.ini` goes back to one
  thread, should the picture or the game misbehave. The two threads each have processor cores of their own: with
  Windows choosing, a test had some 10-second stretches in the city at 85 frames a second where they held 120.
- **A little faster again where the PC works hardest**: for each draw the textures and the vertex state are found
  without being looked up again, a few percent less work on the thread that limits the frame rate.
- **Replacement pictures for any texture**, not only the HUD's: `MC3_DUMP_TEXTURE=all` saves every texture the
  game draws with as a PNG in a folder `textures_dump` next to `mc3port.ini`. Redrawn or enlarged with a tool of
  your own and put in `textures_replace` under the same name, at any size, they are drawn instead of the game's:
  the way to textures with more detail than the game has (most of its own are 128 x 128 pixels).
- **The launcher's new layout**, in the in-game menu too: each page sits in a column from the top of the window to the
  bottom bar, with Play at its foot. A page longer than the window scrolls (the mouse wheel, or the selection kept in
  sight with the keys and the controller): the Picture tab's last rows were hidden under the bottom bar on a 720p
  window. In a 4:3 or smaller window everything is larger than before (it was sized for 16:9 and shrank). A slider's
  value now sits beside its grab instead of under it, the rows of a page come in one after another, a light runs round
  Play when the game is ready and along the menu's selected item. The internal resolution is a drop-down list, like
  the game language, instead of seven narrow buttons.
- **Settings in five shorter tabs**: Picture, with ten rows, is now Display (aspect ratio, field of view, window, frames
  per second, VSync) and Graphics (internal resolution, texture filter, sharp pictures and textures, vertices on the
  graphics card), next to Effects, Game and Audio.
- **The launcher's light trails** run on three planes, the nearer ones lower, thicker and brighter, and come more
  often and faster when the music gets louder.

- **Fewer pauses the first time you reach a place**: the shaders a scene needs the first time are made on two helper
  threads instead of in the middle of a frame; a frame waits for them at most 8 ms, and what is still missing is
  drawn a frame or two later. Entering the city with no shaders made yet ran at about 42 fps instead of 32 in tests.

- **Faster where the PC works hardest**: the work that turns each frame's Xbox drawing commands into Direct3D takes about
  a quarter less time than in 0.3.9, which counts most in two-player split screen, where the city is drawn twice, and at 120
  frames per second.
- **Processors with fast and slow cores** (Intel's P and E cores): the game and its drawing work stay on the fast ones,
  each on a core of its own. They could land on a slow core, or share one, and the frame rate swung with it.
- **Full speed in the background**: Windows no longer slows mc3port down when its window is not in front or the
  battery saver is on.
- **An incomplete disc image is named in the log** (issue 22): when a file or folder of the image lies past its end (a
  download cut short), or a read from the disc fails, `mc3port.log` says so. Before, it showed only as a crash later.
- **Linux and macOS**: at start the port checks that the picture it hands from one Direct3D device to the other
  really arrives, and shows it the plain way where it does not. Not yet tried on those systems.
- **Fewer antivirus false alarms** (VirusTotal flagged the 0.3.9 package with 4 engines). Started by RecompLauncher, `mc3.exe` no longer starts the game
  process suspended and then resumes it, which is how malware hides its code in another process: the game process
  starts as usual and joins `mc3.exe`'s job at once. `mc3.exe` and `mc3runtime.dll` also carry the checksum in
  their header, which was left empty.
- **Code signed files**: `mc3.exe`, `mc3runtime.dll`, the installer and its uninstaller are signed (Windows shows the
  publisher "Open Source Developer Gabriel Sartori"), which Windows and antivirus programs trust more than
  unsigned files. The certificate is new, so SmartScreen may still ask once until it has seen enough downloads.

### Changed

- **A new launcher music**, made the same way as the one before it and under the same licence (CC BY 4.0, see
  THIRD_PARTY.md).
- **Updating from the launcher**: Update opens the new installer's link and your browser downloads it; you start it,
  as any download. The launcher no longer downloads and starts the installer itself, which antivirus programs take
  for the way malware brings in more of itself.
- **The keyboard is read from the game's window**, no longer by asking Windows for the whole keyboard's state, which
  antivirus programs also distrust. Keys pressed in other windows no longer reach the game.
- **Fewer files to choose from in a release**, with names that say what they are: `-windows-setup.exe` (the
  installer), `-windows-portable.zip` and `-linux.tar.gz`, and a "Which file?" list at the end of the release notes, right above the files. The
  installer is no longer attached a second time in a zip, and "x86" is gone from the names.

### Fixed

- **Frame timing**: a vertical blank was at times counted just after the frame that came with it, so two frames of
  the same length were timed as one short and one long, for the game's clock and in the log. Now every frame at 60
  fps counts its two blanks, and the blanks come from a more precise timer.
- **Sharp pictures on the HUD's smallest pictures**: those enlarged four times got one level too many, Direct3D
  refused them (`cannot create an enlarged texture` in the log) and they stayed as the game's. Now they are sharp
  like the others.
- **White blotches over the launcher's background**: some of the disc's pictures have cut-out shapes, whose hidden
  parts were drawn in white. They are now dark, as the rest of the background.
- **No pale box around pedestrians and lamp posts at night**: the ambient occlusion lightened the shaded wall behind
  anything standing in front of it, in a rectangle as wide as its radius. It now shades the wall right up to the figure.

## 0.3.9 (2026-11-17)

### Improved

- **RecompLauncher** marks a disc image as verified when it is a Redump copy of a supported release: `recomplauncher.json`
  lists their size and CRC32. Other images (trimmed ones, for example) play as before.

### Changed

- **The compiled shaders no longer ship with mc3port**: they are made from the game's own and are not built from this
  repository's source, which code signing needs. Your PC compiles each one the first time it is needed (a short pause,
  for example on entering a city) and keeps it in `Documents\mc3port\shader_cache`, as before 0.3.7.
- **The launcher music is under CC BY 4.0**, so every part of mc3port has an open licence.

### Fixed

- **Uninstalling removes the whole folder**: an empty `setup_choices.ini` kept it there.

## 0.3.8 (2026-11-17)

### New

- **Support the project** from the About page of the launcher and of the in-game menu: a row with the links to GitHub
  Sponsors and Ko-fi. It is never needed to play and it unlocks nothing; there are no reminders.
- **PlayStation buttons**: with a DualSense, DualShock 4 or DualShock 3 connected (or RecompLauncher's PlayStation
  pad when none is), the launcher and the in-game menu show the cross, circle, square and triangle, L1, R1, L2, R2,
  Options and Create (Share, Select) instead of the Xbox's buttons. The game's own prompts stay the Xbox's.

### Improved

- Choosing a file that is not a disc image (one of mc3port's own files, for example) now says that the game is not
  included and that your own `.iso` or `.cci` is needed, instead of only "not an Xbox disc image".
- **When Direct3D 11 does not start**, mc3port says so and what to do (the graphics driver on Windows, the 32-bit
  Vulkan libraries under Wine) instead of showing a black window.
- **Linux**: the install script checks that Direct3D 11 starts in your Wine and lists the packages to install when it
  does not. The log says which Direct3D is in use (Windows', Wine's or DXVK's) and whether Steam started the game.

### Fixed

- **The headlights light the road again** (issue #20): a soft, warm pool of light in front of the car at night, a
  little brighter than on the Xbox (up to 15% added instead of 12.5%). The game counts its headlights' light volumes
  in a small surface against a copy of the scene's depth; the port tested them against an empty depth buffer, counted
  each face as a whole step instead of a small one, and then faded the result out as if it were the light streaks.
- **RecompLauncher**: `recomplauncher.json` follows the schema again (the launcher skipped it), keeps the settings,
  saves and logs where mc3port keeps them (`Documents\mc3port` unless portable) and adds Window, V-Sync, Language and
  5K. It also comes with the installer.
- Started by RecompLauncher, mc3port uses only the disc the launcher gives: no other disc in its place and no file
  dialog, but exit code 2, so the launcher asks for it again. Quitting the launcher reopened by "Back to the launcher"
  no longer ends with code 2.
- Started by RecompLauncher, the game's restarts (the in-game menu's restart, "Back to the launcher", moving the old
  data folder, a lost graphics card) no longer look to the launcher like the game had ended: `mc3.exe` stays as the
  process it started, starts each new one itself and ends with the game's exit code. In Big Picture mode the lost
  graphics card's message is not shown (a controller could not close it), only logged.
- The display no longer turns off while playing with a controller: Windows saw no input and let it sleep.

## 0.3.7 (2026-11-11)

### New

- **Your own music on the game's radio** (#17). The launcher has a **Music** page: make playlists from your MP3,
  FLAC, WAV, WMA or M4A files, add, rename and delete songs and playlists, or import a whole folder (each subfolder
  becomes a playlist). mc3port converts the songs to the Xbox's format, as the Xbox dashboard did. In the game, choose
  a playlist in Pause > Options > Audio Options, with the Music selector at the top.
- **Back to the launcher** in the in-game menu (F1): the game closes and the launcher opens again, where the disc,
  your music and the settings that need a restart can be changed.
- **Updates from the launcher.** When a new version is out, the launcher says so at start, with what is new. An
  installed copy downloads the installer (with its progress), checks it, and starts it when you press Install;
  nothing installs by itself. A portable copy opens the release page.
- **The launcher in Portuguese and Spanish**, chosen from Windows' language like English and Italian.

### Fixed

- **Micro stutter** when frames come late for a moment, for example while new textures enter the city. The game's
  step then jumped from 1/60 to 1/30 s for a frame and back, and the picture skipped ahead. The step now changes
  only when the frame rate clearly changes.
- **Stutter the first time each effect shows.** The graphics card's shaders were compiled while playing, up to a
  second each (87 of them, 8 seconds in all, from the first start to the garage). The shaders now come with mc3port
  and are made ready at start, on a thread of their own: a first run compiles none while playing.
- **Song titles in 16:9**: the first letters no longer drift towards the radar, and a long title no longer runs under
  the dials. The scrolling text of the first screen (the legal notice) keeps its normal spacing.

### Improved

- **The installer also comes in a zip** (`mc3port-<version>-windows-x86-setup.zip`). Chrome, Edge and Opera often
  block a new installer that is not code signed; the zip gets through. Extract it and run the setup. The plain
  `-setup.exe` stays in the release for the launcher's updates.
- The installer says what mc3port sends over the internet (only the update check, to GitHub) and has a box to turn
  the update check off.
- mc3port's shared runtime is now open source, as [xport](https://github.com/SickSartori/xport) (MIT licence), so
  every line of the Windows files can be read and built from public code. This is a first step towards code signed
  releases.

## 0.3.6 (2026-11-10)

### New

- **VSync** (Settings > Picture, off by default). Since 0.3.5 frames are shown without waiting for the screen, for
  the frame rate, and the picture can tear in turns and fast camera moves. With VSync on it never tears, but a PC
  that cannot keep up may drop to 30 fps. It takes effect at the next start.

### Improved

- Textures follow the sharpness the game asks for (the texture filter's level-of-detail bias), as on the Xbox.
- mc3port now shares its game-independent runtime and its Direct3D 11 renderer with sm2port (the Spider-Man 2 port),
  so fixes to either reach both. Nothing changes in how the game plays.
- The launcher names the chosen disc's release (Europe or USA) instead of always "PAL", and the package's readme no
  longer says the USA release is unsupported.
- A refused disc image now names its region (North America, Japan, Europe and the rest of the world) in the message.
- The crash log also shows the caller's stack frame, to make crash reports easier to trace.

### Fixed

- **Textures broken and flickering with RTSS** (issue #6), and with any overlay that draws inside Present (Steam,
  Discord, MSI Afterburner). Since 0.3.4 frames are presented on a thread of their own, and the overlay drew with the
  game's own Direct3D device while the game was drawing: it swapped render targets and textures under the game's
  draws, and the road and buildings came and went. The window now has a Direct3D device of its own for presenting,
  so an overlay never touches the game's. `MC3_TEST_PRESENT_HOOK=1` acts as such an overlay, to check it without one.

- **Grainy neon glow** (issue #14). The ambient occlusion darkened the road under the car with a fine per-pixel
  pattern, which showed through the bright glow. It now uses the same directions for every pixel and comes out smooth.

## 0.3.5 (2026-11-09)

### New

- **PlayStation, Switch and other controllers** work directly, through SDL3, with the buttons in the Xbox positions:
  no more Steam Input or DS4Windows. Xbox controllers work as before.

### Improved

- **Frames are presented without waiting for the display**, where DXGI allows it (Windows 10 1607 and later). A frame
  that took a little longer than the display's refresh used to wait for the next one: on a laptop whose dedicated GPU
  draws into a display wired to the integrated one, the city sat at exactly 30 fps with the GPU half idle, and the
  frame rate dips on other PCs came from the same wait. The city now runs at 60 fps there.
- **Less work per draw**: Direct3D's state cache was emptied before almost every draw by a lookup that should not
  have touched it, so each draw re-set every render state. Lighter on the GPU thread, which was the limit on
  laptops.
- **The USA release** of the Remix is accepted, next to the European one: its code differs by one branch and every
  patch of the port applies to it. The log names the release.
- **Automatic internal resolution** stays at 1080 lines on integrated graphics (under 1 GB of its own memory), instead
  of following a 1440 or 2160 line monitor it cannot fill.
- **Laptops with two GPUs** render on the fast one. Windows hands programs the integrated GPU unless told otherwise,
  so the game ran on it, at the monitor's resolution, with the dedicated card idle. The log says which GPU draws
  (`renderer: on ...`); a choice made for mc3.exe in Windows' graphics settings still wins.

### Fixed

- **A wait for several objects with a time limit** could spin on one core for good once the limit passed with only
  some of the objects ready: the game then stopped for good. The limit now ends the wait.
- **The menu tap of Start or Back** on a controller was lost about half the time: the port's Back+Start menu
  combination replayed the tap into a read the game never looked at.
- **mc3port.ini** is written beside itself and renamed over, so a crash while a slider moves cannot leave it empty
  (disc path, keys and settings lost).
- **A damaged disc image or default.xbe** with absurd counts or sizes closes the launcher no more: they are checked
  before anything is read or allocated. A save name with a drive letter or a byte outside ASCII is refused instead
  of reaching the PC's file system or ending the game.
- **Frames stuck on a missed vertical blank**: Direct3D retires a flip only when its count of blanks is exactly the
  flip's target, and on a PC the count can skip one (the game's own poll and the port's interrupt both count the same
  blank). The flip is now retired at or past its target.
- **"Checking saved games" stuck for good at 60 fps**: the game's clocks counted from Windows' start instead of the
  game's. After about six days of uptime (three with 0.3.4's step; Windows' fast startup keeps the uptime across a
  shutdown) the menus' clock, seconds kept as a float, had grown so large that adding 1/60 s no longer changed it: it
  stood still and the screen waited for ever for its half second. At 30 fps the larger step still got through, which
  is why it only hit 60 fps, and only some PCs. The clocks now start with the game, as an Xbox's with the console.
  Reproduced on a laptop up for a week and fixed there, with the European and the USA disc (issues #4, #6, #11, #12).
- **The cars' neon underglow shows**, in the garage, the shop and the city. Its glow is drawn as quads with a colour
  but no normal while the lighting is still on from the car, and lit with no normal they came out as the scene's
  ambient, near black. As in Direct3D, vertices without a normal now keep their own colour (issue #14).
- **Black textures after a long session on integrated graphics**: the port kept every texture it had ever made, and
  for most formats a new copy each time the draws before had used another palette, so after an hour the graphics
  memory ran out and new textures failed to appear. Textures no draw has asked for in a minute are now let go.
- **The fixed time step at 60 fps** is a whole number of sixtieths, a steady 1/60 s: on a PC whose frames come a
  little unevenly (now 1 blank, now 3) it followed the average and changed every frame, between 0.0156 and 0.0229 s.
- **Crash leaving the garage, or entering the career, as the music changes**: the game's WMA music decoder blends
  its blocks in a loop of 16 samples at a time that runs at least once. Asked for fewer than 16 samples (the rest
  has code of its own), it counted down from zero and ran on through memory, reading and writing past its buffers
  until a page was missing. Reproduced with a crash dump (the loop's counter at -2231); the loop is now skipped when
  it has nothing to do, with the European and the USA disc (issues #13, #15). The page after a game buffer is also
  always there now, as on the Xbox: reservations the game places itself fill their 64 KB granule, and a read or write
  just past a buffer gets a fresh page, the log saying so.

## 0.3.4 (2026-11-08)

### Improved

- The Cheats page has two tabs: **mc3port** with its own cheats (money, with a career loaded in the menu during the
  game) and **Game codes** with the game's codes to look up, one per line and easier to read.
- The log says what the game found in the save folder, one line per listing, for reports of a game stuck on "Checking
  saved games".

### Fixed

- **Frame limiters and overlays** (RivaTuner Statistics Server, MSI Afterburner) made the menus slow and the game judder
  at 60 fps: they wait inside the call that shows a frame, which also ran the emulated graphics card. That call now has a
  thread of its own.
- **Texts above the dials in 16:9** came apart ("GARA OPZION   ALE") with mc3port's HUD: part of a line was narrowed with
  the dials, the rest was not. Lines stay whole with both HUDs.

## 0.3.3 (2026-11-08)

### Improved

- "Report a problem" fills in more of the GitHub form: how mc3port is installed next to the system and, after a crash,
  the crash itself in a few lines, so a report says where the game stopped even without the log attached.

### Fixed

- **A crash in a race when the music changes** (back to the dashboard): the 0.3.2 fix for the pedestrians also
  changed how the music ends, and the music's decoder then wrote past its buffer. The fix now applies to short sounds
  only.

## 0.3.2 (2026-11-08)

### New

- **Your own launcher backgrounds**: pictures (PNG, JPG and the other formats Windows reads) in a folder
  `launcher_backgrounds`, in the data folder, are shown instead of the disc's artwork.

### Improved

- mc3port's HUD takes the colour chosen in the garage's paint shop, the custom one too, instead of always orange.
- In the launcher, A no longer changes a setting's value: left and right do, with the D-pad, the arrows or the stick.

### Fixed

- **Stuck on "Checking saved games"** on fast PCs: a wait in the game's own graphics code compared two counters in a way
  that could never end once the graphics card ran ahead; it now ends. If the game still stops there, the log says where.
- Your own launcher backgrounds keep more of their colour than the disc's artwork.
- **Pedestrians** can be heard again: short sounds played from the disc's sound banks were dropped before they played.
  They are also a little louder, closer to the other sounds.
- **Loading screens**: the time chosen now keeps them on screen, still animating; before, the game had already gone on.
  The shortest, Off, is now 2 seconds, enough to see the screen.

## 0.3.1 (2026-11-06)

### New

- **RecompLauncher**: `recomplauncher.json` in the release, so the launcher checks your disc, keeps the settings on
  the game's page and starts the game straight away. Started from it, mc3port leaves updates to the launcher, opens
  full screen in Big Picture mode, and exits with code 2 when the disc given is refused.
- The game's button symbols say **LB and RB** where the original controller had the White and Black buttons.
- **Crash report**: the first start after a crash keeps that crash's log, which it used to overwrite, with the crash
  dump in `mc3port-crash-report.zip`, and offers **Report the crash** on the launcher's first page and in the bottom
  bars: it opens the bug report form and shows the file to attach. Nothing is sent by itself.
- **Mods**: a file in the `mods` folder, in the data folder, with the path it has on the disc (`mods\flash\...`), is read
  instead of the disc's.
- Resolution up to **5K (2880p)**.
- A replacement picture of the game's logo in `textures_replace` is shown in the launcher too.
- **Save folder**: the launcher's About page opens the folder with your profiles.
- If the graphics card stops responding, mc3port says so and starts again, once.

### Improved

- Disc images whose `default.xbe` differs only in its header or certificate (region-free or re-signed) are accepted:
  the check also compares the executable's code.
- Sound effects are resampled with a better interpolation: less of the false high end they had, above all on the wind
  and the engine at full speed.
- The cars' stickers no longer show steps along their edges at high resolutions: they are enlarged like the HUD's
  pictures, under the same setting, now called **Sharp pictures**.
- The log says when RivaTuner Statistics Server (RTSS) is hooked into mc3port, which can slow it down a lot.
- The music keeps more of its top octave: streams are resampled like the effects.
- The log says where the game's threads are when no new frame comes for 8 seconds, without any setting.
- Times shown by the game follow the time zone of Windows.
- **Loading screens**: off, 4, 8 or 12 seconds, off by default, also on RecompLauncher's page; `mc3port.ini` takes any number.
- The logs of the two runs before are kept, as `mc3port.1.log` and `mc3port.2.log`: starting the game again no longer
  loses the log of a run that went wrong. Logs and crash reports are now in the data folder's `logs` folder.
- **Your files are easy to find**: saves, settings, logs and mods now go in `Documents\mc3port`. If you have played an
  earlier version, your files keep working where they are, and the launcher asks at each start whether to move them.
- **Style**: one choice above the settings' tabs, **Original** (the game as on the Xbox), **Enhanced** (the best this
  port can show) or **Custom** (your own values, kept when you try another style). It replaces Quality and Effects
  style, and the first-run guide asks for it. New installations start in Enhanced, so at 60 fps with mc3port's HUD;
  existing settings stay as they are.
- The settings' tabs are now Picture, Effects, Game and Audio, and Controls has two: game keys and PC keys. Small
  texts are bigger and the launcher's background pictures softer.
- With a controller or the keyboard, the launcher now lights the whole selected row, and left and right change its value
  at once. On a page with a big button, that button is selected first, such as Back to game in the in-game menu.
- The program's folder holds only `mc3.exe`, `mc3runtime.dll` and `README.txt`, with the other documents in `docs`.
- If RivaTuner Statistics Server (RTSS) is hooked into mc3port, the launcher and the in-game menu say so and how to
  turn it off for the game.
- Lighter on the processor while driving: in a free drive at 60 fps the game's core went from 39% to 28% busy, and the
  emulated graphics chip's thread does about a fifth less work per draw. The frame rate on a fast PC stays at 60; the
  room is for slower ones.
- No more pause of about a third of a second on entering a city at every start: the shaders made from the game's
  materials are now kept in `shader_cache` too, so only the first run compiles them.

### Fixed

- **The cars' engines could hardly be heard and did not follow the revs**: the sounds of a car, of the wind and of other
  traffic play through a shared voice that sets their distance, pan and, for an engine, the revs; mc3port ignored it and
  played them at full level at the pitch of their recording. Voices also keep the 6 dB of headroom they start with. Far
  cars and the wind no longer cover your engine, and the overall level was raised to match. These sounds are also
  centred and stronger next to the music.
- The nitrous gauge stayed behind in 16:9 and, with mc3port's HUD, floated between the rev counter and the gear: it now
  follows the game's dials, and mc3port's HUD draws it as an arc above the speedometer, in the colour chosen in the shop.
- In the garage's menus a press of the d-pad or the left stick is one step, and holding repeats at a menu's pace.
- With a controller, A did nothing on a page just entered from the menu until a direction was pressed. On the in-game
  menu's Exit page, with its one button, the controller could not exit.
- In 16:9 a strip of the radar's map could show outside its ring: the game's mask did not follow the narrowed radar.
- Sound effects were cut short: the game gives nearly every effect a fade-out of a third of a second and starts
  them looping, releasing them at once so that they play through and fade; mc3port read the fade-out from the wrong
  envelope and faded each effect out 5 ms after it started. The engine, wind, tyre and crash sounds now play whole.

## 0.3.0 (2026-11-04)

### New

- **Crash dump**: the first crash of a run writes `mc3port-crash.dmp` next to `mc3port.log`, to attach to a report
  with the log. It holds no file paths.
- **Linux package** (Wine): `mc3port-<version>-linux.tar.gz`, with `install.sh`: it copies mc3port to your user
  folder, makes a Wine prefix of its own there, and adds the `mc3port` command and an entry in the applications menu.
  Run it again to update; settings and saves are in the same folder.
- **Cheats** in the in-game menu: with a career loaded, its money and a button that adds $10,000; and the game's own
  cheat codes, with what each does in this version, to type in its Options > Cheat Codes.
- **Loading screens** stay up at least 6 seconds, long enough to read who you race and for what (from a disc image
  the loading is over at once). Settings > Game: off, 2, 4 or 6 seconds.

### Improved

- Faster drawing: Direct3D's state is set only when it changes and textures are checked for changes more quickly
  (in races on the test PC, about 11% more frames).
- mc3port's HUD is 15% smaller.

- Fewer antivirus false alarms: `mc3.exe` no longer has a section shaped like a packed program's (on VirusTotal, 3
  engines instead of 9). The installer no longer has a script section nor starts the game by itself after a silent
  update (3 engines instead of 6, Microsoft among those gone): after an update started by a launcher of 0.2.4 or
  earlier, start mc3port as usual.
- mc3port's HUD: the special ability's arc pulses when it is full and the ability can be used.

### Fixed

- A crash in the city after some minutes of driving, in the game's sound code (XACT), then back to the dashboard:
  memory the game gives back keeps its contents, as on the Xbox, until the game asks for it again.
- XACT's stream callbacks run when a stream is flushed or released, as on the Xbox, instead of later.
- The game's threads could run while the interrupt was at DISPATCH_LEVEL (something the Xbox never allows): during
  heap allocations and when Windows raised a thread's priority, for example while the game window is in front.
- mc3port's HUD showed the special ability as empty once it was more than a third charged.

## 0.2.6 (2026-11-04)

### New

- **Split and compressed disc images**: an image split in parts, as for the Xbox's own hard disk (`name.1.iso`,
  `name.2.iso`; choose any part), and the compressed CCI format (`.cci`, also split) work like a single `.iso`.
- **Report a problem**, in the bar at the bottom of the launcher and the in-game menu (and on the About page): opens
  the bug report form on GitHub with the version and the PC filled in, and the folder with `mc3port.log` to attach.

### Improved

- A newer version shows in the same bar too, next to the version number ("Update to ..."), and leads to the About
  page that installs it.
- A row's description in the launcher stops before its button instead of running under it.
- mc3port's HUD drops the three small bars left of the speedometer (the game's light for the rev limiter, which
  the rev counter's red zone already shows) and draws the special ability's arc only once it holds a charge.
- The log says which part of showing a frame took the time when it took more than a quarter of a second.

## 0.2.5 (2026-11-04)

### New

- **Internal resolution by name**: Auto (as many lines as your screen, the default), SD 480p (like the Xbox), HD 720p,
  Full HD 1080p, 2K 1440p and 4K 2160p, instead of 1x to 4x. 1080p and 4K are not whole multiples of the game's 480
  lines; the renderer now handles that. An earlier 2x becomes Full HD, 4x becomes 4K.
- **Effects style**: Original (the Xbox's picture, speed blur and light streaks included), Enhanced (the modern
  effects, without the blur and the streaks; the default) or Custom, which alone shows every value, in two columns
  that stay on screen. The speed blur and the streaks from street lights are now separate settings, both off by
  default; an untouched 0.5 from earlier versions becomes off.
- **The HUD keeps its shape in 16:9**: the game drew it with 4:3 sizes stretched to the wider screen, so the radar
  and the dials were oval. They are round again, in their corners, with the radar's map and icons and the special
  ability's arc; texts and the rest of the picture are untouched. `hud_aspect = 0` in `mc3port.ini` brings back the stretched HUD.
- **mc3port's HUD** (Settings, Display; off by default): the speedometer, the rev counter, the gear and the special
  ability's charge drawn again by mc3port, sharp at any resolution, in mph or km/h. The values come from the game's
  own dials, which are then left out; the radar stays the game's.
- **Sharp HUD pictures** (Settings, Graphics; on by default): the radar's map, the icons and the letters, small
  pictures the game stretches over many pixels, are enlarged with their edges kept instead of blurred.
- **Replacement pictures**: a PNG or JPG named after a 2D picture's hash in a folder `textures_replace` next to
  `mc3port.ini` is drawn instead of it, at any size. `MC3_DUMP_2D=1` saves the HUD's pictures with their names.
- **Skip the opening films** (Settings, Game; on by default): straight from PLAY to the title screen, without the
  Rockstar logos and the game's intro.
- **Restart from the in-game menu**: after changing a setting that applies the next time the game starts
  (language, frame rate, aspect ratio, resolution, filtering), the menu offers to restart the game at once.

### Improved

- The Quality preset no longer sets the resolution, so choosing one never undoes the other, and the chosen preset
  stays selected.
- A setting's description no longer runs under a wider control next to it.
- A little more of the picture's edge is left out, as a television's overscan did: 1/48 of each side instead of
  1/80. The game's notification box at the top left now meets the edge of the screen.

- **Update** no longer installs the new version by itself: the launcher downloads the installer, checks its SHA-256
  and shows it in Explorer, and you start it. Some antivirus programs took a program that starts a downloaded
  installer on its own for malware. The installer is saved only once its check passes.

### Fixed

- Choosing Full screen in the in-game menu (or the launcher) made the window stop answering, and Windows then closed
  the game. F11 and Alt+Enter were not affected.
- Crashes at random moments in the career, in the game's sound code, and while loading a race: 0.2.3 made them
  rarer, but they were still there. On the Xbox nothing else runs while the system is in the middle of certain
  work (interrupts, sound updates). When that work needed something another part of mc3port was using at that
  moment (the sound mixer, the timer, the graphics chip's registers), it waited for it, and Windows ran the rest of
  the game in the meantime. Now it waits without letting go of the processor, as on the Xbox.
- The log no longer gets a line each time the game switches the format it draws into, several times per frame: it
  is about a hundred times smaller, and writing it no longer holds up the game.

## 0.2.4 (2026-11-01)

### New

- **Linux, through Wine (experimental)**: the README has a Linux section with what it takes (a recent Wine with
  32-bit support, the portable zip) and where the files are. Tested on one machine only, with Wine 11 under WSL2:
  the launcher, the opening films and the career's menus work, sound included. Not tested yet: the speed with a
  real Linux graphics driver, Proton and DXVK, controllers and the Steam Deck. Problems are expected; the issue
  form asks for the distribution, the Wine or Proton version and the graphics driver.

### Fixed

- Under Wine the vertex shaders did not compile (they used `isnan`, which Wine's shader compiler does not know), so
  every vertex was transformed on the processor; they go to the graphics card again.
- Closing the window, or Exit in the in-game menu, now ends the program at once, every part of it. Under Wine the
  process stayed in memory after the window had closed, with one of the game's threads busy at full speed.
- When Direct3D 11 cannot start, the launcher crashed while falling back to asking for the disc with a dialog.

## 0.2.3 (2026-11-01)

### Improved

- The zip and the installer now contain `README.txt`, a short guide to what you need, the first start, where your
  files are and what to do if something goes wrong, and `CHANGELOG.md`. The installer offers to open `README.txt`
  at the end.
- The README's requirements say what is and is not needed (nothing to install besides Windows 10 or 11; Windows N
  editions need the Media Feature Pack; an audio device is optional) and a troubleshooting section covers the
  common cases.
- When `mc3runtime.dll` does not load, the message gives Windows' error and the likely causes (a missing Windows
  component, a quarantined file) instead of only saying where the file must be.
- The log starts with what a report needs: mc3port's version, Windows' version and build, processor, memory, and
  every graphics adapter with its video memory and driver version. A crash names the module it happened in (or the
  game's code), not only the address. A graphics resource the driver refuses to create is logged with what was
  asked for, where before it failed silently.
- The zip now contains a folder `mc3port` instead of loose files; the folder has the same name in every version,
  so a new zip extracted in the same place updates the old one.
- Cleaner sound when many sounds play at once, as in the city: the level comes down smoothly just before a peak
  instead of each peak being rounded off, which made the sound harsh and crackly; the overall level is a little
  lower, so this happens less often.

### Fixed

- The likely cause of a crash at random moments in the city during the career, inside the game's sound engine. On
  the Xbox's single processor no other part of the game runs while the system is in the middle of certain work
  (interrupts, sound updates); the port now keeps that rule even when Windows would switch to another part of the
  game meanwhile.
- MC3 parks its notification box just off the left edge, where a television hid it: its last pixels stayed on
  screen. Like a TV, the outermost edge of the picture (1/80 of each side) is no longer shown.
- The Motion blur setting now also covers the blur MC3 adds at high speed, the streaks across the picture and
  from the street lights: at 0 they are gone, where before they stayed whatever the setting.
- Linux with Wine or Proton is still unsupported, but two known reasons for failing there are gone. Without an
  audio output device the launcher closed at once (Wine's XAudio2 crashes where Windows' reports an error): the
  port now checks for an output device first and runs silent without one. Wine reports four privileged
  instructions (wbinvd, invd, rdmsr, wrmsr) as a memory fault, which the port now recognises and emulates as on
  Windows. The log says when the program runs under Wine, with the Wine and host versions.

## 0.2.2 (2026-10-27)

### New

- A new program icon and logo, in the spirit of the game's: chrome "MC" and a big red "3".
- Controller buttons as icons (A, B, X, Y in their colours, bumpers, triggers, sticks, d-pad, Start and Back) in the
  Controls page, in the bottom bar when a controller is connected, and in the hint at the start of the game.
- The Controls page names what each button does in the game (handbrake, weight transfer, nitrous, look back,
  camera, headlights, navigation system, map, hydraulics, music) instead of "A button", "B button".
- A key for the left stick click, the special ability (Zone, Agro or Roar): F by default. Before, the keyboard
  had no way to use it.

### Improved

- When a newer version is out, the launcher says so at the top of its first page (and of the first-run guide),
  with a pulsing marker, and marks the About entry of the menu; before, the notice sat low on the page.
- `mc3.exe` and `mc3runtime.dll` now carry their version number: Windows shows it in the file's properties, which
  helps when reporting a problem.
- Launcher polish: the Settings tabs' content fades in like a page; while choosing a key, Esc, a click elsewhere or
  B cancels, and the box says so (before, any key was taken, Esc included, and cancelling meant waiting);
  the side menu follows the mouse after a brief rest on an item instead of flipping pages as it passes; a hand
  cursor over everything clickable; with a controller the bottom bar says how to get into a page.
- The build is checked on every change, not only at release time.
- Smoother motion at 60 fps: a finished frame reaches the screen on time even while the next one is still being
  drawn. Before, about one frame in four came a refresh late and the following one early: the same frame rate, but
  uneven movement.
- The log notes every 10 seconds the game's frame rate, how evenly its frames come and how busy the game and the
  emulated graphics chip are, which helps when reporting a performance problem.

### Fixed

- Controllers in the launcher and the in-game menu: a controller on any port works (before, only the first), and
  one plugged in while playing is picked up. The left stick moves through menus and pages like the d-pad, one
  step at a time (held, it steps again after 0.4 s and then every 0.15 s); up and down in the menu repeat at the
  same pace from the keyboard and the d-pad.
- Back+Start opens the in-game menu when tapped; before, the two had to be held together.
- The launcher's pages no longer draw a white rectangle around the selected control: every control shows its own
  highlight, as the buttons already did.
- After an update, the desktop and Start menu shortcuts kept the old icon: the installer now asks Windows to
  refresh its icons.

## 0.2.0 (2026-10-27)

### New

- **In-game menu**: F1, or Back+Start on a controller. Settings, controls, resume and exit, in the launcher's style.
  The game pauses while it is open (timers, clocks and sound included) and resumes once the key is let go.
- In the in-game menu, settings the game reads only when it starts (language, frame rate, aspect ratio, quality,
  resolution, filtering) say so; the others apply at once.
- **Motion blur strength** (Settings, Effects): 0 off, 1 as strong as on the Xbox, 0.5 by default.
- **Frame counter** (Settings, Display), off by default.
- **Pause in the background**: switching to another window opens the in-game menu (on by default).
- A hint at the start of the game shows how to open the menu.

### Improved

- Launcher and menu controls work like a console's: up and down through the menu, right into the page, left or B
  back out, LB/RB (Q/E) switch tabs, Start plays. The bottom bar lists every key, for the keyboard or the connected
  controller.
- Long setting descriptions wrap instead of running under the controls.

### Fixed

- At 60 fps the game ran up to twice as fast while driving. Game time now follows real time at 30 and 60 fps.
- The game's motion blur read an empty picture; it now reads the frame, as on the Xbox.
- Keyboard and controller navigation skipped the launcher's buttons.

## 0.1.1 (2026-10-27)

First public release.

- Native Windows port of the European Xbox release, run from your own disc image.
- 16:9, 60 fps, internal resolution up to 4x, anisotropic filtering, optional modern effects.
- Launcher with disc check, first-run guide, settings, rebindable keys and updates; installer and portable zip.
- Fixed: the launcher closed when clicking "Choose ISO" (in the withdrawn 0.1.0).
