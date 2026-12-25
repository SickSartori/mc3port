// The garage's menus narrowed in the game's SWF player (src/pc/flash_narrow.h), on a display list built here with the
// player's layout: groups, their anchors, the shapes' and texts' extents.

#include <cmath>
#include <cstring>
#include <vector>

#include "pc/flash_narrow.h"
#include "test.h"

using namespace xport::pc;

namespace {

struct Node {
    alignas(4) uint8_t bytes[0x80] = {};
    float* world() { return reinterpret_cast<float*>(bytes + kFlashWorld); }
    void character(const void* c) { std::memcpy(bytes + kFlashCharacter, &c, 4); }
};
void place(Node& node, float tx) {
    float* w = node.world();
    w[0] = w[3] = 1, w[4] = tx;
}
void children(Node& parent, std::vector<Node*> kids) {
    const uint8_t* first = kids.empty() ? nullptr : kids[0]->bytes;
    std::memcpy(parent.bytes + kFlashChild, &first, 4);
    for (size_t i = 0; i + 1 < kids.size(); ++i) {
        const uint8_t* next = kids[i + 1]->bytes;
        std::memcpy(kids[i]->bytes + kFlashNext, &next, 4);
    }
}
bool near_to(float a, float b) { return std::fabs(a - b) < 0.01f; }

}  // namespace

