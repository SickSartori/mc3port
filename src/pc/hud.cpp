#include "pc/hud.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "imgui.h"
#include "pc/log.h"
#include "pc/renderer_d3d11.h"
#include "pc/settings.h"

namespace xport::pc {
namespace {

constexpr float kPi = 3.14159265f;

// What one frame's draws showed, per player (two in split screen).
struct Dial {
    bool seen = false;
    float left = 0, top = 0, right = 0, bottom = 0;
    float angle = 0;  // the needle, degrees clockwise from straight up
    bool has_needle = false;
    float centre_x() const { return (left + right) / 2; }
    float centre_y() const { return (top + bottom) / 2; }
    float size() const { return bottom - top; }
};
struct Player {
    Dial speed, rpm;
    int slot = 0;  // whose g_nitro and g_gauges are this one's
    int gear = 0;  // 1-6; 0 none seen, -1 reverse, -2 neutral, -3 a cell not known yet
    float slipstream = -1;  // the slipstream turbo's charge, 0 to 1; -1 none seen
    float nitro = -1;    // nitrous bottles left, the burning one's rest as a fraction; -1 none seen (no nitrous)
    int bottles = 1;     // the nitrous bottles the car holds
    float nitro_colour[3] = {};
    std::vector<std::pair<float, float>> damage;  // the damage meter's lit pieces: (degrees clockwise from up around
                                                  // the speedometer, alpha)
};
struct Reading {
    std::vector<Dial> faces;  // in draw order, with their textures
    std::vector<uint32_t> face_textures;
    std::vector<std::pair<float, float>> gears;  // (x, y) of the digit
    std::vector<int> gear_values;
    std::vector<HudBox> gear_circles;
    struct Arc {
        uint32_t texture;
        float left, right, top, bottom, fill_top, fill_bottom;
        bool filled;
    };
    std::vector<Arc> arcs;
    struct Segment {
        float x, y, alpha;
    };
    std::vector<Segment> segments;
    struct Nitro {
        float left, right, bottom, height;
        float colour[3];
    };
    std::vector<Nitro> nitros;
    std::vector<std::pair<uint32_t, float>> early_needles;  // (texture, angle): drawn before their face
};
Reading g_reading;
// The thread that reads the game's draws writes these two, the one that draws reads them.
std::mutex g_players_mutex;
std::vector<Player> g_players;          // the last shown frame's
// And where its dials were: each reading fills the next list and then points at it. Rebuilt in place, one frame in a
// hundred had a piece drawn while the list was empty or half full, and a letter came out narrow (issue 36).
const std::vector<HudBox> g_no_boxes;
std::vector<HudBox> g_box_lists[4];
std::atomic<const std::vector<HudBox>*> g_boxes{&g_no_boxes};
std::set<uint32_t> g_gear_textures;     // seen with a gear digit: their other quads (the circle) are the gear's too
std::set<uint32_t> g_dial_textures;     // seen with a needle: their squares are dial faces
std::set<uint32_t> g_logged_cells;

// Every corner shares its x with another corner and its y with another: not turned.
bool axis_aligned(const HudQuad& q) {
    for (int i = 0; i < 4; ++i) {
        bool same_x = false, same_y = false;
        for (int j = 0; j < 4; ++j) {
            if (j == i) continue;
            same_x |= std::fabs(q.x[i] - q.x[j]) < 0.5f;
            same_y |= std::fabs(q.y[i] - q.y[j]) < 0.5f;
        }
        if (!same_x || !same_y) return false;
    }
    return true;
}

void bounds(const HudQuad& q, float& left, float& top, float& right, float& bottom) {
    left = *std::min_element(q.x, q.x + 4), right = *std::max_element(q.x, q.x + 4);
    top = *std::min_element(q.y, q.y + 4), bottom = *std::max_element(q.y, q.y + 4);
}

// The gear digit's cell in the game's atlas (texture coordinates of its top left corner) to the gear. Read from
// race frames; a cell not in the table is logged once.
int gear_of_cell(float u, float v) {
    struct Cell {
        float u, v;
        int gear;
    };
    // Reverse and neutral sit before 1 and 2 in their row (seen in play, not yet matched with a picture).
    static const Cell kCells[] = {{0.336f, 0.852f, -1}, {0.5f, 0.852f, -2},  {0.664f, 0.852f, 1}, {0.828f, 0.852f, 2},
                                  {0.336f, 0.703f, 3},  {0.5f, 0.703f, 4},   {0.664f, 0.703f, 5}, {0.828f, 0.703f, 6}};
    for (const Cell& c : kCells) {
        if (std::fabs(c.u - u) < 0.02f && std::fabs(c.v - v) < 0.02f) return c.gear;
    }
    const uint32_t key = static_cast<uint32_t>(u * 1000) << 16 | static_cast<uint32_t>(v * 1000);
    if (g_logged_cells.insert(key).second) log_line("hud: gear digit cell %.3f %.3f not known yet", u, v);
    return -3;
}

// The nitrous gauge: one quad up and to the right of the speedometer (77,-47 and 80 x 40 on a face of 108), whose top
// comes down as the nitrous burns, to a height of 0, still drawn. Only a car with nitrous has it. Its height says
// what is left, not what the car can hold: both come from the game's gauge itself (hud_nitro).
constexpr float kNitroLeft = 77.0f / 108, kNitroBottom = -7.0f / 108, kNitroWidth = 80.0f / 108, kNitroHeight = 40.0f / 108;
struct NitroState {
    std::atomic<int> bottles{0};
    std::atomic<float> left{0};
};
NitroState g_nitro[2];  // by the game's player
// The car's speed and revs, from the game itself (hud_speed, hud_revs): its needles say them on dials whose end changes
// with the car. Read from the angle, as on one dial for all, the speed was 8% low, and 36% in a car on the 250 mph one.
struct Gauges {
    std::atomic<float> mph{0}, dial_end{175}, rpm{0}, most_rpm{7000};
    std::atomic<int> drawn{-1000};  // the frame (g_frames) the game last drew the speedometer in
};
Gauges g_gauges[2];
std::atomic<int> g_frames{0};  // the game's frames shown
std::atomic<int> g_last_gauges{0};  // the one just written: the only one there is without split screen
// The HUD colour the player chose in the garage: the game tints only the nitrous gauge (and the radar's ring) with it,
// so it is read there and kept for cars without nitrous. Orange until one is seen, the game's default.
float g_hud_colour[3] = {1.0f, 0.54f, 0.0f};
uint32_t g_nitro_texture = 0;    // its texture: for the log, other pieces on it

// The special ability (Zone, Agro or Roar): a tall track over the radar (43 x 221 at 58,131 of 720 x 480, alpha 0.3)
// and then its fill on the same columns, in the HUD's colour, rising from the track's foot as the ability charges
// (height 0 when empty). Both are on the texture of the slipstream's track. Read apart from the dials: they are in the
// left half. A full arc empties into a short mark beside its foot, a stored charge: those stay the game's.
// shortcut: one player only; in split screen the game's own arcs stay. Read them per player when that is wanted.
struct Special {
    float left = 0, top = 0, right = 0, bottom = 0;  // the track, surface pixels
    float charge = 0;                                 // 0 to 1
    int stacks = 0;                                   // charges stored, ready to use
    int fills = 0;                                    // fills drawn since the track
    int presents_since = 1000;                        // since the track was last drawn
};
Special g_special;
uint32_t g_gauge_texture = 0;  // the tracks' texture, known from the slipstream's

// The radar's ring: one quad of the radar's texture (its lower right quarter: the dark disc, the ring and the tab with
// the N), about 127 x 127 in the lower left, before the map and the icons (86 x 86 in split screen). The game's stays
// (its dark disc is under the map); the new HUD draws its own ring over its ring and tab.
struct Radar {
    float x = 0, y = 0, side = 0;  // centre and side of the quad (it turns with the map: north is up on it)
    float north_x = 0, north_y = -1;  // towards its tab
    int presents_since = 1000;
};
Radar g_radars[2];  // [1] the lower one (the only one with one player), [0] the upper player's in split screen

// One frame's reading, complete: its players replace the last ones (a reading without a speedometer and its needle,
// a frame cut short, changes nothing).
void publish(Reading& r) {
    // Players: one per speedometer (the larger faces with a needle), each taking the nearest of the rest.
    std::vector<Player> players;
    float largest = 0;
    for (const Dial& face : r.faces) {
        if (face.has_needle) largest = std::max(largest, face.size());
    }
    for (const Dial& face : r.faces) {
        if (face.has_needle && face.size() > largest * 0.8f) {
            Player p;
            p.speed = face;
            players.push_back(p);
        }
    }
    const auto nearest = [&](float x, float y) -> Player* {
        Player* best = nullptr;
        float best_distance = 1e9f;
        for (Player& p : players) {
            const float d = std::hypot(p.speed.centre_x() - x, p.speed.centre_y() - y);
            if (d < best_distance) best_distance = d, best = &p;
        }
        return best;
    };
    // In split screen the upper speedometer is the game's first player's.
    if (players.size() == 2) players[players[0].speed.top > players[1].speed.top ? 0 : 1].slot = 1;
    for (const Dial& face : r.faces) {
        if (!face.has_needle || face.size() > largest * 0.8f) continue;
        if (Player* p = nearest(face.centre_x(), face.centre_y())) p->rpm = face;
    }
    for (size_t i = 0; i < r.gears.size(); ++i) {
        if (Player* p = nearest(r.gears[i].first, r.gears[i].second)) p->gear = r.gear_values[i];
    }
    for (const Reading::Arc& arc : r.arcs) {
        if (Player* p = nearest((arc.left + arc.right) / 2, arc.bottom)) {
            const float span = std::max(1.0f, arc.fill_bottom - arc.top);
            p->slipstream = arc.filled ? std::clamp((arc.fill_bottom - arc.fill_top) / span, 0.0f, 1.0f) : 0;
        }
    }
    for (const Reading::Segment& s : r.segments) {
        if (Player* p = nearest(s.x, s.y)) {
            const float degrees = std::atan2(s.x - p->speed.centre_x(), p->speed.centre_y() - s.y) * 180 / kPi;
            p->damage.push_back({degrees < 0 ? degrees + 360 : degrees, s.alpha});
        }
    }
    for (const Reading::Nitro& nitro : r.nitros) {
        if (Player* p = nearest((nitro.left + nitro.right) / 2, nitro.bottom)) {
            const NitroState& state = g_nitro[p->slot];
            p->bottles = std::max(1, state.bottles.load());
            p->nitro = state.left.load();
            std::copy(nitro.colour, nitro.colour + 3, p->nitro_colour);
            std::copy(nitro.colour, nitro.colour + 3, g_hud_colour);
        }
    }
    // A reading whose largest dial is much smaller than the last speedometer missed the speedometer (its rev
    // counter would pass for one): the last reading stays.
    const bool smaller = !g_players.empty() && largest < g_players.front().speed.size() * 0.8f;
    // For a report: the first readings that change what is shown in an unusual way (none at all, a smaller dial,
    // another place), with what they held.
    static int reports = 40;
    const bool moved = !players.empty() && !g_players.empty() &&
                       (std::fabs(players.front().speed.left - g_players.front().speed.left) > 2 ||
                        std::fabs(players.front().speed.top - g_players.front().speed.top) > 2);
    if (reports > 0 && (players.empty() || smaller || moved || players.size() != g_players.size())) {
        --reports;
        log_line("hud: reading of %zu faces, %zu arcs, %zu segments, %zu gears: %zu players%s%s (speedometer %.0f,%.0f "
                 "size %.0f)", r.faces.size(), r.arcs.size(), r.segments.size(), r.gears.size(), players.size(),
                 smaller ? ", smaller, left out" : "", moved ? ", moved" : "",
                 players.empty() ? 0.0f : players.front().speed.left,
                 players.empty() ? 0.0f : players.front().speed.top,
                 largest);
    }
    if (!players.empty() && !smaller) {
        {
            std::lock_guard<std::mutex> lock(g_players_mutex);
            g_players = std::move(players);
        }
        static unsigned list = 0;
        std::vector<HudBox>& boxes = g_box_lists[++list % std::size(g_box_lists)];
        boxes.clear();
        for (const Dial& face : r.faces) {
            if (face.has_needle) boxes.push_back({face.left, face.top, face.right, face.bottom});
        }
        boxes.insert(boxes.end(), r.gear_circles.begin(), r.gear_circles.end());
        for (const Reading::Arc& arc : r.arcs) boxes.push_back({arc.left, arc.top, arc.right, arc.bottom, true});
        for (const Reading::Nitro& nitro : r.nitros) {
            boxes.push_back({nitro.left, nitro.bottom - largest * kNitroHeight, nitro.right, nitro.bottom});
        }
        if (!r.segments.empty()) {
            HudBox bar{1e9f, 1e9f, -1e9f, -1e9f};
            for (const Reading::Segment& s : r.segments) {
                bar = {std::min(bar.left, s.x - 12), std::min(bar.top, s.y - 12), std::max(bar.right, s.x + 12),
                       std::max(bar.bottom, s.y + 12)};
            }
            boxes.push_back(bar);
        }
        g_boxes = &boxes;
    }
    // A needle drawn before its face belongs to the frame that face starts.
    std::vector<std::pair<uint32_t, float>> early = std::move(r.early_needles);
    r = Reading{};
    r.early_needles = std::move(early);
}

// The game draws its HUD again: the same piece in the same place as one already read starts the next frame.
bool starts_next_frame(const Reading& r, uint32_t texture, float left, float top) {
    for (size_t i = 0; i < r.faces.size(); ++i) {
        if (r.face_textures[i] == texture && std::fabs(r.faces[i].left - left) < 1 &&
            std::fabs(r.faces[i].top - top) < 1) {
            return true;
        }
    }
    for (const Reading::Arc& arc : r.arcs) {
        if (arc.texture == texture && std::fabs(arc.left - left) < 1 && std::fabs(arc.top - top) < 1) return true;
    }
    return false;
}

int g_presents_without = 0;  // presents since the last dial was read
// What the game has not drawn for this many frames is no longer drawn here either: a pause or a menu took it away.
// A frame or two without them are allowed for (one seen as a drive starts); what was read is forgotten much later
// (hud_frame_shown), so a frame cut short loses nothing.
constexpr int kGoneAfter = 3;

// The game has begun to draw its dials and none is read yet: a race's first frame, or the first after a pause. What
// tells its pieces apart is learnt in that frame, so it showed the game's own dials for one frame.
bool dials_starting() {
    return g_players.empty() && g_frames - std::max(g_gauges[0].drawn.load(), g_gauges[1].drawn.load()) <= kGoneAfter;
}

}  // namespace

// hud_style 0 and 1 and hud_aspect apply at once: read once a frame (hud_settings_refresh), not at every draw.
// The style's replacement pictures (hud_mc3port's radar, hud_redrawn) follow it too, at the next frame shown; hud_style
// 2's narrower side arcs still need a restart (renderer_game.cpp).
std::atomic<int> g_live_hud_style{-1};
std::atomic<bool> g_live_hud_aspect{false};

const char* hud_replacement_folder(int style) { return style == 2 ? "hud_redrawn" : style == 1 ? "hud_mc3port" : ""; }

void hud_settings_refresh() {
    const int style = static_cast<int>(setting("hud_style"));
    static std::atomic<int> folder_style{static_cast<int>(setting_at_start("hud_style"))};  // nv2a.cpp set its folder
    if (folder_style.exchange(style) != style) renderer_replacement_folder(hud_replacement_folder(style));
    g_live_hud_style = style;
    g_live_hud_aspect = setting("hud_aspect") != 0;
}

bool hud_enabled() {
    if (g_live_hud_style < 0) hud_settings_refresh();
    return g_live_hud_style == 1;
}

bool hud_redrawn() {
    if (g_live_hud_style < 0) hud_settings_refresh();
    return g_live_hud_style == 2;
}

bool hud_aspect_on() {
    if (g_live_hud_style < 0) hud_settings_refresh();
    return g_live_hud_aspect;
}

bool hud_reading() {
    static const bool widescreen = setting_at_start("widescreen") != 0;  // asked on every draw: no lookup by name
    return hud_enabled() || (widescreen && hud_aspect_on());
}

// None once the game has stopped drawing its dials: kept until the reading was forgotten, they narrowed what the map
// or a menu drew in their place for 30 frames (issue 36: the OK button and the words low on the right).
const std::vector<HudBox>& hud_boxes() {
    return g_presents_without < kGoneAfter ? *g_boxes.load() : g_no_boxes;
}

bool hud_take_quad(const HudQuad& q) {
    if (!hud_reading()) return false;
    const bool hide = hud_enabled();
    float left, top, right, bottom;
    bounds(q, left, top, right, bottom);
    const float width = right - left, height = bottom - top;
    const float u0 = std::min({q.u[0], q.u[1], q.u[2], q.u[3]}), v0 = std::min({q.v[0], q.v[1], q.v[2], q.v[3]});
    const float u1 = std::max({q.u[0], q.u[1], q.u[2], q.u[3]}), v1 = std::max({q.v[0], q.v[1], q.v[2], q.v[3]});
    const bool aligned = axis_aligned(q);
    Reading& r = g_reading;
    const bool starting = hide && dials_starting();

    if (q.left_half) {
        const float side = std::hypot(q.x[1] - q.x[0], q.y[1] - q.y[0]);
        const bool split = g_players.size() == 2;
        if (hide && !q.program && (g_players.size() == 1 || split) && side > (split ? 60 : 90) && side < 170 &&
            std::fabs(u0 - 0.5f) < 0.02f && std::fabs(v0 - 0.5f) < 0.02f && std::fabs(u1 - 1) < 0.02f &&
            std::fabs(v1 - 1) < 0.02f) {
            // Turned or not: the centre is the corners' middle, the tab is on the side of the larger v (seen in play).
            float cx = 0, cy = 0, nx = 0, ny = 0;
            int on_top = 0;
            for (int i = 0; i < 4; ++i) {
                cx += q.x[i] / 4, cy += q.y[i] / 4;
                if (q.v[i] > (v0 + v1) / 2) nx += q.x[i], ny += q.y[i], ++on_top;
            }
            if (on_top == 2) {
                const float dx = nx / 2 - cx, dy = ny / 2 - cy, length = std::max(std::hypot(dx, dy), 1e-3f);
                const ShownPicture pic = renderer_shown_picture();
                Radar& radar = g_radars[split && cy < pic.surface_height / 2 + pic.surface_top ? 0 : 1];
                radar.x = cx, radar.y = cy, radar.side = side;
                radar.north_x = dx / length, radar.north_y = dy / length;
                radar.presents_since = 0;
            }
            return false;
        }
        if (!hide || !q.program || !aligned || !g_gauge_texture || q.texture != g_gauge_texture || width < 20) return false;
        if (g_players.size() != 1) return starting;
        if (q.colour[3] < 0.6f && height > 3 * width) {
            // The track, twice a frame; after the first, two fills from its foot (seen in a drive, 28 Nov 2026): the
            // charge, growing as the car goes and falling back, then the charges stored, 45 of the track's 212 pixels
            // each (one seen). Both are drawn with a height of 0 when empty.
            g_special.left = left, g_special.top = top, g_special.right = right, g_special.bottom = bottom;
            g_special.presents_since = 0;
            g_special.fills = 0;
            return true;
        }
        if (g_special.presents_since == 0 && std::fabs(left - g_special.left) < 1 &&
            std::fabs(right - g_special.right) < 1) {
            const float full = std::max(bottom - g_special.top, 1.0f);
            if (g_special.fills++ == 0) {
                g_special.charge = std::clamp(height / full, 0.0f, 1.0f);
                std::copy(q.colour, q.colour + 3, g_hud_colour);
            } else {
                g_special.stacks = static_cast<int>(std::lround(height / (full * 45 / 212)));
            }
            return true;
        }
        return false;
    }
    if (q.program && aligned) {
        // The slipstream turbo (charged behind an opponent, used with the nitrous button): a tall track right of the
        // dials, then its fill on the same texture and columns (height 0 when empty).
        // The fill comes first here: once the charge passes a third it is tall too, and was read as a new track
        // starting the next frame, so a charged slipstream showed as empty.
        if (!r.arcs.empty()) {
            Reading::Arc& arc = r.arcs.back();
            if (arc.texture == q.texture && std::fabs(arc.left - left) < 1 && std::fabs(arc.right - right) < 1 &&
                !arc.filled) {
                arc.fill_top = top, arc.fill_bottom = bottom, arc.filled = true;
                return hide;
            }
        }
        if (starts_next_frame(r, q.texture, left, top)) publish(r);
        // The nitrous: known by its place beside the speedometer, which this frame has not drawn yet.
        if (starting && g_gauge_texture && q.texture == g_gauge_texture && height <= 3 * width) return true;
        for (const Player& p : g_players) {
            const float size = p.speed.size();
            if (std::fabs(left - p.speed.left - kNitroLeft * size) < 0.05f * size &&
                std::fabs(bottom - p.speed.top - kNitroBottom * size) < 0.05f * size &&
                std::fabs(width - kNitroWidth * size) < 0.05f * size) {
                g_nitro_texture = q.texture;
                r.nitros.push_back({left, right, bottom, height, {q.colour[0], q.colour[1], q.colour[2]}});
                return hide;
            }
        }
        if (height > 3 * width && width >= 20) {
            r.arcs.push_back({q.texture, left, right, top, bottom, bottom, bottom, false});
            g_gauge_texture = q.texture;
            g_presents_without = 0;
            return hide;
        }
        // shortcut: only the one gauge piece is known, from a car with little nitrous. Upgraded cars may draw others:
        // they stay where the game puts them, and their first shapes go to the log to be recognised.
        if (q.texture == g_nitro_texture && !g_players.empty()) {
            static int reports = 12;
            if (reports > 0) {
                --reports;
                const Dial& speed = g_players.front().speed;
                log_line("hud: another piece on the nitrous texture: %.0fx%.0f at %.0f,%.0f, colour %.2f %.2f %.2f, uv %.3f,%.3f-%.3f,%.3f",
                         width, height, left - speed.left, top - speed.top, q.colour[0], q.colour[1], q.colour[2], u0, v0, u1, v1);
            }
        }
        // The gear: its digit, one cell of an atlas (0.164 x 0.148 of the texture), inside the circle just drawn on
        // the same texture. Without the circle it is a letter of some text, not the gear.
        if (std::fabs(u1 - u0 - 0.164f) < 0.01f && std::fabs(v1 - v0 - 0.148f) < 0.01f && q.colour[3] > 0.9f &&
            !r.faces.empty() && r.face_textures.back() == q.texture) {
            const Dial& circle = r.faces.back();
            const float x = (left + right) / 2, y = (top + bottom) / 2;
            if (x > circle.left && x < circle.right && y > circle.top && y < circle.bottom) {
                g_gear_textures.insert(q.texture);
                r.gear_circles.push_back({circle.left, circle.top, circle.right, circle.bottom});
                r.faces.pop_back();
                r.face_textures.pop_back();
                r.gears.push_back({x, y});
                r.gear_values.push_back(gear_of_cell(u0, v0));
                return hide;
            }
        }
        // A dial's face (or the gear's circle): a square; a needle follows on the same texture (or the digit).
        // Left out once a needle or a digit has shown what the texture is (from the next frame), so that no other
        // square goes missing.
        // At least 30 across; 20 in split screen, where the gear's circle is 24 (seen 2 Dec 2026).
        // In the first frame they are told by their place in the texture: the letters beside them are as square. The faces
        // fill its upper left corner (0.844 of it the speedometer's, 0.625 the rev counter's), the gear's circle starts at
        // 0.016,0.648.
        const bool first = starting && ((u0 < 0.002f && v0 < 0.002f && u1 > 0.6f && u1 < 0.9f && std::fabs(u1 - v1) < 0.01f) ||
                                        (std::fabs(u0 - 0.016f) < 0.004f && std::fabs(v0 - 0.648f) < 0.004f));
        if (std::fabs(width - height) < 0.12f * std::max(width, height) && width >= (g_players.size() == 2 || first ? 20 : 30)) {
            Dial face;
            face.seen = true, face.left = left, face.top = top, face.right = right, face.bottom = bottom;
            for (size_t i = 0; i < r.early_needles.size(); ++i) {
                if (r.early_needles[i].first == q.texture) {
                    face.angle = r.early_needles[i].second, face.has_needle = true;
                    r.early_needles.erase(r.early_needles.begin() + static_cast<std::ptrdiff_t>(i));
                    break;
                }
            }
            r.faces.push_back(face);
            r.face_textures.push_back(q.texture);
            return hide && (first || g_dial_textures.count(q.texture) != 0 || g_gear_textures.count(q.texture) != 0);
        }
        return false;
    }
    if (!q.program) {
        // A needle: a quad on a face's texture, turned (or not: straight up, it is not). Its direction, from the end
        // with the lower texture coordinate to the other, in surface pixels (the game turns it there). The game
        // draws it after its face, or in some frames before: then it waits for the face (and is left out once the
        // texture is known).
        const auto direction = [&] {
            float tip_x = 0, tip_y = 0, tail_x = 0, tail_y = 0;
            const float middle = (v0 + v1) / 2;
            for (int k = 0; k < 4; ++k) {
                if (q.v[k] > middle) {
                    tip_x += q.x[k] / 2, tip_y += q.y[k] / 2;
                } else {
                    tail_x += q.x[k] / 2, tail_y += q.y[k] / 2;
                }
            }
            return std::atan2(tip_x - tail_x, tail_y - tip_y) * 180 / kPi;
        };
        for (size_t i = r.faces.size(); i-- > 0;) {
            if (r.face_textures[i] != q.texture || r.faces[i].has_needle) continue;
            r.faces[i].angle = direction();
            r.faces[i].has_needle = true;
            g_dial_textures.insert(q.texture);
            g_presents_without = 0;
            return hide;
        }
        if (g_dial_textures.count(q.texture)) {
            r.early_needles.push_back({q.texture, direction()});
            g_presents_without = 0;
            return hide;
        }
    }
    if (!q.program && q.colour[0] > 0.6f && q.colour[1] < 0.2f && q.colour[2] < 0.2f && width < 40 && height < 40) {
        // The damage meter: eleven red pieces around a speedometer already read, about 23 degrees apart from its foot
        // clockwise, always drawn; lit ones (alpha above 0) from the foot, one more with heavy hits (seen in a race
        // steered into walls; a small red letter elsewhere stays). Drawn again on the port's speedometer.
        const float x = (left + right) / 2, y = (top + bottom) / 2;
        const bool near_speedometer = std::any_of(g_players.begin(), g_players.end(), [&](const Player& p) {
            return std::hypot(p.speed.centre_x() - x, p.speed.centre_y() - y) < p.speed.size() * 0.75f;
        });
        if (!near_speedometer) return false;
        r.segments.push_back({x, y, q.colour[3]});  // all eleven: the unlit ones (alpha 0) show the meter's length
        return hide;
    }
    return false;
}

void hud_nitro(uint32_t player, int bottles, float left) {
    if (player >= 2) return;
    g_nitro[player].bottles = std::clamp(bottles, 0, 5);
    g_nitro[player].left = std::clamp(left, 0.0f, 5.0f);
}

void hud_speed(uint32_t player, float mph, float dial_end) {
    Gauges& gauges = g_gauges[player & 1];
    gauges.mph = std::max(mph, 0.0f), gauges.dial_end = dial_end;
    gauges.drawn = g_frames.load();
    g_last_gauges = player & 1;
}

void hud_revs(uint32_t player, float rpm, float most) {
    Gauges& gauges = g_gauges[player & 1];
    gauges.rpm = std::max(rpm, 0.0f), gauges.most_rpm = most;
}

void hud_frame_shown() {
    ++g_frames;
    if (g_special.presents_since < 1000) ++g_special.presents_since;
    for (Radar& radar : g_radars) {
        if (radar.presents_since < 1000) ++radar.presents_since;
    }
    // A menu or a loading screen: no dials for a while.
    if (hud_reading() && ++g_presents_without > 30 && !g_players.empty()) {
        {
            std::lock_guard<std::mutex> lock(g_players_mutex);
            g_players.clear();
        }
        g_boxes = &g_no_boxes;
        g_special = Special{};
        log_line("hud: no dials for 30 presents, the HUD is hidden");
    }
}

namespace {

ImU32 colour(int r, int g, int b, float a = 1) {
    return IM_COL32(r, g, b, static_cast<int>(std::clamp(a, 0.0f, 1.0f) * 255));
}

ImVec2 polar(ImVec2 c, float radius, float degrees) {
    const float a = degrees * kPi / 180;
    return ImVec2(c.x + std::sin(a) * radius, c.y - std::cos(a) * radius);
}

void arc(ImDrawList* list, ImVec2 c, float radius, float from, float to, ImU32 col, float thickness) {
    if (to <= from) return;
    const int segments = std::max(4, static_cast<int>((to - from) / 4));
    // ImGui's angles: 0 = right, clockwise; ours: 0 = up, clockwise.
    list->PathArcTo(c, radius, (from - 90) * kPi / 180, (to - 90) * kPi / 180, segments);
    list->PathStroke(col, ImDrawFlags_None, thickness);
}

void centred_text(ImDrawList* list, ImFont* font, float size, ImVec2 centre, ImU32 col, const char* text) {
    const ImVec2 extent = font->CalcTextSizeA(size, FLT_MAX, 0, text);
    list->AddText(font, size, ImVec2(centre.x - extent.x / 2, centre.y - extent.y / 2), col, text);
}

// One round dial of style A: face, ticks and numbers over 270 degrees, the value's arc, an optional red zone, the
// needle and its cap. `s` is the design's scale (1 = 720 lines).
void dial(ImDrawList* list, const HudFonts& fonts, ImVec2 c, float radius, float s, float value, float maximum,
          float step, float major_every, float red_from, ImU32 accent, bool large) {
    list->AddCircleFilled(c, radius, colour(11, 11, 13), 64);
    list->AddCircleFilled(c, radius * 0.97f, colour(20, 21, 24), 64);
    list->AddCircleFilled(ImVec2(c.x, c.y - radius * 0.18f), radius * 0.62f, colour(43, 44, 49, 0.35f), 64);
    list->AddCircle(c, radius, colour(255, 255, 255, 0.18f), 64, 2 * s);
    const float fraction = std::clamp(value / maximum, 0.0f, 1.0f);
    const float ring = radius - (large ? 9 : 5) * s, ring_width = (large ? 6 : 4) * s;
    const float value_angle = -135 + 270 * fraction;
    const float red_angle = red_from > 0 ? -135 + 270 * red_from / maximum : 135;
    arc(list, c, ring, -135, value_angle, accent, ring_width);
    arc(list, c, ring, value_angle, red_angle, colour(255, 255, 255, 0.10f), ring_width);
    if (red_from > 0) arc(list, c, ring, std::max(value_angle, red_angle), 135, colour(232, 57, 47), ring_width);
    const float inset = (large ? 12 : 7) * s;
    for (float v = 0; v <= maximum + 1e-3f; v += step) {
        const float a = -135 + 270 * v / maximum;
        const bool major = std::fabs(v / major_every - std::round(v / major_every)) < 1e-3f;
        const float length = (major ? (large ? 14 : 8) : (large ? 7 : 4)) * s;
        list->AddLine(polar(c, radius - inset, a), polar(c, radius - inset - length, a),
                      major ? colour(242, 242, 242) : colour(255, 255, 255, 0.5f),
                      (major ? 3 : 2) * s * (large ? 1 : 0.8f));
        if (major) {
            char label[8];
            std::snprintf(label, sizeof(label), "%.0f", v);
            const float label_radius = radius - (large ? 40 : 24) * s;
            centred_text(list, fonts.numbers, (large ? 17 : 11) * s, polar(c, label_radius, a), colour(244, 244, 244),
                         label);
        }
    }
    const float needle = (large ? 110 : 50) * s * radius / (large ? 118 * s : 54 * s);
    const ImVec2 tip = polar(c, needle * 0.92f, value_angle), tail = polar(c, needle * 0.12f, value_angle + 180);
    list->AddLine(tail, tip, (accent & 0x00FFFFFF) | 0x50000000, (large ? 10 : 7) * s);
    list->AddLine(tail, tip, accent, (large ? 4 : 3) * s);
    list->AddCircleFilled(c, (large ? 13 : 7) * s, colour(17, 17, 17), 32);
    list->AddCircle(c, (large ? 13 : 7) * s, accent, 32, (large ? 3 : 2) * s);
}

}  // namespace

// The song's title, set by the game on a song change (hle_patches.cpp), shown for a few seconds.
std::mutex g_song_mutex;
std::string g_song_text;
ULONGLONG g_song_at = 0;
// A split screen race sets its first title as "Player 1 press START" comes up, which stays for as long as the players
// take. The game keeps the title for the race (seen 17 s later), so it waits here too, for the race's dials.
bool g_song_waits = false;
constexpr ULONGLONG kSongShown = 6000;

// How long the title has been up, with g_song_mutex held; kSongShown while it waits.
ULONGLONG song_title_age() {
    if (g_song_waits) {
        if (g_boxes.load() == &g_no_boxes) return kSongShown;
        g_song_waits = false;
        g_song_at = GetTickCount64();
    }
    return GetTickCount64() - g_song_at;
}

// The title in a dark band low between the radar and the dials: the song in white (without its quotes), the rest
// (the artist's line) smaller in the HUD's colour. With no dials too (the camera before a race). Only with mc3port's
// HUD: with the game's the game writes it (hle_patches.cpp).
void draw_song_title(ImDrawList* list, const HudFonts& fonts, const ShownPicture& pic, ImU32 accent) {
    constexpr ULONGLONG kFade = 400;
    std::string text;
    ULONGLONG age;
    {
        std::lock_guard<std::mutex> lock(g_song_mutex);
        age = song_title_age();
        if (g_song_text.empty() || age >= kSongShown) return;
        text = g_song_text;
    }
    const float fade = std::min({1.0f, age / static_cast<float>(kFade), (kSongShown - age) / static_cast<float>(kFade)});
    const size_t line_end = text.find('\n');
    std::string song = text.substr(0, line_end);
    if (song.size() > 2 && song.front() == '"' && song.back() == '"') song = song.substr(1, song.size() - 2);
    const std::string rest = line_end == std::string::npos ? "" : text.substr(line_end + 1);
    const float s = pic.window_height / 720.0f, song_size = 24 * s, rest_size = 16 * s;
    const ImVec2 song_extent = fonts.numbers->CalcTextSizeA(song_size, FLT_MAX, 0, song.c_str());
    const ImVec2 rest_extent = rest.empty() ? ImVec2(0, 0) : fonts.labels->CalcTextSizeA(rest_size, FLT_MAX, 0, rest.c_str());
    const float width = std::max(song_extent.x, rest_extent.x) + 44 * s;
    const float height = song_extent.y + rest_extent.y + (rest.empty() ? 14 : 18) * s;
    const ImVec2 centre(pic.window_left + pic.window_width / 2, pic.window_top + pic.window_height * 0.855f);  // low, clear of the car, above the game's rear-view mirror (from 0.91)
    const ImVec2 a(centre.x - width / 2, centre.y - height / 2), b(centre.x + width / 2, centre.y + height / 2);
    const auto faded = [fade](ImU32 c) {
        const ImU32 alpha = static_cast<ImU32>((c >> IM_COL32_A_SHIFT & 0xFF) * fade);
        return (c & ~IM_COL32_A_MASK) | alpha << IM_COL32_A_SHIFT;
    };
    list->AddRectFilled(a, b, faded(colour(11, 11, 13, 0.8f)), 6 * s);
    list->AddRectFilled(ImVec2(a.x, a.y + 6 * s), ImVec2(a.x + 4 * s, b.y - 6 * s), faded(accent));
    float y = a.y + 7 * s;
    list->AddText(fonts.numbers, song_size, ImVec2(centre.x - song_extent.x / 2 + 2 * s, y), faded(colour(244, 244, 244)),
                  song.c_str());
    y += song_extent.y + 4 * s;
    if (!rest.empty()) {
        list->AddText(fonts.labels, rest_size, ImVec2(centre.x - rest_extent.x / 2 + 2 * s, y), faded(accent), rest.c_str());
    }
}

void hud_song_title(const char* text) {
    std::lock_guard<std::mutex> lock(g_song_mutex);
    g_song_text = text ? text : "";
    g_song_at = GetTickCount64();
    // Both players' dials are drawn once, just before those screens; a race of one player's comes long after a split one.
    g_song_waits = g_boxes.load() == &g_no_boxes && g_frames - g_gauges[1].drawn <= 60;
    log_line("hud: song title \"%s\"", g_song_text.c_str());
}

bool hud_song_title_shown() {
    std::lock_guard<std::mutex> lock(g_song_mutex);
    return !g_song_text.empty() && song_title_age() < kSongShown;
}

// The special ability's arc round the radar, in degrees clockwise from up, and its mark; the nitrous's on the
// speedometer is its mirror image.
constexpr float kSpecialTop = 30, kSpecialBottom = 150, kSpecialMark = kSpecialTop - 14;

void hud_draw(ImDrawList* list, const HudFonts& fonts) {
    const ShownPicture pic = renderer_shown_picture();
    if (pic.surface_width <= 0 || pic.window_width <= 0) return;
    if (!hud_enabled()) return;  // with the game's HUDs the game writes the title itself
    draw_song_title(list, fonts, pic, colour(static_cast<int>(std::clamp(g_hud_colour[0], 0.0f, 1.0f) * 255),
                                             static_cast<int>(std::clamp(g_hud_colour[1], 0.0f, 1.0f) * 255),
                                             static_cast<int>(std::clamp(g_hud_colour[2], 0.0f, 1.0f) * 255)));
    std::vector<Player> players;  // a copy: the next frame's reading replaces them meanwhile
    {
        std::lock_guard<std::mutex> lock(g_players_mutex);
        players = g_players;
    }
    if (players.empty() || g_presents_without >= kGoneAfter) return;
    const float scale_x = pic.window_width / pic.surface_width, scale_y = pic.window_height / pic.surface_height;
    // Where a surface pixel shows: with hud_aspect the game's HUD is narrowed towards the right (renderer_d3d11.cpp).
    const float full_width = pic.surface_width + 2 * pic.surface_left;
    const float full_height = pic.surface_height + 2 * pic.surface_top;
    const float narrow =
        setting_at_start("hud_aspect") != 0 ? std::min(1.0f, full_width / full_height / renderer_aspect()) : 1;
    const auto to_window = [&](float x, float y) {
        x = full_width - (full_width - x) * narrow;
        return ImVec2(pic.window_left + (x - pic.surface_left) * scale_x,
                      pic.window_top + (y - pic.surface_top) * scale_y);
    };
    const bool kmh = setting("hud_units") != 0;
    const auto channel = [](float c) { return static_cast<int>(std::clamp(c, 0.0f, 1.0f) * 255); };
    const int red = channel(g_hud_colour[0]), green = channel(g_hud_colour[1]), blue = channel(g_hud_colour[2]);
    const ImU32 accent = colour(red, green, blue);
    // Layout B (chosen 28 Nov 2026): the radar's ring and the speedometer the same size, at the same height and the
    // same distance from their sides; every meter on a ring of its own. Nitrous and slipstream on fixed sectors of
    // the speedometer's outer ring, the damage on a ring of its own inside it, the special ability around the radar.
    float radar_r = 0;
    ImVec2 radar_c;
    // Each radar's; radar_c and radar_r stay the lower one's, the only one with one player (the special ability's
    // arc and the speedometer's place are measured from it).
    for (const Radar& radar : g_radars) {
        if (radar.presents_since >= kGoneAfter) continue;
        // The radar is the game's, its ring texture drawn again in mc3port's style (hud_mc3port). Over it, here, what
        // that texture cannot do (its palette is not coloured by the game): the N in a disc of the HUD's colour on the
        // tab. No line in that colour round the map: the opponents and checkpoints sit on the band's edge and any line
        // there crossed them. Measured on the texture, in its texels (the ring quad shows 128 of them): the ring's
        // centre is 3.7 texels from the quad's centre away from the tab and 0.8 to its right, the tab's centre 57.2
        // texels towards it. All turn with the map, as the quad does.
        const float half = radar.side / 2;
        radar_c = ImVec2(pic.window_left + (radar.x * narrow - pic.surface_left) * scale_x,
                         pic.window_top + (radar.y - pic.surface_top) * scale_y);
        radar_r = half * scale_y;  // the last, the lower one's
        const float texel = radar.side / 128 * scale_y;
        const ImVec2 north(radar.north_x, radar.north_y), right(-radar.north_y, radar.north_x);
        const ImVec2 ring(radar_c.x + (-3.7f * north.x + 0.8f * right.x) * texel,
                          radar_c.y + (-3.7f * north.y + 0.8f * right.y) * texel);
        const ImVec2 n(ring.x + (57.2f * north.x - 0.3f * right.x) * texel, ring.y + (57.2f * north.y - 0.3f * right.y) * texel);
        // small and partly clear: the game's icons (races, garages) pass under it on the radar's edge
        const ImU32 see_through = (accent & ~IM_COL32_A_MASK) | (static_cast<ImU32>(150) << IM_COL32_A_SHIFT);
        list->AddCircleFilled(n, 7 * texel, see_through, 32);
        centred_text(list, fonts.numbers, 9 * texel, n, colour(17, 17, 17, 0.8f), "N");
    }
    if (g_special.presents_since < kGoneAfter && radar_r > 0) {
        // The special ability's charge, a bar of its own beside the radar (asked for 28 Nov 2026): an arc hugging the
        // radar's right side, filling from the bottom up in the HUD's colour as the car goes, on a dark band, SP above
        // its top, lit when a charge is stored; the stored charges are dashes along it, one each.
        constexpr float kBottom = kSpecialBottom, kTop = kSpecialTop;
        const float r = radar_r * 1.16f, width = 0.08f * radar_r;
        arc(list, radar_c, r, kTop - 2, kBottom + 2, colour(11, 11, 13, 0.85f), width + 0.04f * radar_r);
        arc(list, radar_c, r, kTop, kBottom, colour(255, 255, 255, 0.28f), width);
        if (g_special.charge > 0) arc(list, radar_c, r, kBottom - (kBottom - kTop) * g_special.charge, kBottom, accent, width);
        const int stacks = std::min(g_special.stacks, 5);
        // one fifth of the bar's length each, from its foot up, on a thin track of their own beside it
        const float step = (kBottom - kTop) / 5, stack_r = r + width / 2 + 0.05f * radar_r, stack_w = 0.028f * radar_r;
        for (int i = 0; i < stacks; ++i) {
            const float from = kBottom - step * (i + 1) + 2.5f, to = kBottom - step * i - 2.5f;
            arc(list, radar_c, stack_r, from - 1, to + 1, colour(11, 11, 13, 0.85f), stack_w + 0.02f * radar_r);
            arc(list, radar_c, stack_r, from, to, accent, stack_w);
        }
        const bool ready = g_special.stacks > 0;
        const ImVec2 m = polar(radar_c, r, kSpecialMark);
        const float mr = 0.11f * radar_r;
        list->AddCircleFilled(ImVec2(m.x, m.y + 0.02f * radar_r), mr + 0.01f * radar_r, colour(0, 0, 0, 0.45f), 32);
        list->AddCircleFilled(m, mr, ready ? accent : colour(43, 44, 49), 32);
        list->AddCircle(m, mr, accent, 32, 0.02f * radar_r);
        centred_text(list, fonts.numbers, 0.12f * radar_r, m, ready ? colour(17, 17, 17) : colour(244, 244, 244), "SP");
    }
    for (const Player& p : players) {
        // Style A's sizes (1280 x 720) around the speedometer, s = 1 for a face of radius 118. One player with the
        // radar showing: the speedometer is the radar's mirror image (its radius, its height, as far from the right
        // as the radar from the left). Otherwise near where the game's own was, kept inside the picture.
        float s;
        ImVec2 speed_centre;
        if (radar_r > 0 && players.size() == 1) {
            s = radar_r / 118;
            speed_centre = ImVec2(2 * pic.window_left + pic.window_width - radar_c.x, radar_c.y);
        } else {
            s = p.speed.size() * scale_y / 162 * 0.7f;
            const ImVec2 original = to_window(p.speed.centre_x(), p.speed.centre_y());
            const float lowest = pic.window_top + pic.window_height - 140 * s;
            speed_centre = ImVec2(original.x - 16 * s, std::min(original.y - 17 * s, lowest));
        }
        const Gauges& gauges = g_gauges[players.size() == 2 ? p.slot : g_last_gauges.load()];
        const float shown = kmh ? gauges.mph * 1.609344f : gauges.mph.load();
        const bool fast = gauges.dial_end > 210, middling = gauges.dial_end > 180;
        const float speed_end = kmh ? (fast ? 400.0f : middling ? 350.0f : 300.0f) : fast ? 250.0f : middling ? 200.0f : 180.0f;
        dial(list, fonts, speed_centre, 118 * s, s, shown, speed_end, 10, kmh || fast ? 50.0f : 20.0f, 0, accent, true);
        char number[16];
        std::snprintf(number, sizeof(number), "%.0f", shown);
        const ImVec2 number_at(speed_centre.x, speed_centre.y + 62 * s);
        centred_text(list, fonts.numbers, 34 * s, number_at, colour(244, 244, 244), number);
        centred_text(list, fonts.labels, 12 * s, ImVec2(speed_centre.x, speed_centre.y + 86 * s), accent,
                     kmh ? "KM/H" : "MPH");

        if (p.rpm.seen) {
            // In thousands: the dial ends at the first one the engine doesn't pass, the last is the red zone.
            const float revs = gauges.rpm / 1000, revs_end = std::max(2.0f, std::ceil(gauges.most_rpm / 1000 - 0.01f));
            const ImVec2 c(speed_centre.x + 41 * s, speed_centre.y - 183 * s);
            dial(list, fonts, c, 54 * s, s, revs, revs_end, 0.5f, revs_end > 10 ? 2.0f : 1.0f, revs_end - 1, accent, false);
            centred_text(list, fonts.labels, 9 * s, ImVec2(c.x, c.y + 33 * s), colour(201, 201, 201), "x1000 RPM");
        }
        if (p.gear != 0) {
            const ImVec2 c(speed_centre.x + 122 * s, speed_centre.y - 104 * s);
            list->AddCircleFilled(ImVec2(c.x, c.y + 3 * s), 27 * s, colour(0, 0, 0, 0.45f), 32);
            list->AddCircleFilled(c, 26 * s, accent, 32);
            list->AddCircle(c, 26 * s, colour(11, 11, 13), 32, 3 * s);
            const char* text = p.gear == -1 ? "R" : p.gear == -2 ? "N" : p.gear == -3 ? "-" : nullptr;
            char digit[4];
            if (!text) std::snprintf(digit, sizeof(digit), "%d", p.gear), text = digit;
            centred_text(list, fonts.numbers, 34 * s, ImVec2(c.x - 1 * s, c.y), colour(17, 17, 17), text);
        }
        // The outer ring, apart from the face: nitrous on the left, slipstream lower right. Each meter on a dark band of
        // its own (so it stands out from the scene and from the next one), and a mark at its end: N2O, >>.
        const float outer = 142 * s, thick = 8 * s;
        const auto meter = [&](float from, float to, float fill_from, float fill_to, ImU32 fill) {
            arc(list, speed_centre, outer, from - 1.5f, to + 1.5f, colour(11, 11, 13, 0.85f), thick + 4 * s);
            arc(list, speed_centre, outer, from, to, colour(255, 255, 255, 0.16f), thick);
            if (fill_to > fill_from) arc(list, speed_centre, outer, fill_from, fill_to, fill, thick);
        };
        const auto mark = [&](float degrees, const char* text) {
            centred_text(list, fonts.labels, 13 * s, polar(speed_centre, outer + 15 * s, degrees), colour(244, 244, 244),
                         text);
        };
        if (p.nitro >= 0) {
            // A piece of the arc for each bottle the car holds, filled from the bottom: what is left is seen at a look.
            // The special ability's arc mirrored (asked for 7 Dec 2026): the same height on the other side, its mark at
            // the top end as the SP's.
            const ImU32 nitro = colour(channel(p.nitro_colour[0]), channel(p.nitro_colour[1]), channel(p.nitro_colour[2]));
            constexpr float kFrom = 360 - kSpecialBottom, kSpan = kSpecialBottom - kSpecialTop;
            const float piece = kSpan / static_cast<float>(p.bottles);
            constexpr float kGap = 5;  // degrees between two bottles, the dark bands' edges in it
            for (int i = 0; i < p.bottles; ++i) {
                const float from = kFrom + piece * i + (i ? kGap / 2 : 0);
                const float to = kFrom + piece * (i + 1) - (i + 1 < p.bottles ? kGap / 2 : 0);
                meter(from, to, from, from + (to - from) * std::clamp(p.nitro - i, 0.0f, 1.0f), nitro);
            }
            // its mark at the top end, in a disc like the gear's, in the nitrous's colour while some is left
            const ImVec2 m = polar(speed_centre, outer, 360 - kSpecialMark);
            list->AddCircleFilled(ImVec2(m.x, m.y + 2 * s), 17 * s, colour(0, 0, 0, 0.45f), 32);
            list->AddCircleFilled(m, 16 * s, p.nitro > 0.01f ? nitro : colour(43, 44, 49), 32);
            list->AddCircle(m, 16 * s, colour(11, 11, 13), 32, 2 * s);
            centred_text(list, fonts.numbers, 13 * s, m, p.nitro > 0.01f ? colour(17, 17, 17) : colour(244, 244, 244), "N2O");
        }
        meter(65, 155, 155 - 90 * p.slipstream, 155, accent);  // always shown, empty as the game's track
        // inside the ring at its top end: outside, the gear's disc is there
        centred_text(list, fonts.labels, 13 * s, polar(speed_centre, outer - 15 * s, 60), colour(244, 244, 244), ">>");
        if (p.slipstream > 0.98f) {  // full, ready to use: a glow that pulses twice a second, as the game's own
            const float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(ImGui::GetTime()) * 4 * kPi);
            arc(list, speed_centre, outer, 65, 155, colour(red, green, blue, 0.15f + 0.30f * pulse), (9 + 6 * pulse) * s);
            arc(list, speed_centre, outer, 65, 155,
                colour((red + 255) / 2, (green + 255) / 2, (blue + 255) / 2, 0.55f + 0.45f * pulse), thick);
        }
        // The damage meter, as layout B has it: short and small, on a ring of its own just outside the face, centred at
        // the bottom between the nitrous and the slipstream; as many pieces as the game's (eleven), all shown (unlit
        // dark), lit from the right as the game's from its foot, and how much is lit in percent under it.
        if (!p.damage.empty()) {
            int lit = 0;
            for (const auto& piece : p.damage) lit += piece.second > 0.02f;
            const int pieces = static_cast<int>(p.damage.size());
            constexpr float kFrom = 163, kTo = 197;  // degrees, right to left across the bottom
            const float step = (kTo - kFrom) / pieces, ring = 127 * s;
            for (int i = 0; i < pieces; ++i) {
                const float a0 = kFrom + i * step;
                arc(list, speed_centre, ring, a0 + 0.6f, a0 + step - 0.6f,
                    i < lit ? colour(232, 57, 47) : colour(255, 255, 255, 0.22f), 4 * s);
            }
            char percent[8];
            std::snprintf(percent, sizeof(percent), "%d%%", lit * 100 / pieces);
            centred_text(list, fonts.labels, 11 * s, polar(speed_centre, ring + 11 * s, 180),
                         lit ? colour(232, 57, 47) : colour(201, 201, 201), percent);
        }
    }
}

}  // namespace xport::pc
