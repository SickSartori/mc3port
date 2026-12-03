// Back+Start opens mc3port's menu; a lone press of either reaches the game once, whatever its length (issue 35).

#include <cstdint>

#include "pc/menu_combo.h"
#include "test.h"

using namespace xport::pc;

namespace {

struct Seen {
    int start_presses = 0, back_presses = 0, menus = 0;
};

// Holds `held` for `ms` from `from`, then lets go, over 600 ms in all: the port looks every `frame` ms, the game polls
// every `poll` ms (offset by `phase`) and counts each rise of Start and Back it sees.
Seen run(uint16_t held, uint64_t ms, uint64_t frame, uint64_t poll, uint64_t phase) {
    MenuCombo combo;
    Seen seen;
    bool start_was = false, back_was = false;
    const uint64_t from = 1000;
    for (uint64_t now = from; now < from + 600; ++now) {
        const uint16_t buttons = now - from < ms ? held : 0;
        if (now % frame == 0 && combo_track(combo, buttons, now)) ++seen.menus;
        if (now % poll == phase) {
            if (combo_track(combo, buttons, now)) ++seen.menus;
            const uint16_t game = combo_filter(combo, buttons, now);
            const bool start = (game & kButtonStart) != 0, back = (game & kButtonBack) != 0;
            seen.start_presses += start && !start_was;
            seen.back_presses += back && !back_was;
            start_was = start, back_was = back;
        }
    }
    return seen;
}

}  // namespace

int main() {
    for (const uint64_t poll : {16ull, 22ull, 33ull}) {  // the game at 60, 45, 30 polls per second
        for (uint64_t phase = 0; phase < poll; phase += 3) {
            // A press of any length is one press for the game, never the menu: one a little over kComboMs was lost.
            for (uint64_t ms = 20; ms <= 400; ms += 5) {
                const Seen start = run(kButtonStart, ms, 16, poll, phase);
                CHECK(start.start_presses == 1 && start.back_presses == 0 && start.menus == 0);
                const Seen back = run(kButtonBack, ms, 16, poll, phase);
                CHECK(back.back_presses == 1 && back.start_presses == 0 && back.menus == 0);
            }
            // Both together: the menu, once, and the game sees neither.
            const Seen both = run(kButtonStart | kButtonBack, 200, 16, poll, phase);
            CHECK(both.menus == 1 && both.start_presses == 0 && both.back_presses == 0);
        }
    }
    return test_result();
}
