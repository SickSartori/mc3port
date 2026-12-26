#pragma once

// The garage's menus on a wide screen, narrowed where the game draws them: in its own SWF player, from the menu's
// display list of the frame being drawn (hle_patches.cpp hooks the player). The game lays its 640x480 stage over the
// whole picture; each group of pieces keeps the shape of 4:3, narrowed towards its own side, and stays where the game
// laid it. Nothing is carried from one frame to the next, so a menu's first frame, a new line or a sliding icon is
// narrowed as the frames after it.
//
// The player's structures, read from the European and USA executables (the same code):
// - an instance (a placed object): +4 its character, +20h its world matrix {a, b, c, d, tx, ty} in stage pixels
//   (x on the stage = a x + c y + tx), +70h its parent, +74h its first child, +78h the next of its parent's children,
//   +7Ch its name (or null);
// - a character: +4 its type (1 a shape, 6 a static text, 7 an edit text, ...);
// - a shape: +10h its commands, int16 words: 0 the end, 1 a line of n points, 2 triangles of n points, 3 two words,
//   4 and 5 a style (one word); a point is two words, twips (x 0.05), as 0x681F0 and 0x67FB0 read them;
// - an edit text: +1Ah its height (twips), +1Ch its field's width in font units, +2Ch its alignment (0 left, 1 right,
//   2 centre, 3 justified), as 0x67310 lays its lines.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>

