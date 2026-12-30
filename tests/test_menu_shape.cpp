// How the pieces of a menu are narrowed in 16:9 (src/pc/menu_shape.h), with pieces seen on the map, the pause menu and
// in the garage.

#include <cmath>

#include "pc/menu_shape.h"
#include "test.h"

using namespace xport::pc;

int main() {
    const float width = 720, narrow = 720.0f / 480.0f / (16.0f / 9.0f);  // 0.844: side strips of 56 pixels
    const float strip = width * (1 - narrow) / 2;
    const float spread = narrow * kSpread;  // what is not a panel on the right: 640 laid over the 720 (menu_shape.h)
    MenuPieces blank;  // a menu on the picture, that showed nothing to keep
    blank.note(100, 200, width);
    blank.next_frame();
    const MenuPieces& nothing = blank;
    const auto shape = [&](float left, float right, bool textured, const MenuPieces& seen) {
        return menu_piece_shape(left, right, 100, 110, width, narrow, textured, seen);
    };
    const auto shown = [&](const PieceShape& s, float x) { return s.anchor + (x - s.anchor) * s.factor; };
    const auto moved = [&](float x) { return width / 2 + (x - width / 2) * spread; };
    const auto near_to = [](float a, float b) { return std::fabs(a - b) < 0.01f; };
    const auto kept = [&](float left, float right, bool textured) {
        return shape(left, right, textured, nothing).factor == 1;
    };
    // Narrowed towards the middle, as all that lies away from the sides.
    const auto narrowed = [&](float left, float right, bool textured) {
        const PieceShape s = shape(left, right, textured, nothing);
        return s.factor == spread && s.anchor == width / 2;
    };

    CHECK(narrowed(58, 182, true));   // letters of the title
    CHECK(narrowed(3, 24, true));     // an icon by the side
    CHECK(narrowed(169, 686, true));  // the map itself, its markers with it
    CHECK(narrowed(715, 728, true));  // a letter half off the side
    CHECK(narrowed(107, 448, false));  // a box
    CHECK(narrowed(60, 75, false));    // a drawn icon of the legend
    CHECK(narrowed(715.5f, 718.5f, false));  // the line down the right of the garage's frame
    CHECK(narrowed(-1.6f, 0.1f, false));     // a sliver across the side: stretched to it, it would fill the strip
    CHECK(kept(0, 720, true));               // a background
    CHECK(kept(-0.5f, 720.5f, false));
    CHECK(kept(-18.5f, 705.5f, true));  // the map's own background

    // The corner of the garage's frame: its pieces start alike and end either side of the strip the narrowing takes
    // the sides out of. All move alike.
    for (float right : {46.3f, 53.9f, 57.8f, 85.3f}) CHECK(narrowed(34.7f, right, false));

    // What runs off a side still does, and its other end goes with the pieces beside it: the pause menu's panel, the
    // black beside the garage's frame.
    for (float right : {718.4f, 744.0f, 1248.0f}) {
        const PieceShape panel = shape(299.9f, right, false, nothing);
        CHECK(near_to(shown(panel, 299.9f), moved(299.9f)));
        CHECK(near_to(shown(panel, width), width));
    }
    const PieceShape black = shape(-38.3f, 34.6f, false, nothing);
    CHECK(near_to(shown(black, 34.6f), moved(34.6f)));
    CHECK(near_to(shown(black, 0), 0));

    // A menu's first frame is left as drawn; a few frames without a menu, and the next is a first one again.
    const MenuPieces fresh;
    CHECK(!fresh.known() && menu_piece_shape(58, 182, 100, 110, width, narrow, true, fresh).factor == 1);
    MenuPieces gone = blank;
    gone.next_frame();
    gone.next_frame();
    CHECK(gone.known());
    gone.next_frame();
    CHECK(!gone.known());

    // Not on the loading and legal screens (no scene): their letters are in shape from the first frame, their squares stay.
    CHECK(menu_piece_shape(98, 112, 270, 281, width, narrow, true, fresh, 1, false).factor == spread);
    CHECK(menu_piece_shape(0.5f, 720.5f, 0, 480, width, narrow, true, fresh, 1, false).factor == 1);
    CHECK(menu_piece_shape(200, 228.3f, 194.6f, 219.7f, width, narrow, false, fresh, 1, false).factor == 1);

    // The black beside the loading screen's picture, barely on the screen: it stays off it.
    const PieceShape beside = shape(700.3f, 1028.7f, false, nothing);
    CHECK(near_to(shown(beside, 700.3f), moved(700.3f)));
    CHECK(near_to(shown(beside, width), width));

    // The loading screen's picture, two halves, ends just short of the right side: it still does, and the halves meet.
    const PieceShape first = shape(81.4f, 398.5f, true, nothing), second = shape(397.9f, 715.1f, true, nothing);
    CHECK(near_to(shown(first, 81.4f), moved(81.4f)));
    CHECK(near_to(shown(second, 397.9f), moved(397.9f)));
    CHECK(shown(second, 715.1f) > 714);  // within the overscan, as before the extra narrowing

    // Another of those pictures ends 7 pixels short.
    const PieceShape other = shape(396.9f, 712.7f, true, nothing);
    CHECK(near_to(shown(other, 396.9f), moved(396.9f)));
    CHECK(shown(other, 712.7f) > 712);

    // The map's lower left curve leaves the picture: small pieces of it cross the side. There, once seen, what lies in
    // the strip stays, and so does the long line it ends.
    MenuPieces map;
    const auto add = [&](float left, float right, float top, float bottom) {
        map.add(left, right, top, bottom, width, strip);
    };
    add(-3.5f, 0.7f, 372, 378);
    add(-1.6f, 54.7f, 421, 422);
    add(-38.3f, 34.6f, -4, 488);  // tall: not a line's piece
    CHECK(!map.by_a_line(0, 400, 405));  // this frame's at the next
    map.next_frame();
    const auto stays = [&](float left, float right, float top, float bottom) {
        return menu_piece_shape(left, right, top, bottom, width, narrow, false, map).factor == 1;
    };
    CHECK(stays(23.5f, 30, 406, 410));
    CHECK(stays(48.3f, 55.1f, 412, 415));
    CHECK(stays(51.7f, 727.3f, 412, 415));
    CHECK(!stays(23.5f, 30, 100, 110));   // elsewhere up the side
    CHECK(!stays(60, 75, 395, 410));      // away from the side
    CHECK(!stays(690, 700, 406, 410));    // the other side
    map.next_frame();                     // the picture shown again: kept
    CHECK(map.by_a_line(0, 400, 405));

    // The pause menu is a panel on the right that runs off that side: all of it is narrowed towards it, so its texts
    // stay centred in it, its checkered header with it.
    MenuPieces panel;
    panel.add(299.9f, 1248.9f, 139.6f, 238.2f, width, strip);
    panel.note(380, 400, width);
    panel.note(0, 720, width);  // the scene under it: tells nothing of where the menu is
    for (int i = 0; i < 30; ++i) panel.add(705.5f, 720.5f, 100, 113.5f, width, strip);
    panel.next_frame();
    CHECK(panel.on_the_right(width));
    for (float left : {299.9f, 380.0f, 705.5f}) {
        const PieceShape s = menu_piece_shape(left, left + 15, 100, 113.5f, width, narrow, false, panel);
        CHECK(s.factor == narrow * kPanelSize && s.anchor == width && s.grow == kPanelSize);  // shape exact, 15% larger
    }
    CHECK(menu_piece_shape(0, 720, 0, 480, width, narrow, true, panel).factor == 1);
    // A tournament's standings start further left (issue 45): about 218 in a player's picture, where only that left
    // side could be measured; how far they run off the right is taken from the pause menu's.
    MenuPieces standings;
    standings.add(218, 1248.9f, 100, 140, width, strip);
    standings.next_frame();
    CHECK(standings.on_the_right(width));
    // So is the pause menu's confirmation box, whose scrolling header reaches left to about 179.
    MenuPieces confirm;
    confirm.add(179.2f, 1248.9f, 100, 140, width, strip);
    confirm.next_frame();
    CHECK(confirm.on_the_right(width));
    // From within the left fifth it is not one, though it runs off the right.
    MenuPieces wider;
    wider.add(130, 1248.9f, 100, 140, width, strip);
    wider.next_frame();
    CHECK(!wider.on_the_right(width));
    // With something on the left (the garage), or nothing off the right side (a box in the middle), it is not. But where
    // the panel's own pieces are seen the menu is still narrowed as one, and what lies on the left stays (issue 73).
    MenuPieces both = panel;
    both.add(299.9f, 1248.9f, 139.6f, 238.2f, width, strip);
    both.note(60, 80, width);
    both.next_frame();
    CHECK(!both.on_the_right(width) && both.panel(width) == kPanelSize);
    CHECK(menu_piece_shape(380, 395, 100, 113.5f, width, narrow, true, both).factor == narrow * kPanelSize);
    CHECK(menu_piece_shape(60, 80, 100, 113.5f, width, narrow, true, both).factor == 1);
    // The black beside the loading screen's picture, the tutorials' panel leaving the map, the garage's line, the pause
    // menu's bar under the chosen row and the circle between two scenes are no such pieces.
    MenuPieces others;
    others.note(60, 80, width);
    others.add(700.3f, 1028.7f, 0, 480, width, strip);
    others.add(600.9f, 1362, 80, 416, width, strip);
    others.add(51.7f, 727.3f, 412, 415, width, strip);
    others.add(188.9f, 453.4f, 322.6f, 344.3f, width, strip);
    others.add(331.5f, 1008.3f, -323.9f, 259.3f, width, strip);  // the circle that closes on a scene
    others.next_frame();
    CHECK(others.panel(width) == 0);
    // The Controller menu's panel, down to 443 of 480 (issue 75): larger too, but its foot stays on the screen, which
    // shows the picture to 470. Across and down alike.
    MenuPieces tall;
    tall.add(192, 1140.9f, 139.6f, 389.7f, width, strip);
    tall.add(244.9f, 949.7f, 441, 443.5f, width, strip);
    tall.next_frame();
    const PieceShape foot = menu_piece_shape(244.9f, 949.7f, 441, 443.5f, width, narrow, false, tall);
    const float middle = kPanelMiddle * 480;
    CHECK(foot.grow > 1.05f && foot.grow < kPanelSize && near_to(foot.factor, narrow * foot.grow));
    CHECK(middle + (443.5f - middle) * foot.grow < 468);
    MenuPieces box;
    box.note(260, 460, width);
    box.next_frame();
    CHECK(!box.on_the_right(width));

    MenuPieces sizes;
    const auto square = [&](float w, float h) { sizes.add(100, 100 + w, 100, 100 + h, width, strip); };
    CHECK(sizes.alike(15, 13.5f).count == 0);
    for (int i = 0; i < 20; ++i) square(15, 13.5f);
    for (int i = 0; i < 6; ++i) square(15.2f, 13.45f);  // the same squares between pixels
    square(14.4f, 14.2f);                               // pieces of the panel's curve
    square(15.8f, 13.6f);
    CHECK(sizes.alike(15, 13.5f).count == 0);  // this frame's count at the next
    CHECK(!sizes.known());
    sizes.next_frame();
    CHECK(sizes.alike(15, 13.5f).count == 26);
    CHECK(sizes.alike(14.4f, 14.2f).count == 1);
    CHECK(sizes.alike(15.8f, 13.6f).count == 1);
    CHECK(menu_piece_shape(300, 315, 100, 113.5f, width, narrow, false, sizes).factor == 1);  // a square stays

    // The loading screen: the squares of the band across the picture stay, those behind LOADING go with its box, which
    // starts at 447.5 (issue 36).
    MenuPieces loading;
    for (int i = 0; i < 36; ++i) loading.add(20.4f * i - 0.5f, 20.4f * i + 16.2f, 345.6f, 360.6f, width, strip);
    for (int i = 0; i < 30; ++i) loading.add(462.7f + 24.6f * (i % 11), 482.9f + 24.6f * (i % 11), 72, 90, width, strip);
    loading.next_frame();
    CHECK(menu_piece_shape(469, 485.7f, 345.6f, 360.6f, width, narrow, false, loading).factor == 1);
    const PieceShape behind = menu_piece_shape(462.7f, 482.9f, 72, 90, width, narrow, false, loading);
    CHECK(behind.factor == spread && behind.anchor == width / 2);

    // The box is filled to its left side: over the three rows, copies for the 6 places left bare, each once, and only the
    // lowest row's, by the rounded corner, in slices that follow it.
    int filled = 0;
    for (int row = 0; row < 3; ++row) {
        for (int column = 2 - row; column <= 10; ++column) {
            int slices = 0;
            float last = 0;
            loading_square_copies(462.7f + 24.57f * column, 29.2f + 21.45f * row, spread,
                                  [&](float across, float left, float top, float right, float bottom) {
                                      CHECK(std::fabs(across + 3 * 24.57f * spread) < 0.01f);
                                      CHECK(left >= last && left < right && top < bottom);
                                      last = left, ++slices;
                                  });
            filled += slices > 0;
            CHECK(slices <= 1 || (row == 2 && column == 2 && slices <= 37));
        }
    }
    CHECK(filled == 6);

    // 4:3 and 16:9 shapes: a letter 20 pixels wide of a 720-wide picture is 20 / 720 * 4/3 of the screen's height in 4:3;
    // in 16:9 narrowed by `narrow` it is 1.125 of that, and the menus that are not the pause family come back to 1.
    const float letter_43 = 4.0f / 3.0f, letter_169 = 16.0f / 9.0f;
    CHECK(near_to(letter_169 * narrow / letter_43, 1.125f));
    CHECK(near_to(letter_169 * spread / letter_43, 1.0f));

    // On a 21:9 picture the pieces are chosen as in 16:9, and those that move go as much further as the screen is wider.
    const float beyond = 16.0f / 9.0f / (21.0f / 9.0f), to = spread * beyond, panel_to = narrow * beyond * kPanelSize;
    const auto far = [&](float left, float right, float top, float bottom, const MenuPieces& seen) {
        return menu_piece_shape(left, right, top, bottom, width, narrow, false, seen, beyond);
    };
    CHECK(far(60, 75, 395, 410, map).factor == to && far(60, 75, 395, 410, map).anchor == width / 2);
    CHECK(far(23.5f, 30, 406, 410, map).factor == 1);      // by the line: stays, as in 16:9
    CHECK(far(80, 95, 406, 410, map).factor == to);        // in 21:9's strip, not in 16:9's: moves
    CHECK(far(0, 720, 0, 480, nothing).factor == 1);
    const PieceShape side = far(299.9f, 744, 100, 110, nothing);  // still runs off the side
    CHECK(near_to(shown(side, 299.9f), width / 2 + (299.9f - width / 2) * to));
    CHECK(near_to(shown(side, width), width));
    const PieceShape right_panel = far(380, 395, 100, 113.5f, panel);
    CHECK(right_panel.factor == panel_to && right_panel.anchor == width);

    // A menu's first frame on that picture: narrowed as it goes, a panel on the right towards its side.
    MenuPieces first_map, first_panel;
    first_map.add(60, 75, 100, 113.5f, width, strip);
    const PieceShape blind = menu_piece_shape(60, 75, 100, 113.5f, width, narrow, false, first_map, beyond);
    CHECK(blind.factor == to && blind.anchor == width / 2);
    CHECK(menu_piece_shape(0, 720, 0, 480, width, narrow, true, first_map, beyond).factor == 1);  // a background stays
    first_panel.add(299.9f, 1248.9f, 139.6f, 238.2f, width, strip);  // its first piece tells what it is
    const PieceShape panel_first = menu_piece_shape(380, 395, 100, 113.5f, width, narrow, false, first_panel, beyond);
    CHECK(panel_first.factor == panel_to && panel_first.anchor == width);
    CHECK(menu_piece_shape(380, 395, 100, 113.5f, width, narrow, false, first_panel).factor == 1);  // in 16:9: as drawn

    // A checkered pattern the game leaves out for a frame is still one on the next.
    {
        MenuPieces squares;
        for (int i = 0; i < 30; ++i) squares.add(20.0f * i, 20.0f * i + 19, 0, 19, width, 40);
        squares.next_frame();
        squares.note(300, 310, width);
        squares.next_frame();
        CHECK(squares.alike(19, 19).count >= kPatternAlike);
    }

    // The map's texts, in the order the game draws (positions seen in San Diego, 20 Dec 2026).
    MapTexts texts;
    texts.next_frame();
    CHECK(!texts.take(198.5f, 678.5f, 100.5f, 480.5f, true));   // the map
    CHECK(!texts.take(62, 80, 200, 215, true));                 // a marker over the legend's place
    CHECK(!texts.take(0.5f, 720.6f, -59.5f, 78.3f, false));     // the header's band
    CHECK(!texts.take(47, 68, -9, 10, false));                  // one of its squares
    CHECK(!texts.take(33, 727, 410, 415, false));               // the line at the bottom
    CHECK(!texts.take(-4, 727, 78, 81, false));
    CHECK(texts.take(61.2f, 74.5f, 165.4f, 177.2f, true));      // "Vehicle"
    CHECK(texts.take(66, 87, 113, 134, false));                 // the L button's box
    CHECK(texts.take(204.5f, 213.4f, 119.4f, 127.2f, true));    // the end of "Change City"
    CHECK(texts.take(60, 75, 281, 295, false));                 // a drawn icon of the legend
    CHECK(texts.take(59, 80, 327, 345, true));
    CHECK(!texts.take(138, 138.5f, 255, 256, false));           // the box over the map, however far left
    CHECK(!texts.take(145, 158, 234, 244, true));               // its letters
    CHECK(!texts.take(428, 451, 421, 441, true));               // Back
    CHECK(texts.take(57, 80, 419, 439, true));                  // Tutorials
    CHECK(texts.take(58, 148, 36, 75, true));                   // the title
    // The list sliding back in as the tutorials close: an icon's pieces start either side of its place at rest.
    texts.next_frame();
    CHECK(!texts.take(0.5f, 720.6f, -59.5f, 78.3f, false));
    CHECK(texts.take(60, 73, 165.4f, 177.2f, true));            // "Vehicle"
    CHECK(texts.take(64.3f, 75.7f, 375.1f, 378.4f, false));     // the star, piece by piece
    CHECK(texts.take(57.4f, 69.4f, 375, 378.4f, false));
    CHECK(texts.take(56.2f, 77.1f, 326.6f, 345.2f, true));      // the garage's icon
    CHECK(texts.take(58.6f, 74.3f, 350.5f, 364.5f, false));     // the red dot
    CHECK(!texts.take(440.8f, 441.5f, 253.4f, 253.6f, false));  // the box
    texts.next_frame();
    CHECK(!texts.take(62, 80, 200, 215, true));
    // The map opened during a race (Detroit, 25 Dec 2026): "Racers" and its icon come before the legend's first line's.
    texts.next_frame();
    CHECK(!texts.take(-0.5f, 721, -42, 78, false));             // the header's band
    CHECK(texts.take(144.9f, 147.4f, 427, 433.8f, true));       // the end of "Vehicle:"
    CHECK(texts.take(153.5f, 165.5f, 422.3f, 433, true));       // the car's name
    CHECK(texts.take(168.1f, 178.8f, 422.3f, 433, true));
    CHECK(texts.take(179.6f, 179.6f, 433, 433, true));          // a space
    CHECK(texts.take(187.9f, 197.8f, 422.4f, 433, true));
    CHECK(!texts.take(337.2f, 346.2f, 424.3f, 433.8f, true));   // the cash
    CHECK(!texts.take(347.7f, 357.3f, 425.5f, 433.8f, true));
    CHECK(texts.take(83, 94, 264, 274, true));                  // "Racers"
    CHECK(texts.take(60, 75, 264, 278, false));                 // its icon
    CHECK(texts.take(60, 75, 242, 256, false));                 // "You"'s, above it
    CHECK(texts.take(62, 73, 396, 406, false));                 // "Final"'s
    CHECK(texts.take(62, 103, 114, 126, true));                 // the race's name
    CHECK(!texts.take(520, 540, 418, 439, true));               // Back

    // A longer name than any seen, which ends right before the cash.
    texts.next_frame();
    CHECK(!texts.take(-0.5f, 721, -42, 78, false));
    CHECK(texts.take(144.9f, 147.4f, 427, 433.8f, true));
    for (float x = 153.5f; x < 320; x += 13) CHECK(texts.take(x, x + 11, 422.3f, 433, true));
    CHECK(texts.take(328, 328, 433, 433, true));                // the space after it
    CHECK(!texts.take(337.2f, 346.2f, 424.3f, 433.8f, true));
    CHECK(!texts.take(387, 398, 424.2f, 433.7f, true));

    // The map's first frame is shaped as the next ones: its frame's pieces kept, its picture narrowed, its texts by the left.
    MapTexts opened;
    opened.next_frame();
    const auto shaped = [&](float l, float r, float t, float b, bool textured) {
        return map_piece_shape(opened, l, r, t, b, 720, 480, 0.75f, textured);
    };
    CHECK(shaped(0.5f, 720.6f, 0.5f, 480.5f, true).factor == 1);             // the background
    CHECK(near_to(shaped(168, 686, 68, 480, true).factor, 0.75f * kSpread));  // the city
    CHECK(shaped(-0.5f, 721, -42, 78, false).factor == 1);                   // the header's band
    CHECK(shaped(359, 380.3f, -8, 11, false).factor == 1);                   // one of its squares
    CHECK(shaped(9.3f, 15.3f, 395, 400.6f, false).factor == 1);              // the curve by the left side
    CHECK(shaped(-6.2f, 53.5f, 0.4f, 78.1f, false).factor == 1);             // the grey block
    CHECK(near_to(shaped(65.6f, 84.2f, 113, 133.6f, false).anchor, kMapTextsLeft));  // the L button's box, before any text
    CHECK(near_to(shaped(82, 94, 242, 252, true).anchor, kMapTextsLeft));    // "You"
    CHECK(near_to(shaped(520, 540, 418, 439, true).anchor, 360));            // Back
    // The tutorials leaving by the right side: the panel still reaches it, the arrow on it keeps its shape.
    const PieceShape leaving = shaped(600.9f, 1362, 80, 416, false), arrow = shaped(690, 724, 230.8f, 240.2f, false);
    CHECK(near_to(leaving.anchor, 720) && leaving.factor > 1);
    CHECK(near_to(arrow.factor, 0.75f * kSpread) && near_to(arrow.anchor, 360));

    // A film's subtitles (no scene) are drawn as the pause family's: without kSpread, from their first frame on.
    const PieceShape subtitle = menu_piece_shape(300, 309, 376, 392, 720, 0.84375f, true, MenuPieces{}, 1, false, 1);
    CHECK(near_to(subtitle.factor, 0.84375f) && near_to(subtitle.anchor, 360));

    // The race editor's texts stand where a 4:3 picture in the middle has them (640 pixels wide, from its own middle),
    // its two columns and the song's title, on wider pictures too; its titles as the other menus'.
    for (const float narrow : {0.84375f, 0.84375f * 0.75f}) {
        const auto at = [&](float x, float left, float top, float bottom) {
            const PieceShape s = editor_text_shape(left, left + 9, top, bottom, 720, 480, narrow);
            return s.anchor + (x - s.anchor) * s.factor;
        };
        const auto in_4_3 = [&](float x) { return 360 + (x - 320) * narrow; };
        CHECK(std::fabs(at(54, 54, 80, 95) - in_4_3(54)) < 0.01f);      // "Selected Checkpoint"
        CHECK(std::fabs(at(669, 660, 100, 115) - in_4_3(589)) < 0.01f);  // the end of "Height: 150"
        CHECK(std::fabs(at(459, 450, 314, 331) - in_4_3(459)) < 0.01f);  // the end of the help's longest line
        CHECK(std::fabs(at(500, 490, 291, 308) - in_4_3(500)) < 0.01f);  // and of a longer one, in another language
        CHECK(std::fabs(at(361, 356, 351, 370) - in_4_3(321)) < 0.01f);  // the song's title
        CHECK(near_to(editor_text_shape(105, 130, 37, 63, 720, 480, narrow).factor, narrow * kSpread));  // ORDERED RACE
        const PieceShape start = editor_text_shape(541, 568, 348, 383, 720, 480, narrow);  // a checkpoint's "S"
        CHECK(near_to(start.factor, narrow) && near_to(start.anchor, 554.5f));
    }
    return test_result();
}
