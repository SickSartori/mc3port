# hud_mc3port

The pictures of the HUD setting **mc3port** (`hud_style = 1`) that the game itself draws, as PNGs with a palette that
the game colours as it does its own (`external/xport`, `renderer_replacement_folder`), named after the hash of the game
texture each replaces.

- The radar (`4177E4BEB6F9DB13.png`): a dark band with a thin line in the HUD's colour and the N in a disc, like the
  port's dials. The game draws the map, the opponents and the checkpoints on it, so they keep their places.
- Made with `draw_radar_mc3port.py` (sick-xport, `tools/saves`) from the game's texture.
- The Xbox's White and Black buttons (`FF5D5A73F5BFD123.png`, `BCF413672238F826.png`; Change colour in the
  dealership and the game's hints) as today's LB and RB bumpers, light and dark like the originals. Made with
  `draw_buttons.py` (sick-xport, `tools/saves`); the same two are in `hud_redrawn`.
- The triggers on the controls page as LT and RT: the Italian page's atlas (`022E5C027E151301.png`, "sx" and "dx"
  before; its Y is the game's, enlarged) and the French glyph page (`0E7F5C6D055E943F.png`, "G" and "D" before; its
  other letters as the game's). English, Spanish and German still show the game's own letters.
