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
    // With something on the left (the map, the garage), or nothing off the right side (a box in the middle), it is not.
    MenuPieces both = panel;
    both.add(299.9f, 1248.9f, 139.6f, 238.2f, width, strip);
    both.note(60, 80, width);
    both.next_frame();
    CHECK(!both.on_the_right(width));
    MenuPieces box;
    box.note(260, 460, width);
    box.next_frame();
    CHECK(!box.on_the_right(width));

    MenuPieces sizes;
    const auto square = [&](float w, float h) { sizes.add(300, 300 + w, 100, 100 + h, width, strip); };
    CHECK(sizes.alike(15, 13.5f) == 0);
    for (int i = 0; i < 20; ++i) square(15, 13.5f);
    for (int i = 0; i < 6; ++i) square(15.2f, 13.45f);  // the same squares between pixels
    square(14.4f, 14.2f);                               // pieces of the panel's curve
    square(15.8f, 13.6f);
    CHECK(sizes.alike(15, 13.5f) == 0);  // this frame's count at the next
    CHECK(!sizes.known());
    sizes.next_frame();
    CHECK(sizes.alike(15, 13.5f) == 26);
    CHECK(sizes.alike(14.4f, 14.2f) == 1);
    CHECK(sizes.alike(15.8f, 13.6f) == 1);
    CHECK(menu_piece_shape(300, 315, 100, 113.5f, width, narrow, false, sizes).factor == 1);  // a square stays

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

    // The garage over the whole picture: letters on the left, a title in the middle, the money on the right, a frame
    // across. Each line keeps 4:3's shape and its own side.
    {
        MenuPieces garage;
        const auto letters = [&](float from, float to) {
            for (float x = from; x < to; x += 12) garage.note(x, x + 10, width, 100, 110);
        };
        letters(20, 140);   // "CLASS A / EXOTICS" by the left side
        letters(300, 420);  // the car's name in the middle
        letters(560, 700);  // the money by the right side
        garage.note(0, 720, width, 0, 480);  // the scene under it: no line
        garage.next_frame();
        const float shrink = spread;  // as in 4:3
        const auto garage_shape = [&](float left, float right, bool textured) {
            return garage_piece_shape(left, right, 100, 110, width, shrink, textured, garage);
        };
        const PieceShape letter = garage_shape(32, 42, true);
        CHECK(std::fabs(letter.factor - shrink) < 0.01f);
        CHECK(std::fabs(shown(garage_shape(20, 30, true), 20) - 20) < 0.01f);     // the left line keeps its left end
        CHECK(std::fabs(shown(garage_shape(692, 702, true), 702) - 702) < 0.01f); // the right one its right end
        const PieceShape first_of_middle = garage_shape(300, 310, true), last_of_middle = garage_shape(408, 418, true);
        CHECK(std::fabs((shown(first_of_middle, 300) + shown(last_of_middle, 418)) / 2 - 359) < 0.01f);  // centred
        // Two letters of a word keep their gap as narrowed: 2 pixels between them, 2 * shrink after.
        const PieceShape next = garage_shape(44, 54, true);
        CHECK(std::fabs(shown(next, 44) - shown(letter, 42) - 2 * shrink) < 0.05f);
        // The frame's long lines and a background stay; so does everything on the first frame.
        CHECK(garage_shape(5, 715, false).factor == 1);
        CHECK(garage_shape(0, 720, true).factor == 1);
        MenuPieces first;
        first.note(20, 30, width, 100, 110);
        CHECK(garage_piece_shape(20, 30, 100, 110, width, shrink, true, first).factor == 1);

        // A line left out for a frame (the title as the garage changes vehicle) keeps the frame before's line.
        letters(20, 140);
        garage.note(300, 310, width, 200, 210);  // something else, so the frame counts
        garage.next_frame();
        CHECK(std::fabs(shown(garage_shape(44, 54, true), 44) - shown(garage_shape(32, 42, true), 42) - 2 * shrink) < 0.05f);

        // A line new on this frame (or moving): its letters, noted one by one as drawn, move as one from its start.
        MenuPieces fresh;
        fresh.note(300, 310, width, 200, 210);
        fresh.next_frame();
        float last_shown = 0;
        for (float x = 400; x < 460; x += 12) {
            fresh.note(x, x + 10, width, 300, 310);
            const PieceShape s = garage_piece_shape(x, x + 10, 300, 310, width, shrink, true, fresh);
            CHECK(std::fabs(s.factor - shrink) < 0.01f);
            if (x > 400) CHECK(std::fabs(shown(s, x) - last_shown - 2 * shrink) < 0.05f);
            last_shown = shown(s, x + 10);
        }

        // A checkered pattern the game leaves out for a frame is still one on the next.
        MenuPieces squares;
        for (int i = 0; i < 30; ++i) squares.add(20.0f * i, 20.0f * i + 19, 0, 19, width, 40);
        squares.next_frame();
        squares.note(300, 310, width, 200, 210);
        squares.next_frame();
        CHECK(squares.alike(19, 19) >= kPatternAlike);
        CHECK(garage_piece_shape(100, 119, 0, 19, width, shrink, false, squares).factor == 1);
    }
    return test_result();
}
