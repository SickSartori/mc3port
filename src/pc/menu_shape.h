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
#include <vector>

namespace xport::pc {

constexpr int kPatternAlike = 24;  // seen: 128 and 60 squares of the map's and the pause menu's checkered backgrounds

// The menus that are not a panel on the right lay out 640 pixels over the picture's 720: narrowed by this more than the
// pause family, their letters come out as wide as in 4:3.
constexpr float kSpread = 640.0f / 720.0f;

// What the last frame's untextured pieces tell of the next one's: how many are of a size (the menus' checkered
// backgrounds are hundreds of squares alike, their drawn icons and boxes a few of a size), and where drawn lines leave
// the picture by a side (the map's lower left curve).
class MenuPieces {
public:
    // A menu's textured piece, of a picture `width` wide: only that the frame had one, and where.
    void note(float left, float right, float width, float top = 0, float bottom = 0) {
        drawn_ = true;
        place(left, right, width);
        if (right > 0 && left < width && right - left < 0.9f * width && now_.boxes.size() < kBoxes) {
            now_.boxes.push_back({left, right, top, bottom});
            now_.width = width;
        }
    }
    // An untextured one, of a picture `width` wide whose outer `strip` pixels on each side the narrowing empties.
    void add(float left, float right, float top, float bottom, float width, float strip) {
        drawn_ = true;
        place(left, right, width);
        const float wide = right - left, tall = bottom - top;
        ++now_.sizes[key(quarters(wide), quarters(tall))];
        // A small piece across a side; not a square of a pattern, which lies anywhere.
        if (wide >= 2 * strip || tall >= strip || alike(wide, tall) >= kPatternAlike) return;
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
        earlier_lines_ = std::move(last_.lines);
        earlier_sizes_ = std::move(last_.sizes);
        std::swap(now_, last_);
        now_ = {};
        drawn_ = false, since_ = 0;
        join(last_.width);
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
    bool on_the_right(float width) const { return last_.off_right && last_.leftmost >= width / 5; }
    // The same, of what this frame has drawn so far: a menu's first frame has no last one to tell by.
    bool on_the_right_so_far(float width) const { return now_.off_right && now_.leftmost >= width / 5; }
    // How many of the last frame's were this size, a quarter of a pixel either way: the squares of a pattern differ by
    // no more, and the pause menu's drawn curve has pieces half a pixel off its header's squares.
    // Of the frame before too, the larger: the garage now and then draws a frame without its grey squares, and the
    // next one's would be narrowed as letters for a frame.
    int alike(float width, float height) const {
        int most = 0;
        for (const auto* sizes : {&last_.sizes, &earlier_sizes_}) {
            int count = 0;
            for (long dx = -1; dx <= 1; ++dx) {
                for (long dy = -1; dy <= 1; ++dy) {
                    const auto found = sizes->find(key(quarters(width) + dx, quarters(height) + dy));
                    if (found != sizes->end()) count += found->second;
                }
            }
            most = std::max(most, count);
        }
        return most;
    }
    // Whether a line left the picture by that side about this high (side 0: left, 1: right).
    bool by_a_line(int side, float top, float bottom) const {
        const Band& band = last_.bands[side];
        return band.top <= band.bottom && top >= band.top - 20 && bottom <= band.bottom + 20;
    }

    // A line of the last frame's textured pieces (letters, icons, the pictures under them): those that share some height
    // and lie less than kGap of the picture's width apart, as one box.
    struct Box {
        float left, right, top, bottom;
    };
    // The line of the last frame's that holds the point, if any; else of the frame before (a text the game left out for
    // a frame, as the garage's title when it changes vehicle).
    const Box* line_at(float x, float y) const {
        if (!known()) return nullptr;
        for (const std::vector<Box>* lines : {&last_.lines, &earlier_lines_}) {
            for (const Box& line : *lines) {
                if (x >= line.left && x <= line.right && y >= line.top && y <= line.bottom) return &line;
            }
        }
        return nullptr;
    }
    // A text new on this frame, or moving (in neither frame's lines): the line the last piece noted makes with those
    // noted just before it, so far. Its letters then move as one, as the line the next frame knows.
    Box line_so_far() const {
        const std::vector<Box>& boxes = now_.boxes;
        if (boxes.empty()) return {};
        Box line = boxes.back();
        for (size_t i = boxes.size() - 1, looked = 0; i-- > 0 && looked < 64; ++looked) {
            const Box& b = boxes[i];
            if (std::min(b.bottom, line.bottom) < std::max(b.top, line.top)) break;
            if (std::max(b.left, line.left) - std::min(b.right, line.right) >= kGap * now_.width) break;
            line = {std::min(line.left, b.left), std::max(line.right, b.right), std::min(line.top, b.top),
                    std::max(line.bottom, b.bottom)};
        }
        return line;
    }

private:
    static constexpr size_t kBoxes = 2000;
    static constexpr float kGap = 0.025f;  // of the width: wider than the space between words, as narrow as a column's
    void join(float width) {
        const std::vector<Box>& boxes = last_.boxes;
        std::vector<size_t> root(boxes.size());
        for (size_t i = 0; i < root.size(); ++i) root[i] = i;
        const auto find = [&](size_t i) {
            while (root[i] != i) i = root[i] = root[root[i]];
            return i;
        };
        for (size_t i = 0; i < boxes.size(); ++i) {
            for (size_t j = i + 1; j < boxes.size(); ++j) {
                const Box &a = boxes[i], &b = boxes[j];
                if (std::min(a.bottom, b.bottom) < std::max(a.top, b.top)) continue;
                if (std::max(a.left, b.left) - std::min(a.right, b.right) >= kGap * width) continue;
                root[find(i)] = find(j);
            }
        }
        std::vector<int> line(boxes.size(), -1);
        for (size_t i = 0; i < boxes.size(); ++i) {
            const size_t r = find(i);
            const Box& b = boxes[i];
            if (line[r] < 0) {
                line[r] = static_cast<int>(last_.lines.size());
                last_.lines.push_back(b);
                continue;
            }
            Box& l = last_.lines[line[r]];
            l = {std::min(l.left, b.left), std::max(l.right, b.right), std::min(l.top, b.top), std::max(l.bottom, b.bottom)};
        }
    }
    struct Band {
        float top = 1e9f, bottom = -1e9f;
        void take(float from, float to) { top = std::min(top, from), bottom = std::max(bottom, to); }
    };
    struct Frame {
        std::unordered_map<uint64_t, int> sizes;
        Band bands[2];
        float leftmost = 1e9f;
        bool off_right = false;
        float width = 0;
        std::vector<Box> boxes, lines;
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
    std::vector<Box> earlier_lines_;  // the lines and sizes of the frame before last_
    decltype(Frame::sizes) earlier_sizes_;
    bool drawn_ = false;
    int since_ = 1000;  // frames shown since the one last_ is of
};

// A piece's x on screen: anchor + (x - anchor) * factor. A factor of 1 keeps it as drawn.
struct PieceShape {
    float factor = 1, anchor = 0;
    float grow = 1;  // also made this much taller, about kPanelMiddle (the panel on the right)
};

// The pause menu's family (the panel on the right) a little larger on a wide screen, as the menus on the buildings come
// nearer (asked 8 Dec 2026): across and down alike, its right side and its middle kept.
constexpr float kPanelSize = 1.15f;
constexpr float kPanelMiddle = 0.41f;  // of the picture's height: the pause panel's middle (from about 0.16 to 0.66)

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
inline PieceShape menu_piece_shape(float left, float right, float top, float bottom, float width, float narrow,
                                   bool textured, const MenuPieces& seen, float wider = 1) {
    if (left <= 0.6f && right >= width - 0.6f) return {};
    const float middle = width / 2;
    const bool covers = std::min(right, width) - std::max(left, 0.0f) >= 0.9f * width;
    if (!seen.known()) {
        // A menu's first frame is left as drawn in 16:9, a little wide. On a wider picture it would be half as wide again
        // for a frame: a panel on the right, told by its own pieces (drawn first) as the frame goes, is narrowed towards
        // that side, anything else towards the middle; backgrounds stay.
        if (wider >= 1 || covers) return {};
        const bool panel = seen.on_the_right_so_far(width);
        if (panel) return {narrow * wider * kPanelSize, width, kPanelSize};
        return {narrow * wider * kSpread, middle};
    }
    // A panel on the right is narrowed whole, towards that side: its texts stay centred in it (towards the middle of the
    // picture they moved left while the panel still reached the side).
    if (seen.on_the_right(width)) return covers ? PieceShape{} : PieceShape{narrow * wider * kPanelSize, width, kPanelSize};
    // The rest is narrowed by kSpread more.
    const float to = narrow * wider * kSpread;
    const auto narrowed = [&](float x) { return middle + (x - middle) * to; };
    if (textured) {
        if (covers) return {};
    } else {
        if (seen.alike(right - left, bottom - top) >= kPatternAlike) return {};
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

// The garage over the whole picture, as the game lays it (asked 7 Dec 2026). Its lines of letters and icons keep the
// shape of 4:3, each narrowed whole by `shrink` towards its own side: a line on the left keeps its left end, one on the
// right its right end, one in the middle its middle. So what the game aligns on a side or centres stays so, and the
// frame's corners stay in the corners. Kept: what covers the picture, the long untextured pieces (the frame's lines and
// boxes, which reach as far as they did), the checkered patterns, and everything on a menu's first frame.
inline PieceShape garage_piece_shape(float left, float right, float top, float bottom, float width, float shrink,
                                     bool textured, const MenuPieces& seen) {
    if (!seen.known() || std::min(right, width) - std::max(left, 0.0f) >= 0.9f * width) return {};
    if (!textured && (right - left >= width / 4 || seen.alike(right - left, bottom - top) >= kPatternAlike)) return {};
    const float x = (left + right) / 2, y = (top + bottom) / 2;
    const MenuPieces::Box* line = seen.line_at(x, y);
    MenuPieces::Box so_far{left, right, top, bottom};
    if (!line && textured) {
        // Narrowed towards where the line starts: its end is not drawn yet.
        const MenuPieces::Box drawn = seen.line_so_far();
        if (x >= drawn.left && x <= drawn.right && y >= drawn.top && y <= drawn.bottom) so_far = {drawn.left, drawn.left, top, bottom};
    }
    const float from = line ? line->left : so_far.left, to = line ? line->right : so_far.right;
    if (to - from >= 0.9f * width) return {};
    const float middle = (from + to) / 2;
    return {shrink, middle < 0.4f * width ? from : middle > 0.6f * width ? to : middle};
}

}  // namespace xport::pc
