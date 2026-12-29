#pragma once

// The new HUD (setting hud_style = 1). The game's dials (speedometer, rev counter, gear, the nitrous and slipstream
// arc on their right, the special ability's arc over the radar, the red bar under the speedometer) are read from
// their draws and left out; the port draws its own over the picture, sharp at any resolution. The radar stays the
// game's, and so do the special ability's stored charges, the short marks beside its arc.

#include <cstdint>
#include <vector>

struct ImDrawList;
struct ImFont;

namespace xport::pc {

// A flat four-vertex draw in the right half of a frame, or with the new HUD in the left half (nv2a_kelvin.cpp):
// positions in surface pixels, the first texture's coordinates, the diffuse colour of the first vertex.
struct HudQuad {
    bool left_half;
    bool program;  // a vertex program draws the game's faces; the fixed function its needles and bar
    uint32_t texture;
    float x[4], y[4], u[4], v[4];
    float colour[4];
};

bool hud_enabled();
bool hud_redrawn();  // hud_style 2: the game's HUD with its pictures redrawn sharp
// hud_style 1 and hud_aspect as they are now (they apply at once); refreshed once a frame by hud_settings_refresh.
bool hud_aspect_on();
void hud_settings_refresh();
// The folder of replacement pictures for a hud_style: hud_mc3port (1), hud_redrawn (2), none ("").
const char* hud_replacement_folder(int style);
// Whether the dials are read: for the new HUD, and for hud_aspect (renderer_d3d11.cpp narrows what lies in them).
bool hud_reading();
// Whether a draw goes over a picture the game shows (renderer_game.cpp).
struct SurfaceState;
bool over_picture(const SurfaceState& surface);
// A dial was taken from the frame in this buffer, not drawn: its HUD has begun all the same (renderer_game.cpp).
void hud_begun(uint32_t surface);
// The draw is one of the dials the new HUD replaces: it is then not drawn (with hud_style only).
bool hud_take_quad(const HudQuad& quad);
// Where the game's dials were in the last frame read, none when it no longer draws them (surface pixels): each face, the gear, the slipstream's arc
// and the red bar.
struct HudBox {
    float left, top, right, bottom;
    bool wide_only = false;  // the slipstream's tall track: only draws as wide as it count (not the letters of a text over it)
};
const std::vector<HudBox>& hud_boxes();
// renderer_present: what this frame's draws showed becomes what the HUD draws.
void hud_frame_shown();
// The same picture is shown again: the game has no new frame yet.
void hud_frame_repeated();

struct HudFonts {
    ImFont* numbers;  // dial numbers, the gear
    ImFont* labels;   // units and captions
};
void hud_draw(ImDrawList* list, const HudFonts& fonts);
// The nitrous of a player's car, as the game's gauge is about to draw it (hle_patches.cpp, on the game's thread):
// the bottles the car can hold (1 to 5) and how many are left, the burning one's rest as a fraction.
void hud_nitro(uint32_t player, int bottles, float left);
// The same for a player's dials: the car's speed and the end of the game's speedometer for it (175, 200 or 250 mph), and
// the engine's revs and the most it turns at.
void hud_speed(uint32_t player, float mph, float dial_end);
void hud_revs(uint32_t player, float rpm, float most);
// The game set the song's title it shows on a song change (its text, UTF-8): mc3port's HUD draws it in its own style.
void hud_song_title(const char* text);
// A title is on screen now: hud_draw is needed with the game's HUDs too.
bool hud_song_title_shown();

}  // namespace xport::pc