namespace xport::pc {

static_assert(sizeof(void*) == 4, "the game's structures hold 32-bit pointers");

constexpr uint32_t kFlashCharacter = 0x04, kFlashWorld = 0x20, kFlashChild = 0x74, kFlashNext = 0x78;
constexpr uint8_t kFlashShape = 1, kFlashEditText = 7;
constexpr float kFlashStage = 640;
constexpr float kFlashGroupSpan = 0.5f;  // of the stage: an object narrower than this is narrowed as one

template <typename T>
T flash_at(const uint8_t* p, uint32_t offset) {
    return *reinterpret_cast<const T*>(p + offset);
}

struct FlashExtent {
    float left = 1e9f, right = -1e9f;
    bool any() const { return left <= right; }
    void take(float from, float to) { left = std::min(left, from), right = std::max(right, to); }
};
using FlashExtents = std::map<const uint8_t*, FlashExtent>;
using FlashAnchors = std::map<const uint8_t*, float>;

// A shape's extent across the stage, its points through the world matrix w.
inline FlashExtent flash_shape_extent(const uint8_t* shape, const float* w) {
    FlashExtent e;
    const int16_t* p = flash_at<const int16_t*>(shape, 0x10);
    for (int words = 0; p && words < 100000; ++words) {
        const int op = *p++;
        if (op == 0) break;
        if (op == 1 || op == 2) {
            const int n = *p++;
            for (int i = 0; i < n; ++i, p += 2) {
                const float x = p[0] * 0.05f, y = p[1] * 0.05f, X = w[0] * x + w[2] * y + w[4];
                e.take(X, X);
            }
        } else if (op == 3) {
            p += 2;
        } else if (op == 4 || op == 5) {
            p += 1;
        }
    }
    return e;
}

// The point of an edit text its alignment keeps: its field's left side, right side or middle. Its field is often far
// wider than its letters, so a text counts as that point. The field's width in pixels, as font units of 1/1024 of the
// height: a hypothesis that the garage's centred and right-aligned texts bear out.
inline float flash_text_point(const uint8_t* text, const float* w) {
    const float width = flash_at<int32_t>(text, 0x1C) * flash_at<uint16_t>(text, 0x1A) / 20480.0f;
    const float right = w[4] + w[0] * width;
    const int align = text[0x2C];
    return align == 1 ? right : align == 2 ? (w[4] + right) / 2 : w[4];
}

// Where a group is narrowed towards: its left end if it lies by the left side, its right end by the right side, its
// middle in the middle, and gradually between (from a quarter of the stage to three quarters), so that a piece sliding
// across keeps its place without a step.
// A group across the stage's middle is narrowed towards the middle, as the panels behind it are laid: the garage's
// confirmations ("Exit the Garage?") hold a highlight that fades out to the right, and narrowed towards their own
// middle (459) the title, the answers and the highlight sat right of their box. Within kFlashMiddleReach of the middle
// a group goes over gradually, so a piece sliding across keeps its place without a step.
constexpr float kFlashMiddleReach = 16;
inline float flash_anchor(const FlashExtent& e) {
    const float middle = (e.left + e.right) / 2;
    const float along = std::clamp((middle / kFlashStage - 0.25f) / 0.5f, 0.0f, 1.0f);
    const float own = e.left + (e.right - e.left) * along;
    const float centre = kFlashStage / 2;
    const float off = std::max({e.left - centre, centre - e.right, 0.0f});
    return own + (centre - own) * std::max(0.0f, 1 - off / kFlashMiddleReach);
}

// What a drawn piece (a leaf of the list) counts as: wide ones (half the stage or more: the frame's sides, panels) and
// those across the left side are laid as the game lays them, whatever their group; those wholly off the stage are not
// seen as the game lays them, and stay unseen.
enum class FlashPiece { counted, wide, unseen };
inline FlashPiece flash_piece(const FlashExtent& e) {
    if (e.right < 0 || e.left > kFlashStage) return FlashPiece::unseen;
    // Across the left side: the black panel left of the garage's frame (-34 to 72). Narrowed towards its left end, it
    // left the strip between the screen's side and the frame bare, the scene showing through.
    const bool across_left = e.left < 0 && e.right < 0.25f * kFlashStage;
    return across_left || e.right - e.left >= 0.5f * kFlashStage ? FlashPiece::wide : FlashPiece::counted;
}

namespace flash_detail {
inline FlashExtent subtree(const uint8_t* node, const FlashExtents& leaves, FlashExtents& memo) {
    FlashExtent e;
    if (const auto leaf = leaves.find(node); leaf != leaves.end()) e = leaf->second;
    for (const uint8_t* c = flash_at<const uint8_t*>(node, kFlashChild); c; c = flash_at<const uint8_t*>(c, kFlashNext)) {
        const FlashExtent k = subtree(c, leaves, memo);
        if (k.any()) e.take(k.left, k.right);
    }
    memo[node] = e;
    return e;
}
inline void groups(const uint8_t* node, const FlashExtents& memo, bool root, FlashAnchors& anchors) {
    const auto found = memo.find(node);
    if (found == memo.end() || !found->second.any()) return;
    const FlashExtent& e = found->second;
    const uint8_t* first = flash_at<const uint8_t*>(node, kFlashChild);
    if (root || (first && e.right - e.left >= kFlashGroupSpan * kFlashStage)) {
        for (const uint8_t* c = first; c; c = flash_at<const uint8_t*>(c, kFlashNext)) groups(c, memo, false, anchors);
        return;
    }
    anchors[node] = flash_anchor(e);
}
}  // namespace flash_detail

// The groups of a movie and where each is narrowed towards, from its drawn pieces' extents (counted ones only). A
// group is the first object under the root that spans less than half the stage (an icon with its label, a button with
// its text, the stats' bars with their titles, a confirmation box with its arrow and highlight), or a drawn piece not
// in one: what is laid out together keeps its places within it. Split smaller, the stats' titles (one clip) were
// narrowed towards the first while each bar kept its place, and "Handling" came over the "Top Speed" bar; the
// confirmation's highlight moved right of its arrow. The same pieces drawn twice in two places of the list (the
// garage's help title, under and over its panel) make the same group.
inline FlashAnchors flash_groups(const uint8_t* root, const FlashExtents& leaves) {
    FlashExtents memo;
    FlashAnchors anchors;
    flash_detail::subtree(root, leaves, memo);
    flash_detail::groups(root, memo, true, anchors);
    // Those two do not when only one is a group: over the panel the title is with its arrow in one clip, under it each
    // alone, narrowed towards other points, and its letters came out doubled (issue 36). The one alone goes as the clip.
    const auto y = [](const uint8_t* node) { return flash_at<float>(node, kFlashWorld + 20); };
    for (const auto& [group, anchor] : FlashAnchors(anchors)) {
        for (const uint8_t* c = flash_at<const uint8_t*>(group, kFlashChild); c; c = flash_at<const uint8_t*>(c, kFlashNext)) {
            const uint8_t* const character = flash_at<const uint8_t*>(c, kFlashCharacter);
            const FlashExtent& e = memo.at(c);
            if (!character || !e.any()) continue;
            for (auto& [other, to] : anchors) {
                if (other == group || flash_at<const uint8_t*>(other, kFlashCharacter) != character) continue;
                const FlashExtent& o = memo.at(other);
                if (std::fabs(o.left - e.left) < 1 && std::fabs(o.right - e.right) < 1 && std::fabs(y(other) - y(c)) < 1)
                    to = anchor;
            }
        }
    }
    return anchors;
}

// A group's world narrowed by `factor` towards `anchor` (stage pixels); its children take it as they are drawn.
inline void flash_narrow_world(float* w, float factor, float anchor) {
    w[0] *= factor, w[2] *= factor, w[4] = w[4] * factor + anchor * (1 - factor);
}

}  // namespace xport::pc
