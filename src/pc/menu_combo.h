#pragma once

#include <cstdint>

namespace xport::pc {

constexpr uint16_t kButtonStart = 0x10, kButtonBack = 0x20;  // the same bits on the Xbox and in XInput

// Back+Start opens the in-game menu; the game sees neither. The two are watched from every frame the port shows as well
// as from the game's own polls, so a tap is seen whatever the game's pace: the menu opens when both are down, or when
// one goes down within kComboMs of the other. Meanwhile the game gets neither button for up to kComboMs after it went
// down. A press let go before the game has had it for kReplayMs reaches the game afterwards, until it has: whether the
// press was a little longer than kComboMs, shown for a few ms only between two of the game's polls, or the game was
// busy and did not poll (issue 35). A press the game has not asked for within kStaleMs is given up.
constexpr uint64_t kComboMs = 150, kReplayMs = 80, kStaleMs = 1000;

struct MenuCombo {
    uint64_t back_at = 0, start_at = 0;  // when each went down (0: never)
    bool back_down = false, start_down = false;
    bool fired = false;                           // the menu was opened; until both are let go
    uint64_t back_shown = 0, start_shown = 0;    // when the game first read this press (0: not yet)
    uint64_t back_replay = 0, start_replay = 0;  // when a press the game still wants was let go (0: none)
};

// Follows the controller's buttons; true when the menu is to open.
inline bool combo_track(MenuCombo& c, uint16_t buttons, uint64_t now) {
    const bool back = (buttons & kButtonBack) != 0, start = (buttons & kButtonStart) != 0;
    if (back && !c.back_down) c.back_at = now, c.back_shown = c.back_replay = 0;
    if (start && !c.start_down) c.start_at = now, c.start_shown = c.start_replay = 0;
    if (!back && c.back_down && !c.fired && (!c.back_shown || now - c.back_shown < kReplayMs)) c.back_replay = now;
    if (!start && c.start_down && !c.fired && (!c.start_shown || now - c.start_shown < kReplayMs)) c.start_replay = now;
    c.back_down = back;
    c.start_down = start;
    const bool back_recent = c.back_at != 0 && now - c.back_at < kComboMs;
    const bool start_recent = c.start_at != 0 && now - c.start_at < kComboMs;
    bool open = false;
    if (!c.fired && ((back && start) || (start && back_recent) || (back && start_recent))) {
        c.fired = open = true;
        c.back_replay = c.start_replay = 0;
    }
    if (c.fired && !back && !start) c.fired = false;
    return open;
}

// Whether a press let go at `released` is still to be shown to a game that first read it at `shown`.
inline bool combo_owed(uint64_t released, uint64_t shown, uint64_t now) {
    return released != 0 && (shown ? now - shown < kReplayMs : now - released < kStaleMs);
}

// What the game sees of Back and Start. Only for the game's own polls: it notes what the game has been given.
inline uint16_t combo_filter(MenuCombo& c, uint16_t buttons, uint64_t now) {
    if (c.fired || (c.back_down && now - c.back_at < kComboMs)) buttons &= ~kButtonBack;
    if (c.fired || (c.start_down && now - c.start_at < kComboMs)) buttons &= ~kButtonStart;
    if (combo_owed(c.back_replay, c.back_shown, now) && !c.back_down && !c.fired) buttons |= kButtonBack;
    if (combo_owed(c.start_replay, c.start_shown, now) && !c.start_down && !c.fired) buttons |= kButtonStart;
    if ((buttons & kButtonBack) && !c.back_shown) c.back_shown = now;
    if ((buttons & kButtonStart) && !c.start_shown) c.start_shown = now;
    return buttons;
}

}  // namespace xport::pc
