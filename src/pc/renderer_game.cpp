// Midnight Club 3's part of the shared renderer (sick-xport's renderer_d3d11.cpp calls these): the HUD narrowed back to
// its shape in 16:9 (setting hud_aspect), LB and RB on the button symbols, the cars' liveries sharper with sharp_2d,
// and the motion blur and light streaks scaled by their settings.
#include <windows.h>

#include <algorithm>
#include <cstdlib>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "pc/decal_pages.h"
#include "pc/hle_patches.h"
#include "pc/hud.h"
#include "pc/input_hle.h"
#include "pc/log.h"
#include "pc/menu_shape.h"
#include "pc/nv2a.h"
#include "pc/physical_memory.h"
#include "pc/renderer_d3d11.h"
#include "pc/settings.h"

namespace xport::pc {
namespace {

// Setting hud_aspect. In 16:9 MC3 draws its HUD with the pixel sizes of 4:3 on a picture 720 pixels wide that is shown
// 16:9 wide, so round things (radar, dials) come out oval. A flat draw (nv2a_kelvin.cpp) over the 3D scene on a shown
// frame that lies within the HUD is narrowed by (720 / 480) / (16 / 9) towards its side: the radar's box (the scissor
// rectangle its map is cut to, with room for the icons on its edge) towards the left, the dials hud.cpp read (each
// face, the gear, the special ability's arc, the red bar) towards the right. Nothing else: texts come in pieces, and
// narrowing the pieces near a side tore them apart (over the tutorials' films and the loading screens too, where the
// last 3D scene still counted). The scissor rectangle follows the draw; the radar's clear of the alpha does not: its
// mask then covered less than the original box, and the frame showed the previous one through the rest.
int g_debug_hud = -1;        // MC3_DEBUG_HUD=<n>: the first n decisions about draws near the radar or a dial
// The radars' scissor rectangles and when each was last seen: [1] the lower one (the only one with one player), [0]
// the upper player's in split screen (at 45,152 87x87 over 45,366, seen 2 Dec 2026).
HudBox g_radar_box[2]{};
ULONGLONG g_radar_seen[2]{};
// The same, in frames shown: what narrows draws by the radar's place counts it as on screen up to the frame after its
// last draw, for what a frame draws before it. Any longer and the texts of the map that opens over its place were
// narrowed as its pieces (issue 36: "Tourname  nt"); counted in ms, that was more frames the higher the frame rate.
unsigned g_frame = 0, g_radar_frame[2]{~0u / 2, ~0u / 2};
bool radar_shown(size_t i) { return g_frame - g_radar_frame[i] <= 1; }
unsigned g_replay_list_frame = ~0u / 2;  // the last frame with a replay's list of buttons
unsigned g_race_clock_frame = ~0u / 2;  // the last frame with a race's clock
unsigned g_film_shown_frame = ~0u / 2;  // the last frame a film was drawn in, enlarged or not
MenuPieces g_menu_pieces;  // what the menus drawn over the scene showed last (menu_shape.h)
// The buffer drawn into last, and whether the map's background is in it: see `intro` in aspect_narrowing.
uint32_t g_flat_surface = 0;
bool g_map_drawn = false;
MapTexts g_map_texts;
uint32_t g_menu_surface = 0;    // the buffer the menu's frame now being drawn goes into
int g_presents_since_menu = 0;  // frames shown since a menu piece was drawn
uint32_t g_dials_surface = 0;   // the buffer this frame's dials were drawn into, 0 before the first one's face
bool g_panel_drawn = false;     // whether this frame has drawn an untextured flat piece: a menu's panel comes first
// The game's song title a little smaller than the game drew it, alike across and down (asked 3 Dec 2026).
constexpr float kTitleSize = 0.9f;
std::unordered_map<uint32_t, ULONGLONG> g_title_pages;  // font pages of the song's title, by address: last used then
struct TitleRow {
    float bottom = 0, left = 0;  // the row's letters' bottom, and where its first letter starts
    ULONGLONG seen = 0;
};
TitleRow g_title_rows[8];  // the title's rows lately drawn: the letters' bottoms (quotes, descenders and all)

bool inside(float left, float top, float right, float bottom, const HudBox& box, float margin) {
    return left >= box.left - margin && right <= box.right + margin && top >= box.top - margin &&
           bottom <= box.bottom + margin && (!box.wide_only || right - left >= 0.8f * (box.right - box.left));
}

bool hud_aspect() { return hud_aspect_on(); }

// The first flat piece over the scene in the other buffer: another frame's.
void flat_frame(uint32_t surface) {
    if (surface == g_flat_surface) return;
    g_flat_surface = surface, g_map_drawn = false;
    g_map_texts.next_frame();
    // Kept from before a menu, it passed for the first frame's after it: the race's prompt over the car, drawn
    // before the dials, was taken for a piece of the HUD (issue 36).
    g_dials_surface = 0, g_panel_drawn = false;
}

// The game's atlas of button symbols shows White and Black as plain discs. Here those buttons are LB and RB
// (input_hle.cpp), so the discs become bumpers with those letters, drawn in code as the texture is decoded (asked for
// the prompt at a race, "Press LB to start", 30 Nov 2026).
constexpr uint64_t kButtonAtlas = 0xA30CEDEE3C0953C1ull;

void letter_shoulder_buttons(TextureImage& atlas) {
    if (atlas.layout != TextureLayout::Bgra8 || atlas.width != 128 || atlas.height != 128) return;
    static constexpr uint8_t kLetters[3][5] = {{4, 4, 4, 4, 7}, {6, 5, 6, 5, 6}, {6, 5, 6, 5, 5}};  // L, B, R; 3 x 5
    const auto letter = [&](int which, int left, int top, uint8_t shade) {
        for (int y = 0; y < 10; ++y) {
            for (int x = 0; x < 6; ++x) {
                if (!(kLetters[which][y / 2] >> (2 - x / 2) & 1)) continue;
                uint8_t* pixel = atlas.data.data() + static_cast<size_t>(top + y) * atlas.row_pitch + (left + x) * 4;
                pixel[0] = pixel[1] = pixel[2] = shade;
                pixel[3] = 255;
            }
        }
    };
    // The disc itself becomes a bumper: a bar 22 by 14, rounder on top, with a rim, in the disc's place (24 across).
    const auto bumper = [&](int cx, int cy, uint8_t body, uint8_t rim) {
        const int x0 = cx - 11, x1 = cx + 10, y0 = cy - 7, y1 = cy + 6;
        const auto inside = [&](int x, int y) {
            if (x < x0 || x > x1 || y < y0 || y > y1) return false;
            const int r = y < cy ? 5 : 2;  // the corners' radius, top and bottom
            const int dx = x < x0 + r ? x0 + r - x : x > x1 - r ? x - (x1 - r) : 0;
            const int dy = y < y0 + r ? y0 + r - y : y > y1 - r ? y - (y1 - r) : 0;
            return dx * dx + dy * dy <= r * r;
        };
        for (int y = cy - 14; y <= cy + 14; ++y) {  // the whole disc and its soft edge
            for (int x = cx - 14; x <= cx + 14; ++x) {
                uint8_t* pixel = atlas.data.data() + static_cast<size_t>(y) * atlas.row_pitch + x * 4;
                const bool in = inside(x, y);
                const bool edge = in && !(inside(x - 1, y) && inside(x + 1, y) && inside(x, y - 1) && inside(x, y + 1));
                pixel[0] = pixel[1] = pixel[2] = edge ? rim : body;
                pixel[3] = in ? 255 : 0;
            }
        }
    };
    bumper(94, 76, 236, 110), bumper(21, 112, 44, 150);
    letter(0, 87, 71, 24), letter(1, 95, 71, 24);    // the white disc, centred at 94,76: LB, dark
    letter(2, 14, 107, 240), letter(1, 22, 107, 240);  // the black disc, centred at 21,112: RB, light
}

std::unordered_set<uint32_t> g_frame_copies;  // surfaces drawn from a shown one: the speed blur's buffer
// Counted with the signed blend, until their pass to the frame; with the depth buffer they are tested against.
std::unordered_map<uint32_t, uint32_t> g_light_surfaces;
// The headlights' light, setting headlights: 100% is the Xbox's (at most 12.5% added to the picture), 120% the default
// (15%, as up to 0.4.2; 0.4.3 and 0.4.4 had 160%, issue 31).
float headlight_gain() { return std::clamp(setting("headlights"), 80.0f, 160.0f) / 100; }
std::unordered_set<uint32_t> g_glow_softened;  // glow surfaces blurred since they were last drawn into
constexpr float kGlowSoften = 2.0f;  // in the glow surface's own pixels (half the frame's)
// The blur of the light's count, in the game's pixels (its surface has 240 lines): wide enough to join its steps, along
// each surface only. Blurs that took no account of depth (0.4.3, 0.4.4) spilled the light round posts, trees and
// people (issues 31 and 32); kHeadlightSoftenPlain is theirs, for a light without its depth buffer.
constexpr float kHeadlightSoften = 4.2f, kHeadlightSoftenPlain = 0.5f;

// Setting hud_aspect: the narrowing for a draw from `left` to `right` and `top` to `bottom`; none when it is not HUD.
// `menu`: the draw itself, when it may be a menu's piece (not a side arc's, measured by its track).
RendererNarrowing aspect_narrowing(const SurfaceState& surface, float left, float right, float top, float bottom,
                                   uint32_t texture, const DrawState* menu = nullptr) {
    RendererNarrowing n;
    ShownPicture picture = renderer_shown_picture();
    if (!picture.width) picture.width = 720, picture.height = 480;  // the very first frame
    if (!hud_aspect() || left > right) return n;
    const float width = static_cast<float>(picture.width), height = static_cast<float>(picture.height);
    const ULONGLONG now = GetTickCount64();
    // The radar's map: a small scissor rectangle in the lower left. In split screen the upper player's is the same
    // size in the lower part of the upper half: taken only while a lower one shows, so nothing of one player's
    // picture passes for it.
    if (surface.clip_width <= 200 && surface.clip_height <= 200 && surface.clip_x + surface.clip_width <= width / 2) {
        const HudBox box{static_cast<float>(surface.clip_x), static_cast<float>(surface.clip_y),
                         static_cast<float>(surface.clip_x + surface.clip_width),
                         static_cast<float>(surface.clip_y + surface.clip_height)};
        const HudBox& lower = g_radar_box[1];
        if (surface.clip_y >= height / 2) {
            g_radar_box[1] = box, g_radar_seen[1] = now, g_radar_frame[1] = g_frame;
        } else if (surface.clip_y >= height / 4 && now - g_radar_seen[1] < 1000 &&
                   std::fabs((box.right - box.left) - (lower.right - lower.left)) < 2 &&
                   std::fabs((box.bottom - box.top) - (lower.bottom - lower.top)) < 2) {
            g_radar_box[0] = box, g_radar_seen[0] = now, g_radar_frame[0] = g_frame;
        }
    }
    // What can show: the part inside the scissor rectangle (the radar's map is turning tiles, cut to its box).
    left = std::max(left, static_cast<float>(surface.clip_x));
    right = std::min(right, static_cast<float>(surface.clip_x + surface.clip_width));
    top = std::max(top, static_cast<float>(surface.clip_y));
    bottom = std::min(bottom, static_cast<float>(surface.clip_y + surface.clip_height));
    if (left > right || top > bottom) return n;
    const float narrow = width / height / renderer_aspect();
    // By the shape this frame will be shown at (a screen with no 3D scene is shown 16:9 at most), and how much of a
    // narrowing a screen wider than 16:9 adds to 16:9's: 1 up to 16:9. From this frame's scene, drawn before its menus:
    // the last frame shown was a frame late where a loading screen gave way to the garage (its first frame unnarrowed).
    const bool scene_now = renderer_scene_noted(surface.color_address);
    const float shown = scene_now ? renderer_aspect() : std::min(renderer_aspect(), 16.0f / 9.0f);
    const float wider = shown > 1.79f ? 16.0f / 9.0f / shown : 1.0f;
    const bool over_shown_scene = over_picture(surface);
    // The song's title and artist, shown on a song change between the radar and the dials (y 355 to 395 of 480), letter
    // by letter: with the game's HUD the game writes them (hle_patches.cpp), told apart here from the radar's and the
    // dials' pieces so they stay in place when those are narrowed, and made smaller towards the middle, every letter
    // alike so the line stays whole, when a line would run over them (issue 34). Letters only: textured and at most 26 lines tall (25 for the
    // brackets, 19 for the largest letters). The same band holds a grid of untextured squares across the whole picture,
    // a screen effect: narrowing half of it doubled letters ("Unwrittten").
    // Only while driving (the radar shows) or past a loading screen and not back in a menu (the camera before a race):
    // the credits scroll their lines up through the same band over the menus' 3D city. And only while a title is up
    // (hud_song_title_shown): the replay's first line (Change view) sits in the band too and moved towards the middle.
    // Nor while a replay's list of buttons is up, told by its lines under the band: its first two lie in it, on the left.
    // Nor over the map: its background, a picture over the whole screen, is the first piece drawn of it. A movie's piece, it
    // runs half a pixel past the right side; the scene's own copies over the whole screen end at it. From there on nothing
    // of the HUD is up, though the radar and the dials still count from the frame before: they took the map's pieces for
    // theirs in the first frames after it opened (issue 36).
    if (menu && over_shown_scene) {
        flat_frame(surface.color_address);
        g_panel_drawn |= texture == 0;
        g_map_drawn |= texture != 0 && menu->screen_left < 1 && menu->screen_right > width + 0.25f &&
                       menu->screen_top < 1 && menu->screen_bottom > height - 1;
    }
    const bool on_map = g_map_drawn && over_shown_scene && surface.color_address == g_flat_surface && !input_in_garage();
    const bool radar_up = !on_map && (radar_shown(0) || radar_shown(1));
    const bool replay = replay_playing();
    if (replay && over_shown_scene && texture != 0 && top >= 0.835f * height && right < width / 2) g_replay_list_frame = g_frame;
    const bool replay_list = replay && g_frame - g_replay_list_frame <= 1;
    // In split screen the title is the upper player's, over the radar and the dials of that half (its letters end at 186
    // and 205 of 480). Taken for a race's other piece, the letters of a long line came out wide on both sides.
    const int title_half = radar_shown(0) ? 0 : 1;
    const float title_top = (title_half ? 0.72f : 0.335f) * height, title_bottom = (title_half ? 0.835f : 0.44f) * height;
    // A race's first title comes 5 s before the picture (black until then) and stays up for 7.5 s in all.
    const bool title_up = hud_song_title_shown(title_half ? 6000 : 12000);
    const bool letter = !hud_enabled() && !replay_list && title_up && (radar_up || !on_map && input_in_world()) && texture != 0 &&
                        top >= title_top && bottom <= title_bottom && bottom - top <= 0.055f * height &&
                        right - left < width / 4;
    // The longest lines start over the radar's ring, where letters and the ring's icons share the place ("di B...ig
    // Tymers", "d...i Baby"): what tells them apart is the font's pages, which the radar never uses. A letter on a page
    // the title used in the last 2 s is the title's (only a title's first frame can miss it).
    const auto font_page = g_title_pages.find(texture);
    const bool title_page = letter && font_page != g_title_pages.end() && now - font_page->second < 2000;
    // Not what starts past the ring's right edge either: the icons on the ring's edge are centred on it.
    const bool radar = radar_up && !title_page && std::any_of(std::begin(g_radar_box), std::end(g_radar_box), [&](const HudBox& box) {
        return radar_shown(&box - g_radar_box) && left < box.right - 1 &&
               inside(left, top, right, bottom, box, 0.35f * (box.right - box.left));
    });
    // With mc3port's HUD the game's dials are not drawn (hud.cpp takes them), so nothing in their boxes needs the
    // narrowing, and the letters of a text that cross a box (the slipstream's tall track reaches the texts
    // above the dials) were torn from the rest of their line.
    static const std::vector<HudBox> no_dials;
    const std::vector<HudBox>& dials = on_map ? no_dials : hud_boxes();
    // The end of a long line reaches over the speedometer ("Lil' Way   ne"), whose figures can share the title's font
    // pages. The letters come page by page, not left to right; what tells them from the figures: they sit on a row of
    // the title (its letters' bottom, the brackets' 3 to 4 lines lower, the figures' elsewhere), and the game centres the
    // row, so it ends where the mirror of its start is.
    const auto on = [&](const TitleRow& r) {
        return now - r.seen < 200 && bottom >= r.bottom - 0.002f * height && bottom <= r.bottom + 0.01f * height;
    };
    TitleRow* const row = std::find_if(std::begin(g_title_rows), std::end(g_title_rows), on);
    const bool on_row = row != std::end(g_title_rows);
    // Any row that takes it: a bracket can start a row of its own, from the middle of the line.
    const bool row_end = title_page && std::any_of(std::begin(g_title_rows), std::end(g_title_rows), [&](const TitleRow& r) {
                             return on(r) && right <= width - r.left + 0.005f * width;
                         });
    const bool in_dial = std::any_of(dials.begin(), dials.end(), [&](const HudBox& box) {
        return inside(left, top, right, bottom, box, 6);
    });
    const bool dial = !hud_enabled() && !row_end && in_dial;
    // A dial's face drawn into this buffer (MC3 alternates two): this frame's HUD has begun. What floats in the city
    // (a race's prompt over its car) is drawn before it.
    if (std::any_of(dials.begin(), dials.end(), [&](const HudBox& box) {
            return inside(left, top, right, bottom, box, 6) && right - left >= 0.8f * (box.right - box.left) &&
                   bottom - top >= 0.8f * (box.bottom - box.top);
        }))
        g_dials_surface = surface.color_address;
    const bool song_title = letter && !radar && !dial;
    // The replay's list of buttons: all of it towards the left as the radar is, not towards the middle and narrower still as
    // a menu's text (issue 76). Not a song's title come up over it, whose lines lie between the list's (their letters end
    // at 374 and 390 of 480, brackets 4 lower; the list's at 382, 401 and further down).
    const bool title_line = hud_song_title_shown() && (bottom < 0.79f * height || (bottom > 0.808f * height && bottom < 0.825f * height));
    const bool list = replay_list && over_shown_scene && texture != 0 && top >= 0.72f * height && !title_line;
    if (song_title) g_title_pages[texture] = now;
    // The rows from the letters outside the dials, once their boxes are known: in the first frame the speedometer's
    // figures pass for the title's and made a row 3 lines too high, which took the artist's letters.
    if (song_title && !in_dial && !dials.empty()) {
        if (on_row) {
            row->left = std::min(row->left, left), row->seen = now;
        } else {  // a new row, in place of the oldest
            TitleRow& oldest = *std::min_element(std::begin(g_title_rows), std::end(g_title_rows),
                                                 [](const TitleRow& a, const TitleRow& b) { return a.seen < b.seen; });
            oldest = {bottom, left, now};
        }
    }
    const float hud_narrow = narrow < 0.99f ? narrow : 1.0f;
    // The title keeps the game's width, as in the replays (narrowed, its letters looked squashed: asked 3 Dec 2026).
    // The longest lines run over the radar's ring and the speedometer, on the Xbox too (4:3): the whole title is then
    // made a little smaller, alike across and down so its letters keep their shape, to fit between them.
    float fit = 1;
    if (song_title) {
        float half = 0;  // the widest row's half, as the game centres it
        for (const TitleRow& r : g_title_rows)
            if (now - r.seen < 200) half = std::max(half, width / 2 - r.left);
        float room = width / 2;  // from the middle to the nearest of the radar and the speedometer, as shown
        if (now - g_radar_seen[title_half] < 1000) room = std::min(room, width / 2 - g_radar_box[title_half].right * hud_narrow);
        for (const HudBox& box : dials)
            if (box.left > width / 2 && box.top < title_bottom && box.bottom > title_top)
                room = std::min(room, width - (width - box.left) * hud_narrow - width / 2);
        room -= 0.01f * width;  // a small gap
        fit = kTitleSize;
        if (half * wider * fit > room && room > 0) fit = std::max(0.75f, room / (half * wider));
    }
    if (over_shown_scene && (narrow < 0.99f && (radar || dial || list) || fit < 1)) {
        n.anchor = radar || list ? 0 : dial ? width : width / 2;
        n.factor = song_title ? fit * wider : narrow;
        if (fit < 1) n.factor_y = fit, n.anchor_y = (title_half ? 0.78f : 0.39f) * height;  // the title's middle (y 355 to 395)
    }
    // The race's other pieces (the times, the lap and the place, the arrow, the side arcs) keep their shape too, towards
    // their side as the radar and the dials (asked 8 Dec 2026; with mc3port's HUD too, 25 Dec). By one mapping of the
    // whole width with no jumps: the outer 30% of each side narrowed towards that side, the middle 24% as drawn, the band
    // between stretched to join them. A piece takes the mapping of its two ends, so the letters of a line stay side by side wherever it lies.
    // The camera before a race too, with the game's HUD and none up yet: its prompt in the lower part (B To Skip) goes to
    // its corner as the race's HUD will, not towards the middle as a menu's. Only over this frame's scene: the loading screen before it
    // (no scene) took the mapping too, and its letters in the band between were stretched.
    // Nor the map's lower lines, opened while driving (its legend's last line, Back and OK: issue 36).
    // Nor a replay's list of buttons, which lies across that height: its lines, and the tall and low letters of a word,
    // took different shapes.
    // Nor what a panel on the right has down there: the Controller menu's last rows went to the sides one letter at a
    // time (issue 75). A menu just closed tells nothing: after Restart Race the prompt is the next thing drawn.
    const bool panel_up = g_presents_since_menu <= 2 && g_menu_pieces.panel(width) > 0;
    const bool intro = !hud_enabled() && !radar_up && dials.empty() && scene_now && input_in_world() && !input_in_garage() &&
                       !on_map && !replay && !panel_up && texture != 0 && top >= 0.8f * height;
    // Only what is drawn after this frame's dials: a floating prompt taken too crossed the zones letter by letter and
    // came out part narrow, part wide.
    const bool in_hud = dials.empty() || surface.color_address == g_dials_surface;
    // Nor a message in the picture's upper half or across its middle line ("Meet Vanessa at the Race!", "Prepare to
    // Race"): its ends reached the bands between and came out wide (issue 36). It starts under the race's time and place
    // (down to 84 of 480), but where no race's clock is up, higher: the name in "Vanessa is looking for a challenger!" (from
    // 79) slides in from the right, and was taken for the times. The clock is the first piece of a race's HUD drawn. In
    // split screen, or before the first dials tell, only what crosses the middle line: the players' HUDs reach it from
    // both sides.
    if (over_shown_scene && texture != 0 && (radar_up || !dials.empty()) && top >= 0.07f * height && bottom <= 0.14f * height)
        g_race_clock_frame = g_frame;
    const bool race_clock = g_frame - g_race_clock_frame <= 1;
    const bool split = dials.empty() || radar_shown(0) || std::any_of(dials.begin(), dials.end(), [&](const HudBox& box) {
                           return box.bottom < height / 2;
                       });
    // Up to 0.15 of the height, not a letter's own 0.06: some grow as they fade ("Follow Vanessa!"), and the capitals at
    // its ends, the first to pass 0.08, went to the sides without the rest (issue 77).
    const bool message = texture != 0 && top <= 0.495f * height && bottom - top <= (split ? 0.08f : 0.15f) * height &&
                         (split ? bottom >= 0.51f * height : top >= (race_clock ? 0.2f : 0.15f) * height);
    if (over_shown_scene && narrow < 0.99f && (radar_up || !dials.empty() || intro) && in_hud &&
        n.factor == 1 && !message &&
        !radar && !dial && !song_title && right - left > 0.5f) {
        // Wider than 16:9 the middle goes towards the middle by what the screen adds (`wider`), as the race's texts below
        // did on their own: one mapping for both, or a line across the band (the upper player's song title in split
        // screen) tore where the two met.
        // The race's times at the top (down to 84 of 480) reach past the outer part, more so from 10 minutes on: their
        // first or last figure came out wider than the others. Nothing of a race's crosses up there from a side to the middle.
        const float from_top = radar_shown(0) && top >= height / 2 ? top - height / 2 : top;  // the lower player's too
        const float outer = (from_top < 0.175f * height ? 0.37f : 0.30f) * width, inner = 0.38f * width, middle = width / 2;
        const auto mapped = [&](float x) {
            const float side = x < width / 2 ? x : width - x;  // from the nearer side
            const float edge = outer * narrow;  // where the outer part ends
            const float joined = middle - (middle - inner) * wider;  // where the middle part starts
            const float to = side <= outer   ? side * narrow
                             : side <= inner ? edge + (side - outer) * (joined - edge) / (inner - outer)
                                             : middle - (middle - side) * wider;
            return x < width / 2 ? to : width - to;
        };
        const float factor = (mapped(right) - mapped(left)) / (right - left);
        // shortcut: a piece mapped to its own width but moved (none seen) stays in place.
        if (std::fabs(factor - 1) > 0.001f) n.factor = factor, n.anchor = (mapped(left) - left * factor) / (1 - factor);
    }
    // Off the HUD (no radar and no dials: the map, the pause menu, the garage), the menus keep their shape too, narrowed
    // towards the middle (menu_shape.h). By the shape the frames are shown at, not renderer_aspect: on a screen wider
    // than 16:9 (widescreen 2) loading and legal screens have no 3D scene and are shown 16:9, so they are narrowed as
    // in 16:9. The menus over a scene shown wider than that are laid as in 16:9, in the middle of the picture.
    const float menu_narrow = width / height / std::min(shown, 16.0f / 9.0f);
    // The prompt over the car again: in the first frame after a menu neither the radar nor the dials tell that the HUD is
    // back, and it was squeezed as a menu's text. No panel is drawn before it, and it is drawn over all (depth: always),
    // which the lines of the pause menu's list are not (they come first too, the frame the menu opens or closes). Not the
    // line low in the camera before a race (B To Skip), which is a menu's (issue 34).
    const bool prompt = menu && texture != 0 && scene_now && !g_panel_drawn && menu->depth_function == 0x207 && !on_map &&
                        top < 0.8f * height && input_in_world() && !input_in_garage();
    if (menu && over_shown_scene && !prompt && !radar_up && dials.empty() && !song_title && n.factor == 1 && menu_narrow < 0.99f &&
        menu_narrow > 0.8f) {
        // A menu's frame ends where the next one starts, in the other buffer: the game starts it before the last one is
        // shown, so a frame told by the presents held now and then only part of the menu, and the pause menu's panel
        // was taken for something else for a frame (it jumped left and wider at 21:9). Shown frames count only for how
        // long no menu was drawn. shortcut: two frames drawn into one buffer in a row count as one; MC3 alternates two.
        if (surface.color_address != g_menu_surface) {
            g_menu_pieces.next_frame();
            if (g_presents_since_menu > 2) g_menu_pieces.forget();
            g_menu_surface = surface.color_address;
        }
        g_presents_since_menu = 0;
        if (texture) {
            g_menu_pieces.note(menu->screen_left, menu->screen_right, width);
        } else {
            g_menu_pieces.add(menu->screen_left, menu->screen_right, menu->screen_top, menu->screen_bottom, width,
                              width * (1 - menu_narrow) / 2);
        }
        // In 16:9 the garage is laid over the whole picture as the game lays it, its letters and icons as in 4:3 (asked 7
        // Dec 2026): narrowed towards the middle, its frame left a band on the left and ran off the right side. That is
        // done where the game draws it, in its SWF player (hle_patches.cpp, flash_narrow.h): found here from the drawn
        // pieces, its lines jumped for a frame as it opened, icons slid and texts came in (8 Dec 2026). Wider than 16:9
        // the whole of it is shown as on a 16:9 screen in the middle, but for what covers the picture (asked 7 Dec 2026).
        // Wider than 16:9 not by on_the_right, told by the last frame: a frame of a vehicle change without the left
        // side's pieces sent the whole garage aside for a frame.
        // Only once the garage's scene is drawn: the loading screen stays up a second after the garage's screens load,
        // and took the garage's shape then.
        const bool garage = input_in_garage() && scene_now && (wider < 0.99f || !g_menu_pieces.on_the_right(width));
        const bool covers = std::min(menu->screen_right, width) - std::max(menu->screen_left, 0.0f) >= 0.9f * width;
        PieceShape shape;
        if (garage && wider < 0.99f && !covers) {
            // The game's frame starts 36 of 720 in; left of it a black panel (solid from about -4) and grey squares, out of
            // sight on 16:9. That band is widened to the screen's left side, so the frame meets the side there as on
            // 16:9 and the scene does not show past it. The frame runs off the right side as the game lays it.
            const float middle = width / 2, frame = 36.0f / 720 * width, panel = -2.0f / 720 * width;
            const auto shown = [&](float x) {
                const float boxed = middle + (x - middle) * wider;
                if (texture || x >= frame) return boxed;
                return (x - panel) / (frame - panel) * (middle + (frame - middle) * wider);
            };
            const float l = menu->screen_left, r = menu->screen_right;
            const float factor = r > l ? (shown(r) - shown(l)) / (r - l) : wider;
            shape = std::fabs(factor - 1) > 0.001f ? PieceShape{factor, (shown(l) - l * factor) / (1 - factor)}
                                                   : PieceShape{};
        } else if (on_map) {
            shape = map_piece_shape(g_map_texts, menu->screen_left, menu->screen_right, menu->screen_top,
                                    menu->screen_bottom, width, height, menu_narrow, texture != 0, wider);
        } else if (texture && scene_now && !input_in_world() && !input_in_garage() && !g_menu_pieces.panel(width) && !covers) {
            // Flat text over a scene that is neither the garage nor the city: the race editor's. The main menus, the
            // network's and the credits' are written on buildings (seen on 30 Dec 2026: no flat letter in any of them).
            shape = editor_text_shape(menu->screen_left, menu->screen_right, menu->screen_top, menu->screen_bottom, width,
                                      height, menu_narrow * wider);
        } else if (!garage) {
            shape = menu_piece_shape(menu->screen_left, menu->screen_right, menu->screen_top, menu->screen_bottom,
                                     width, menu_narrow, texture != 0, g_menu_pieces, wider, scene_now,
                                     texture && g_frame == g_film_shown_frame ? 1 : kSpread);
        }
        if (shape.factor != 1) n.factor = shape.factor, n.anchor = shape.anchor;
        // The only pattern narrowed: the squares behind LOADING (menu_piece_shape), 20.2 by 18.
        if (shape.factor != 1 && !texture && !scene_now && width == 720 && std::fabs(right - left - 20.2f) < 1 &&
            std::fabs(bottom - top - 18) < 1 &&
            g_menu_pieces.alike(right - left, bottom - top).count >= kPatternAlike) {
            static RendererCopy copies[40];  // read before the next draw
            n.copies = copies;
            loading_square_copies(left, top, shape.factor, [&](float across, float l, float t, float r, float b) {
                if (n.copy_count < static_cast<int>(std::size(copies))) copies[n.copy_count++] = {across, l, t, r, b};
            });
        }
        if (shape.grow != 1) n.factor_y = shape.grow, n.anchor_y = kPanelMiddle * height;
    }
    // Over the HUD on a screen wider than 16:9, the race's texts (its prompts, the countdown, the time and the place)
    // keep the shape they have in 16:9: their pieces, textured and the size of a letter (larger ones near the middle: the
    // countdown's figures), go towards the middle by what the screen adds, all alike so words stay whole. Not in 16:9, where they are the Xbox's. Not a piece whose
    // middle is off the picture: what is parked there, out of sight, came in with them. One across the side does come
    // ("Prepare to Race" ends over it).
    if (wider < 1 && menu && over_shown_scene && (radar_up || !dials.empty() || prompt) && texture != 0 && !radar && !dial &&
        !song_title && n.factor == 1) {  // not one gone towards its side above
        const float across = (menu->screen_left + menu->screen_right) / 2;
        const bool lettered = bottom - top <= 0.15f * height && right - left < width / 4;
        const bool figure = std::fabs(across - width / 2) < width / 10 && bottom - top <= 0.4f * height &&
                            right - left < width / 3;
        if ((lettered || figure) && across > 0 && across < width) n.anchor = width / 2, n.factor = wider;
    }
    if (g_debug_hud < 0) {
        char value[16] = {};
        g_debug_hud = GetEnvironmentVariableA("MC3_DEBUG_HUD", value, sizeof(value)) ? std::atoi(value) : 0;
    }
    // Only the draws near the radar, a dial or the song's title: menus used them all up.
    if (g_debug_hud > 0 && (radar || dial || (top >= 0.68f * height && bottom <= 0.87f * height))) {
        --g_debug_hud;
        log_line("hud: %.0f..%.0f x %.0f..%.0f on %08X (clip %u,%u %ux%u), texture %08X: %s%s%s%s-> %.3f towards %.0f",
                 left, right, top, bottom, surface.color_address, surface.clip_x, surface.clip_y, surface.clip_width,
                 surface.clip_height, texture, over_shown_scene ? "" : "not over a shown scene ", radar ? "radar " : "",
                 dial ? "dial " : "", song_title ? "title " : "", n.factor, n.anchor);
    }
    return n;
}

// With the redrawn HUD (hud_style 2): the side arcs (the special ability's over the radar, the slipstream's and the
// nitrous's beside the dials) smaller, so they end above the radar and the dials instead of under them (asked on 26 Nov
// 2026). With the game's own (0) they keep the game's size and place, as on the Xbox (issue 40). Each is
// a tall track and pieces on its texture around it (its fill rising from its foot, the stored charges beside it): all
// scale alike towards the track's top, so the fill still meets the track.
// shortcut: one track a texture; in split screen the arcs keep their size. Track each player's when that is wanted.
struct SideArc {
    float left = 0, right = 0, top = 0, bottom = 0;
    uint32_t texture = 0;
    ULONGLONG seen = 0;
};
SideArc g_side_arcs[4];  // by the track's texture: one on the left, two on the right
constexpr float kSideArcScale = 0.7f;
// With the game's own HUD, the side arcs a little higher, of the picture's height: the nitrous's ended against the
// gear's dial and the special ability's inside the radar's ring (asked on 5 Dec 2026).
constexpr float kSideArcRaise = 12.0f / 480;
constexpr float kSideArcOut = 0.006f;  // of the width

// Setting film_fill. The game's films (cutscenes, tutorials, rewards) are Bink pictures of 640 by 480, one texture
// (linear X8R8G8B8, 640x480, a new one for each film) on a quad from 40 to 680 across the 720-pixel frame, whatever the
// shape it is shown in: 25 of the 690 pixels the window shows (the outer 1/48 of each side is cut, renderer_d3d11.cpp)
// stay black down each side, a bar of 3.6% of the screen's width at 16:9 (the quad's corners, read from the vertex
// stage's output on 6 Dec 2026). The story films' and the tutorials' own pictures reach their sides (every 24th frame
// of the 106 films on the European disc looked at with ffmpeg's cropdetect). The picture is enlarged from its middle, alike across and down so it keeps the shape the game shows it in, until it
// fills the window's width: the top and bottom lose 3.5% each more than the window cut already. Not in 4:3, where the
// picture is the Xbox's shape and 640 of 720 is what a television showed.
bool film_texture(const TextureStage& stage) {
    return stage.enabled && texture_is_linear(stage.descriptor) && (stage.descriptor.format >> 8 & 0xFF) == 0x1E &&
           stage.descriptor.rect == (640u << 16 | 480u);
}

unsigned g_film_frame = ~0u - 1;  // the last frame a film was enlarged in (setting film_fill)
RendererNarrowing g_film;           // and how

RendererNarrowing film_narrowing(const DrawState& state) {
    RendererNarrowing n;
    static const bool fill = setting_at_start("film_fill") != 0 && setting_at_start("widescreen") != 0;
    if (!film_texture(state.textures[0])) return n;
    g_film_shown_frame = g_frame;
    if (!fill) return n;
    const ShownPicture picture = renderer_shown_picture();
    if (!picture.width || !picture.height) return n;
    const float zoom = picture.surface_width / 640.0f;
    if (zoom <= 1.001f) return n;
    n.factor = n.factor_y = zoom;
    n.anchor = picture.surface_left + picture.surface_width / 2;
    n.anchor_y = picture.surface_top + picture.surface_height / 2;
    g_film_frame = g_frame, g_film = n;
    static uint32_t logged = 0;  // a film's frames come through one texture
    if (state.textures[0].descriptor.address != logged) {
        logged = state.textures[0].descriptor.address;
        log_line("renderer: film at %08X enlarged %.3f times to fill the picture's width (film_fill)", logged, zoom);
    }
    return n;
}

}  // namespace

// The game's two buffers are known as the picture's once each has been shown: the legal screen, the first thing it draws,
// was wide in its first two frames (issue 36).
bool over_picture(const SurfaceState& surface) {
    return renderer_over_shown_scene(surface) || (g_frame < 2 && surface.width >= 640);
}

void hud_begun(uint32_t surface) {
    flat_frame(surface);
    g_dials_surface = surface;
}

// The narrowing for something from `left` to `right` and `top` to `bottom` (pixels) on `surface`; none when it is
// not HUD.
RendererNarrowing renderer_game_narrowing(const SurfaceState& surface, const DrawState& state) {
    const float left = state.screen_left, right = state.screen_right, top = state.screen_top, bottom = state.screen_bottom;
    const uint32_t texture = state.textures[0].enabled ? state.textures[0].descriptor.address : 0;
    // The picture the game reads in it: its surface can be wider (the half-size copy: 384 across, 360 used), and the
    // blurs must not bring in what lies beyond (issue 32: a light band and lines down the right edge).
    const uint32_t rect = state.textures[0].enabled ? state.textures[0].descriptor.rect : 0;
    if (const RendererNarrowing film = film_narrowing(state); film.factor != 1) return film;
    // What the game draws over an enlarged film (the tutorials' subtitles, written on a red band of the film's own picture
    // in its lower part) moves up or down with the film, keeping its size and its narrowing: left in place it sat in the
    // band's upper part. By a draw's middle; a far anchor with a factor near 1 is a shift.
    if (g_frame - g_film_frame <= 1 && texture && left <= right) {
        RendererNarrowing n = aspect_narrowing(surface, left, right, top, bottom, texture, &state);
        const float shift = ((top + bottom) / 2 - g_film.anchor_y) * (g_film.factor_y - 1);
        if (n.factor_y == 1 && std::fabs(shift) > 0.01f) {
            constexpr float factor = 0.999f;
            n.factor_y = factor, n.anchor_y = (top + bottom) / 2 + shift / (1 - factor);
        }
        return n;
    }
    // The headlights' light is counted in shells, a step of light each (issue 31): drawn at the internal resolution
    // their edges are sharp rings on the road. Blurred here, just before the pass that adds the count to the frame
    // (the same test as in renderer_game_draw, which then forgets the surface): this hook runs before the draw's
    // state is bound, which the blur needs.
    if (texture && state.blend_enable && state.blend_source == 0x302 && state.blend_destination == 1 &&
        renderer_surface_shown(surface.color_address)) {
        const auto light = g_light_surfaces.find(texture);
        if (light != g_light_surfaces.end() &&
            !renderer_soften_light(texture, light->second, kHeadlightSoften, rect >> 16, rect & 0xFFFF)) {
            renderer_soften_target(texture, kHeadlightSoftenPlain, rect >> 16, rect & 0xFFFF);
        }
    }
    // The glow of lamps, signs and headlights (issue 32): the game blurs a half-size copy of the bright parts with
    // taps one of its texels apart and adds it to the frame (ONE, ONE), a few times. Above 1x those taps leave a comb
    // of fine lines, a grid over every glow. Blurred once at its own size before the first of those passes.
    if (texture && state.blend_enable && state.blend_source == 1 && state.blend_destination == 1 &&
        g_frame_copies.count(texture) && renderer_surface_shown(surface.color_address) &&
        g_glow_softened.insert(texture).second) {
        renderer_soften_target(texture, kGlowSoften, rect >> 16, rect & 0xFFFF);
    }
    const bool small_arcs = hud_redrawn();
    const ShownPicture picture = renderer_shown_picture();
    if (!texture || left > right || !picture.width || !picture.height || !renderer_over_shown_scene(surface)) {
        return aspect_narrowing(surface, left, right, top, bottom, texture, &state);
    }
    const float width = static_cast<float>(picture.width), height = static_cast<float>(picture.height);
    const ULONGLONG now = GetTickCount64();
    // A track per texture: the right side has two (the slipstream's and the nitrous's), each with its own.
    SideArc* const found = std::find_if(std::begin(g_side_arcs), std::end(g_side_arcs),
                                        [&](const SideArc& arc) { return arc.texture == texture; });
    if (right - left < 0.09f * width && bottom - top > 0.4f * height && (right < 0.2f * width || left > 0.8f * width)) {
        // Its own slot again, or the one seen longest ago.
        SideArc* const slot = found != std::end(g_side_arcs) ? found
                                  : std::min_element(std::begin(g_side_arcs), std::end(g_side_arcs),
                                                     [](const SideArc& a, const SideArc& b) { return a.seen < b.seen; });
        *slot = {left, right, top, bottom, texture, now};
    }
    // 50 to the sides: the nitrous's fill reaches 45 past its track (618..698 beside 609..653).
    const bool piece = found != std::end(g_side_arcs) && now - found->seen < 1000 && left >= found->left - 50 &&
                       right <= found->right + 50 && top >= found->top - 2 && bottom <= found->bottom + 2;
    if (!piece) return aspect_narrowing(surface, left, right, top, bottom, texture, &state);
    const SideArc& side = *found;
    // The pieces are narrowed as their track is, with any HUD: the special ability's short fills at its track's foot are
    // inside the radar's box, and were narrowed towards the left apart from the curve they fill (seen with the game's
    // HUD, 28 Nov 2026).
    RendererNarrowing n = aspect_narrowing(surface, side.left, side.right, side.top, side.bottom, texture);
    if (!small_arcs) {
        if (!hud_enabled()) {
            // A narrowing moves by a factor about an anchor: all but 1, about a far one, is a shift up.
            constexpr float factor = 0.999f;
            n.factor_y = factor, n.anchor_y = -kSideArcRaise * height / (1 - factor);
            // In 16:9 with hud_aspect, the right ones nearer the side again, so the nitrous's ends beside the rev counter,
            // not behind it, as on the Xbox in 4:3, and as far from the side as the special ability's on the left (asked
            // 8 Dec 2026). The same anchor trick across: x moves by `out`.
            if (n.factor < 0.99f && renderer_aspect() <= 1.79f) {
                const float out = side.right < width / 2 ? 0 : kSideArcOut * width;
                n.anchor += out / (1 - n.factor);
            }
        }
        return n;
    }
    // After the scaling: anchor a and factor f, then anchor A and factor k, make one anchor c with the factor f k.
    const float f = kSideArcScale, k = n.factor, a = (side.left + side.right) / 2, A = n.anchor;
    n.anchor = (A * (1 - k) + a * k * (1 - f)) / (1 - f * k);
    n.factor = f * k;
    n.factor_y = f, n.anchor_y = side.top;
    return n;
}

// The radar's clear of the alpha stays where it is while its quads are narrowed towards the left: the strip they
// gained kept the scene's alpha, and the map showed there, outside the ring. So it reaches that far too.
void renderer_game_clear(const SurfaceState& surface, uint32_t channels, int& x0, int& y0, int& x1, int& y1) {
    if (channels) g_light_surfaces.erase(surface.color_address);  // counted again after each clear
    const ShownPicture picture = renderer_shown_picture();
    // In split screen the upper player's radar too, while it shows (from its last frame).
    const bool upper_radar = GetTickCount64() - g_radar_seen[0] < 1000 && y0 >= static_cast<int>(picture.height / 4) &&
                             y1 <= static_cast<int>(picture.height / 2);
    if (channels == 8 && hud_aspect() && picture.width && picture.height && x1 - x0 <= 200 && y1 - y0 <= 200 &&
        x1 <= static_cast<int>(picture.width / 2) && (y0 >= static_cast<int>(picture.height / 2) || upper_radar) &&
        renderer_over_shown_scene(surface)) {
        const float narrow = static_cast<float>(picture.width) / static_cast<float>(picture.height) / renderer_aspect();
        if (narrow < 0.99f) x0 = static_cast<int>(static_cast<float>(x0) * narrow);
    }
}

// A car's livery is one 256x256 paletted picture stretched over the whole car, the only texture of that kind seen
// in the city: close up, at more than 480 lines, its texels show as steps along the stripes.
bool renderer_game_enlarge(const TextureDescriptor& d) {
    return (d.format >> 8 & 0x7F) == 0x0B && (d.format >> 16 & 0xFFF) == 0x881;
}

bool renderer_game_texture(const TextureDescriptor& d, const uint8_t* memory, uint32_t bytes, TextureImage& image) {
    // The livery from the garage's 512x512 picture of it where the disc has one (decal_pages.cpp); what
    // renderer_game_enlarge asks for then starts from that.
    if (renderer_game_enlarge(d) && bytes == 256 * 256) {
        const uint8_t* palette = physical_pointer(d.palette);
        if (palette && physical_pointer(d.palette + 1023) && decal_page_sharp(d.address, memory, palette, image)) return true;
    }
    if (image.width != 128 || image.height != 128 || renderer_texture_hash(memory, bytes) != kButtonAtlas) return false;
    letter_shoulder_buttons(image);
    log_line("renderer: LB and RB drawn on the button symbols at %08X", d.address);
    return true;  // the atlas's own lower levels would keep the plain discs
}

void renderer_game_draw(const SurfaceState& surface, const DrawState& state, float alpha_reference[4]) {
    // Not faded: the pass that adds a 256x256 surface by the frame's alpha (DST_ALPHA, ONE). It is the road's reflections
    // (issue 59), once taken for a motion blur.
    // The speed blur at high speed: the shown frame is shrunk into a surface, blended there with
    // slightly enlarged copies of itself (the streaks), and laid back over the frame by its alpha (SRC_ALPHA,
    // INV_SRC_ALPHA): setting motion_blur scales it. The lights' streaks go through the same surface: their halos
    // are drawn into it, stretched the same way and added to the frame (SRC_ALPHA, ONE): setting light_streaks.
    const bool reads_frame = state.textures[0].enabled && renderer_surface_shown(state.textures[0].descriptor.address);
    const bool draws_frame = renderer_surface_shown(surface.color_address);
    if (reads_frame && !draws_frame) {
        g_frame_copies.insert(surface.color_address);
        g_glow_softened.erase(surface.color_address);   // made again: to blur again
        g_light_surfaces.erase(surface.color_address);  // the light streaks' turn now
    }
    // The headlights' light (issue #20) is counted in the speed blur's surface too, earlier in the frame, and added to
    // the frame the same way as the light streaks (SRC_ALPHA, ONE): it was faded out with them (light_streaks 0, the
    // default). A pass from a surface counted since its clear is the headlights'.
    if (draws_frame && state.blend_enable && state.blend_source == 0x302 && state.blend_destination == 1 &&
        state.textures[0].enabled && g_light_surfaces.erase(state.textures[0].descriptor.address)) {
        alpha_reference[2] = 1 - headlight_gain();  // the shader keeps alpha * (1 - this): a gain above 1
    } else if (draws_frame && state.blend_enable && state.blend_source == 0x302 &&
        (state.blend_destination == 0x303 || state.blend_destination == 1) && state.textures[0].enabled &&
        g_frame_copies.count(state.textures[0].descriptor.address)) {
        const char* key = state.blend_destination == 1 ? "light_streaks" : "motion_blur";
        alpha_reference[2] = 1 - std::clamp(setting(key), 0.0f, 1.0f);
    }
    if (state.blend_enable && (state.blend_equation == 0xF005 || state.blend_equation == 0xF006)) {
        g_light_surfaces[surface.color_address] = surface.zeta_address;
    }
}

void renderer_game_frame_shown() {
    // Only the game's own frames count, not its last picture presented again: every blank under the in-game menu (F1), where
    // the HUD's dials were forgotten and the game's own menu was a new one, not yet in shape, in the first frame after; and
    // ten times a second while a frame takes longer than that (service_present), where the HUD went away until the next one.
    static uint32_t counted = 0;
    const uint32_t shown = nv2a_frames_shown();
    if (shown == counted) return;
    counted = shown;
    ++g_frame;
    ++g_presents_since_menu;
    hud_frame_shown();
}

}  // namespace xport::pc
