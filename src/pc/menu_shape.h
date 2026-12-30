#pragma once

// Setting hud_aspect, off the HUD: the map, the pause menu, the garage and the other menus drawn over the 3D scene. MC3
// draws them with the pixel sizes of 4:3 on a picture shown 16:9, so their letters and icons come out wide. Their flat
// pieces (the menus are Flash movies, a draw a letter; frames and curves are many untextured pieces) are narrowed
// towards the middle, each alike, so what lies together stays together. What must keep reaching the screen's sides
// still does (renderer_game.cpp).
// Exact for the pause menu's family (pause, options, confirmations): measured 6 Dec 2026, "PAUSE" as wide for its height
// as in 4:3 (0.99). The map, the garage, the loading and legal screens are spread from 640 pixels over the picture's 720
// instead, and with that alone stay 1.125 wider than in 4:3 ("DETROIT" 1.12 and "LOADING" 1.13 of their 4:3 shapes): no
// sign in a draw tells the two families apart, but the pause menu's is a panel on the right (on_the_right), and what
// is not one is narrowed 640/720 more (kSpread).

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <utility>

namespace xport::pc {

constexpr int kPatternAlike = 24;  // seen: 128 and 60 squares of the map's and the pause menu's checkered backgrounds

// The menus that are not a panel on the right lay out 640 pixels over the picture's 720: narrowed by this more than the
// pause family, their letters come out as wide as in 4:3.
constexpr float kSpread = 640.0f / 720.0f;

// The pause menu's family (the panel on the right) a little larger on a wide screen, as the menus on the buildings come
// nearer (asked 8 Dec 2026): across and down alike, its right side and its middle kept.
constexpr float kPanelSize = 1.15f;
constexpr float kPanelMiddle = 0.41f;  // of the picture's height: the pause panel's middle (from about 0.16 to 0.66)
// How far down a panel's foot may come so: the window shows the picture to 470 of 480.
constexpr float kPanelFoot = 0.97f;

// What the last frame's untextured pieces tell of the next one's: how many are of a size (the menus' checkered
// backgrounds are hundreds of squares alike, their drawn icons and boxes a few of a size), and where drawn lines leave
// the picture by a side (the map's lower left curve).
class MenuPieces {
public:
    // A menu's textured piece, of a picture `width` wide: only that the frame had one, and where.
    void note(float left, float right, float width) {
        drawn_ = true;
        place(left, right, width);
    }
    // An untextured one, of a picture `width` wide whose outer `strip` pixels on each side the narrowing empties.
    void add(float left, float right, float top, float bottom, float width, float strip) {
        drawn_ = true;
        place(left, right, width);
        const float wide = right - left, tall = bottom - top;
        // The panel's own pieces, its header, its body and its foot: from 179 to 300 of 720, to 938 and further. Not those
        // of the circle that closes on a scene, which run over the top or the foot of the picture.
        const float height = width * 2 / 3;  // the picture is 720 by 480
        if (left >= width / 5 && left <= width / 2 && right >= 1.2f * width && top >= 0 && bottom <= height)
            now_.panel_foot = std::max(now_.panel_foot, bottom / height);
        Alike& same = now_.sizes[key(quarters(wide), quarters(tall))];
        ++same.count, same.left = std::min(same.left, left);
        // A small piece across a side; not a square of a pattern, which lies anywhere.
        if (wide >= 2 * strip || tall >= strip || alike(wide, tall).count >= kPatternAlike) return;
        for (int side = 0; side < 2; ++side) {
            const float x = side ? width : 0.0f;
            if (left < x - 0.6f && right > x - 0.6f && (side == 0 || left < x + 0.6f)) now_.bands[side].take(top, bottom);
        }
    }
    // A frame shown. One without a menu piece (the picture shown again) keeps what was known.
    void next_frame() {
        if (!drawn_) {
            if (since_ < 1000) ++since_;
            return;
        }
        earlier_sizes_ = std::move(last_.sizes);
        std::swap(now_, last_);
        now_ = {};
        drawn_ = false, since_ = 0;
    }
    // No menu for a while: the next frame's is a first one again.
    void forget() { since_ = 1000; }
    // Whether a menu was on the picture just before. Its first frame tells nothing yet, and is left as drawn: narrowed
    // blind, its background's squares and the curve by the side moved for a frame (as the map opens).
    bool known() const { return since_ <= 2; }
    // Whether the last frame's menu was a panel on the right: nothing of it on the left fifth of the picture, and it ran
    // off the right side. Of 720, the pause menu's reaches left to 266 (its checkered header scrolls), its wider
    // confirmation box to 179, a tournament's standings start about 218 (issue 45); the map, the garage and the loading
    // screens start left of 100.
    bool on_the_right(float width) const { return last_.on_the_right(width); }
    // Or with the panel's own pieces seen, whatever else lies on the left: one piece there and the whole menu was
    // narrowed as those that are not a panel (issue 73).
    // How much larger that panel is made, 0 without one: less for one so tall that its foot would leave the screen (the
    // Controller menu's, down to 443 of 480).
    float panel(float width) const { return last_.panel(width); }
    // The same, of what this frame has drawn so far: a menu's first frame has no last one to tell by.
    float panel_so_far(float width) const { return now_.panel(width); }
    // How many of the last frame's were this size, a quarter of a pixel either way: the squares of a pattern differ by
    // no more, and the pause menu's drawn curve has pieces half a pixel off its header's squares.
    // Of the frame before too, the larger: the garage now and then draws a frame without its grey squares, and the
    // next one's would be narrowed as letters for a frame.
    // And where the first of them starts, of either frame.
    struct Alike {
        int count = 0;
        float left = 1e9f;
    };
    Alike alike(float width, float height) const {
        Alike most;
        for (const auto* sizes : {&last_.sizes, &earlier_sizes_}) {
            int count = 0;
            for (long dx = -1; dx <= 1; ++dx) {
                for (long dy = -1; dy <= 1; ++dy) {
                    const auto found = sizes->find(key(quarters(width) + dx, quarters(height) + dy));
                    if (found == sizes->end()) continue;
                    count += found->second.count, most.left = std::min(most.left, found->second.left);
                }
            }
            most.count = std::max(most.count, count);
        }
        return most;
    }
    // Whether a line left the picture by that side about this high (side 0: left, 1: right).
    bool by_a_line(int side, float top, float bottom) const {
        const Band& band = last_.bands[side];
        return band.top <= band.bottom && top >= band.top - 20 && bottom <= band.bottom + 20;
    }

private:
    struct Band {
        float top = 1e9f, bottom = -1e9f;
        void take(float from, float to) { top = std::min(top, from), bottom = std::max(bottom, to); }
    };
    struct Frame {
        std::unordered_map<uint64_t, Alike> sizes;
        Band bands[2];
        float leftmost = 1e9f;
        bool off_right = false;
        float panel_foot = 0;  // how far down its own pieces reach, of the picture's height; 0: none seen
        bool on_the_right(float width) const { return off_right && leftmost >= width / 5; }
        float panel(float width) const {
            if (panel_foot <= kPanelMiddle) return panel_foot > 0 || on_the_right(width) ? kPanelSize : 0;
            return std::clamp((kPanelFoot - kPanelMiddle) / (panel_foot - kPanelMiddle), 1.0f, kPanelSize);
        }
    };
    // Of what shows on the picture without covering it (a cover tells nothing of where the menu is).
    void place(float left, float right, float width) {
        if (right <= 0 || left >= width || std::min(right, width) - std::max(left, 0.0f) >= 0.9f * width) return;
        now_.leftmost = std::min(now_.leftmost, left);
        if (right > width + 1) now_.off_right = true;
    }
    static long quarters(float size) { return std::lround(size * 4); }
    static uint64_t key(long width, long height) {
        return static_cast<uint64_t>(static_cast<uint32_t>(width)) << 32 | static_cast<uint32_t>(height);
    }
    Frame now_, last_;
    decltype(Frame::sizes) earlier_sizes_;  // the sizes of the frame before last_
    bool drawn_ = false;
    int since_ = 1000;  // frames shown since the one last_ is of
};

// A piece's x on screen: anchor + (x - anchor) * factor. A factor of 1 keeps it as drawn.
struct PieceShape {
    float factor = 1, anchor = 0;
    float grow = 1;  // also made this much taller, about kPanelMiddle (the panel on the right)
};

// How a piece of a picture `width` wide is narrowed by `narrow` towards the middle. Every piece is narrowed alike, so
// the lines, curves and boxes drawn from several pieces stay joined (narrowing some and not their neighbours tore the
// corners of the garage's and the pause menu's frames). Kept: what covers the picture; and of the untextured pieces
// (`seen`: what the last frame tells), the checkered patterns (moved in, they left the sides bare), and by a side where
// a line leaves the picture, what lies there and the line that meets it (the map's bottom line and the curve at its
// end). A long piece that ends at a side, or an untextured one that runs well past it, still does: the side stays and
// its other end goes where the narrowing takes it (the pause menu's panel, the loading screen's picture). A menu's
// first frame is left as drawn (in 16:9).
// On a picture wider than 16:9, `narrow` is still 16:9's and `wider` (below 1) what the screen adds to it: the pieces
// are chosen as in 16:9, and those that move are narrowed by both. Chosen by the wider strips, the legend's icons and
// the L and R boxes of the map stayed at the side while their texts moved.
// `scene`: over a 3D scene. The loading and legal screens are not, so never a panel on the right: their textured pieces
// (letters, the logo) are narrowed in the first frame too, told by nothing of the last one (issue 36).
// `spread`: 1 for what is drawn as the pause family's though no panel is up, the subtitles over a film: with kSpread
// their letters came out 0.89 of their width.
inline PieceShape menu_piece_shape(float left, float right, float top, float bottom, float width, float narrow,
                                   bool textured, const MenuPieces& seen, float wider = 1, bool scene = true,
                                   float spread = kSpread) {
    if (left <= 0.6f && right >= width - 0.6f) return {};
    const float middle = width / 2;
    const bool covers = std::min(right, width) - std::max(left, 0.0f) >= 0.9f * width;
    if (!seen.known() && (scene || !textured || wider < 1)) {
        // A menu's first frame is left as drawn in 16:9, a little wide. On a wider picture it would be half as wide again
        // for a frame: a panel on the right, told by its own pieces (drawn first) as the frame goes, is narrowed towards
        // that side, anything else towards the middle; backgrounds stay.
        if (wider >= 1 || covers) return {};
        if (const float size = seen.panel_so_far(width)) return {narrow * wider * size, width, size};
        return {narrow * wider * spread, middle};
    }
    // A panel on the right is narrowed whole, towards that side: its texts stay centred in it (towards the middle of the
    // picture they moved left while the panel still reached the side). What lies left of any panel is not its own.
    if (const float size = seen.known() ? seen.panel(width) : 0) {
        return covers || right < width / 5 ? PieceShape{} : PieceShape{narrow * wider * size, width, size};
    }
    // The rest is narrowed by kSpread more.
    const float to = narrow * wider * spread;
    const auto narrowed = [&](float x) { return middle + (x - middle) * to; };
    if (textured) {
        if (covers) return {};
    } else {
        // Not one that starts away from the left side: the squares behind LOADING (30, from 463 of 720) go with their
        // box and its letters, or they start short of the L (issue 36).
        const auto pattern = seen.alike(right - left, bottom - top);
        if (pattern.count >= kPatternAlike && pattern.left < width / 5) return {};
        const float strip = width * (1 - narrow) / 2;
        if (left < strip && (right <= strip || covers) && seen.by_a_line(0, top, bottom)) return {};
        if (right > width - strip && (left >= width - strip || covers) && seen.by_a_line(1, top, bottom)) return {};
    }
    // Stretched to a side: long pieces that end there (the loading screen's pictures stop up to 7 pixels short, each in
    // its own place), and flat colour running past it, which hides what lies outside a frame (the black beside the garage's and the loading
    // screen's). A short piece, a letter or an icon, would be pulled out of shape, and a sliver of flat colour barely
    // on the picture would fill the strip.
    constexpr float kSliver = 10;
    const float reach = textured ? 12.0f : 6.0f;  // how short of a side a long piece may end and still be one that reaches it
    if (left > 0 && left < width && ((right >= width - reach && width - left >= width / 4) ||
                                     (!textured && right > width + 1 && width - left >= kSliver))) {
        return {(width - narrowed(left)) / (width - left), width};
    }
    if (right > 0 && right < width && ((left <= reach && right >= width / 4) || (!textured && left < -1 && right >= kSliver))) {
        return {narrowed(right) / right, 0};
    }
    return {to, middle};
}

// The race editor's small texts, its box's two lines and its help, are drawn as the pause family's, though the box, the
// help's panel and their titles are spread as the other menus: with kSpread too they came out 0.89 of their width. The
// game starts them as far from the picture's left side on 720 pixels as on 640 (54), ends the box's second column as
// far from the right side (51), and centres the song's title: each goes where a 4:3 picture in the middle has it.
// The titles, the only text above 0.16 of the height, stay as the other menus' (`narrow` with `wider` in it already). A
// checkpoint's own letter, 35 of 480 tall (the titles' 26 at most), stands over it in the city and stays there.
inline PieceShape editor_text_shape(float left, float right, float top, float bottom, float width, float height,
                                    float narrow) {
    const float middle = width / 2, side = width * kSpread / 2;
    if (bottom - top > 0.06f * height) return {narrow, (left + right) / 2};
    if (top < 0.16f * height) return {narrow * kSpread, middle};
    const bool second = bottom <= 0.25f * height && left >= width * 2 / 3;  // the box's second column
    const float from = top >= 0.72f * height ? middle : second ? width - side : side;
    return {narrow, (middle - from * narrow) / (1 - narrow)};
}

// The squares behind LOADING stand in steps, 9, 10 and 11 to a row: the game leaves the box black in its upper left corner,
// along its left side and by the rounded corner. Asked on 27 Dec 2026: the squares all over the box. Each place left bare is
// filled with a copy of the square three further on in its row, with that one's colour. `add`(across, left, top, right,
// bottom) for the square drawn at `left` and `top`, once its narrowing by `factor` is known: how far the copy goes and
// what of the screen it shows in, the box's black. Its lower left corner is round, 30 by 18 (measured on the picture),
// and followed half a pixel at a time. Positions are of a picture of 720 by 480.
template <class Add>
void loading_square_copies(float left, float top, float factor, Add add) {
    constexpr float kFirst = 462.7f, kAcross = 24.57f, kFirstRow = 29.2f, kDown = 21.45f, kWide = 20.2f;
    constexpr float kBoxLeft = 448.6f, kBoxBottom = 92.3f, kRoundWide = 30, kRoundTall = 18;
    const long row = std::lround((top - kFirstRow) / kDown), column = std::lround((left - kFirst) / kAcross) - 3;
    if (row < 0 || row > 2 || column < -1 || column >= 2 - row) return;
    const auto shown = [&](float x) { return 360 + (x - 360) * factor; };
    const float across = -3 * kAcross * factor, round_top = kBoxBottom - kRoundTall;
    add(across, shown(kBoxLeft), 0.0f, 720.0f, row < 2 ? 480.0f : round_top);
    for (float y = round_top; row == 2 && y < kBoxBottom; y += 0.5f) {
        const float down = std::min(1.0f, (y + 0.5f - round_top) / kRoundTall);
        const float edge = kBoxLeft + kRoundWide * (1 - std::sqrt(1 - down * down));
        if (edge >= kFirst + column * kAcross + kWide) break;
        add(across, shown(edge), y, 720.0f, y + 0.5f);
    }
}

// The map's own texts: its title, the column on the left (the city, the car, the legend) and the prompt under it. In a
// picture wider than 4:3 they keep the 4:3 distance from the left side (asked 20 Dec 2026); narrowed towards the middle
// with the map they left that side bare. Told from the box over the map, whose letters share their font and their place,
// by the order the game draws in: the map and its markers, the header's band, the texts, the legend's icons, the box,
// the prompts, the title. During a race the map is another file (navsys_inrace_x): no box, the legend starts higher (its
// first icon from 242, "Racers" drawn before it), the race's name, prize and kind come after the icons, and a lower
// line comes before the texts: the car's name, by the left too, then the cash. Positions are of a picture of 720 by 480.
constexpr float kMapTextsLeft = 58;
class MapTexts {
public:
    void next_frame() { stage_ = Stage::map, line_ = 0, name_ = cash_ = false; }
    // Whether what is drawn now, when untextured, is the picture's own frame (the bands with their squares, the lines, the
    // curve by the side, the grey block the title meets), which stays as drawn: the first thing drawn after the map.
    bool background() const { return stage_ == Stage::frame; }
    // Whether the next piece drawn is one of them.
    bool take(float left, float right, float top, float bottom, bool textured) {
        if (!textured && left < 1 && right > 719 && top < 0 && bottom < 100) stage_ = Stage::frame;
        if (stage_ == Stage::map) return false;
        if (bottom <= 79) return textured;
        if (top >= 415) {
            if (!textured || stage_ != Stage::frame) return textured && right <= 240;  // the prompts
            // The race's lower line, letter by letter: the cash starts past a gap (a space is 8 wide), or back over the
            // end of a long name. Its label ends at a fixed place, so where it starts goes with the language. Right after
            // a name that ends beside it, by its letters' foot: 433.7 and lower, the name's 433.0.
            const bool low = bottom > 433.4f;
            if (line_ > 0 && (left > line_ + 12 || left < line_ - 12 || name_ && low && left > 300)) cash_ = true;
            line_ = right, name_ |= !low;
            return !cash_;
        }
        // By the right side alone: the list slides in from the left as the tutorials close, its icons with it, and one
        // still short of its place was taken for the box, the icons after it with it (issue 36).
        const bool icon = right <= 81 && top >= 240;
        // The first frame has the L and R boxes and no text yet; of the frame's own nothing lies there.
        if (stage_ == Stage::frame && (textured || left >= 59)) stage_ = Stage::texts;
        if (stage_ == Stage::texts && icon && !textured) stage_ = Stage::icons;
        if (!textured && (stage_ == Stage::texts && right > 240 || stage_ == Stage::icons && !icon)) stage_ = Stage::box;
        return stage_ == Stage::texts || stage_ == Stage::icons;
    }

private:
    enum class Stage { map, frame, texts, icons, box } stage_ = Stage::map;
    float line_ = 0;     // where the last letter of the race's lower line ended
    bool name_ = false, cash_ = false;  // whether that line has come to the car's name, and past it
};

// How a piece of the map is narrowed, `texts` following its order: by that order alone, not by the frames before, so the
// first frame after it opens is as the next ones (its lines, squares and picture were out of place in it: issue 36).
inline PieceShape map_piece_shape(MapTexts& texts, float left, float right, float top, float bottom, float width,
                                  float height, float narrow, bool textured, float wider = 1) {
    static const MenuPieces no_history = [] {
        MenuPieces none;
        none.note(0, 0, 1);
        none.next_frame();
        return none;
    }();
    const float across = 720 / width, down = 480 / height;
    if (texts.take(left * across, right * across, top * down, bottom * down, textured))
        return {narrow * wider * kSpread, kMapTextsLeft / across};
    if (!textured && texts.background()) return {};
    // A short drawn piece is not stretched to the side it leaves by: the tutorials' arrow came out a line as they closed.
    return menu_piece_shape(left, right, top, bottom, width, narrow, textured || (right - left) * across < 40, no_history,
                            wider);
}

}  // namespace xport::pc