int main() {
    // A shape's extent: a line of two points and triangles of three, in twips, past a style and a skipped pair.
    {
        const int16_t commands[] = {4, 1, 3, 0, 0, 1, 2, 200, 0, 400, 0, 2, 3, -100, 0, 0, 50, 100, 50, 0};
        struct alignas(4) {
            uint8_t head[0x10];
            const int16_t* commands;
        } shape = {{}, commands};
        Node node;
        place(node, 100);
        node.world()[0] = 2;  // twice as wide
        const FlashExtent e = flash_shape_extent(reinterpret_cast<const uint8_t*>(&shape), node.world());
        CHECK(near_to(e.left, 100 - 10) && near_to(e.right, 100 + 40));
    }

    // An edit text counts as the point its alignment keeps: 300 twips high, a field of 2048 font units (30 pixels).
    {
        alignas(4) uint8_t text[0x30] = {};
        text[4] = kFlashEditText;
        const uint16_t height = 300;
        const int32_t width = 2048;
        std::memcpy(text + 0x1A, &height, 2), std::memcpy(text + 0x1C, &width, 4);
        Node node;
        place(node, 50);
        CHECK(near_to(flash_text_point(text, node.world()), 50));
        text[0x2C] = 1;
        CHECK(near_to(flash_text_point(text, node.world()), 80));
        text[0x2C] = 2;
        CHECK(near_to(flash_text_point(text, node.world()), 65));
    }

    // Anchors: by the left side its left end, by the right side its right end, in the middle its middle, and between
    // them gradually.
    CHECK(near_to(flash_anchor({20, 60}), 20));
    CHECK(near_to(flash_anchor({580, 620}), 620));
    CHECK(near_to(flash_anchor({300, 340}), 320));
    const float before = flash_anchor({239.9f, 279.9f}), after = flash_anchor({240.1f, 280.1f});
    CHECK(std::fabs(after - before) < 0.5f);  // a piece sliding by 0.2: no step
    // Across the middle, towards the middle: the garage's "Exit the Garage?" with its highlight fading to the right.
    CHECK(near_to(flash_anchor({257, 533}), 320));
    const float near_left = flash_anchor({250, 319.9f}), across = flash_anchor({250.1f, 320});
    CHECK(std::fabs(across - near_left) < 0.5f);
    const float reach_in = flash_anchor({200, 303.99f}), reach_out = flash_anchor({200, 304.01f});
    CHECK(std::fabs(reach_in - reach_out) < 0.5f);

    // Pieces: wide ones are laid as the game lays them, those wholly off the stage stay unseen.
    CHECK(flash_piece({10, 400}) == FlashPiece::wide);
    CHECK(flash_piece({650, 700}) == FlashPiece::unseen && flash_piece({-60, -10}) == FlashPiece::unseen);
    CHECK(flash_piece({600, 700}) == FlashPiece::counted);
    // Across the left side, the black panel by the frame: laid as drawn, so it still reaches the frame.
    CHECK(flash_piece({-34.5f, 72.3f}) == FlashPiece::wide);
    CHECK(flash_piece({-20, 200}) == FlashPiece::counted);

    // Groups. The root holds a menu clip spanning the stage (a title on the left, an icon in the middle made of two
    // pieces, a list on the right) and a help clip whose title is drawn twice, once alone in its own clip.
    {
        Node root, menu, title, icon, icon_a, icon_b, list, item1, item2, help, help_title, front, front_title, accept;
        children(root, {&menu, &help, &front});
        children(menu, {&title, &icon, &list});
        children(icon, {&icon_a, &icon_b});
        children(list, {&item1, &item2});
        children(help, {&help_title, &accept});
        children(front, {&front_title});
        FlashExtents leaves;
        leaves[title.bytes] = {30, 30};          // a text's point
        leaves[icon_a.bytes] = {290, 320};
        leaves[icon_b.bytes] = {320, 350};
        leaves[item1.bytes] = {520, 520};
        leaves[item2.bytes] = {520, 560};
        leaves[help_title.bytes] = {100, 100};
        leaves[accept.bytes] = {400, 450};       // help spans 100..450: wider than a quarter
        leaves[front_title.bytes] = {100, 100};
        const FlashAnchors anchors = flash_groups(root.bytes, leaves);
        CHECK(!anchors.count(root.bytes) && !anchors.count(menu.bytes) && !anchors.count(help.bytes));
        CHECK(anchors.count(title.bytes) && near_to(anchors.at(title.bytes), 30));
        CHECK(anchors.count(icon.bytes) && near_to(anchors.at(icon.bytes), 320));  // the icon as one, its pieces not
        CHECK(!anchors.count(icon_a.bytes) && !anchors.count(icon_b.bytes));
        CHECK(anchors.count(list.bytes) && anchors.at(list.bytes) > 540);
        // The help title under the panel and over it: the same anchor.
        CHECK(anchors.count(help_title.bytes) && anchors.count(front.bytes));
        CHECK(near_to(anchors.at(help_title.bytes), anchors.at(front.bytes)));
    }

    // The help title as the garage draws it: under the panel, in a clip too wide to be a group, its arrow and its text
    // each alone; over it, both in one clip. The same characters in the same places: the same anchors (issue 36).
    {
        const char blink_drawn = 0, arrow_drawn = 0;
        Node root, help, blink, blink_text, arrow, arrow_shape, scroll, front, over_blink, over_text, over_arrow, over_shape;
        children(root, {&help, &front});
        children(help, {&blink, &arrow, &scroll});
        children(blink, {&blink_text});
        children(arrow, {&arrow_shape});
        children(front, {&over_blink, &over_arrow});
        children(over_blink, {&over_text});
        children(over_arrow, {&over_shape});
        blink.character(&blink_drawn), over_blink.character(&blink_drawn);
        arrow.character(&arrow_drawn), over_arrow.character(&arrow_drawn);
        FlashExtents leaves;
        leaves[blink_text.bytes] = {281.2f, 281.2f};
        leaves[arrow_shape.bytes] = {246.1f, 265.9f};
        leaves[scroll.bytes] = {555.9f, 574.1f};
        leaves[over_text.bytes] = {280.9f, 280.9f};
        leaves[over_shape.bytes] = {245.9f, 265.7f};
        const FlashAnchors anchors = flash_groups(root.bytes, leaves);
        CHECK(anchors.count(front.bytes) && !anchors.count(help.bytes));
        CHECK(near_to(anchors.at(blink.bytes), anchors.at(front.bytes)));
        CHECK(near_to(anchors.at(arrow.bytes), anchors.at(front.bytes)));
        CHECK(anchors.at(scroll.bytes) > 560);
        // Lower down, another of the same character is not its copy.
        over_blink.world()[5] = 100;
        CHECK(!near_to(flash_groups(root.bytes, leaves).at(blink.bytes), anchors.at(front.bytes)));
    }

    // The stats: a clip without pieces of its own, its bars each in a clip and its three titles in one; narrower than
    // half the stage, it is one group, so the titles stay beside their bars.
    {
        Node root, stats, bar1, bar1_shape, bar3, bar3_shape, titles, title1, title3, wide;
        children(root, {&stats, &wide});
        children(stats, {&bar1, &bar3, &titles});
        children(bar1, {&bar1_shape});
        children(bar3, {&bar3_shape});
        children(titles, {&title1, &title3});
        FlashExtents leaves;
        leaves[bar1_shape.bytes] = {72, 83};
        leaves[bar3_shape.bytes] = {137, 147};
        leaves[title1.bytes] = {57, 57};
        leaves[title3.bytes] = {120, 120};
        leaves[wide.bytes] = {400, 600};
        const FlashAnchors anchors = flash_groups(root.bytes, leaves);
        CHECK(anchors.count(stats.bytes) && near_to(anchors.at(stats.bytes), 57));
        CHECK(!anchors.count(bar1.bytes) && !anchors.count(titles.bytes));
    }

    // A group's world narrowed towards its anchor: the anchor stays, the rest comes 3/4 nearer.
    {
        Node node;
        place(node, 200);
        flash_narrow_world(node.world(), 0.75f, 280);
        const float* w = node.world();
        CHECK(near_to(w[0] * 80 + w[4], 280));    // stage x 280 (local 80) stays
        CHECK(near_to(w[0] * 0 + w[4], 220));     // stage x 200 comes to 220
    }
    return test_result();
}
