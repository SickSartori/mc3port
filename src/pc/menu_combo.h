#pragma once

#include <cstdint>

namespace xport::pc {

constexpr uint16_t kButtonStart = 0x10, kButtonBack = 0x20;  // the same bits on the Xbox and in XInput

// Back+Start opens the in-game menu; the game sees neither. The two are watched from every frame the port shows as well
// as from the game's own polls, so a tap is seen whatever the game's pace: the menu opens when both are down, or when
// one goes down within kComboMs of the other. Meanwhile the game gets neither button for up to kComboMs after it went
// down. A press let go before the game has had it for kReplayMs reaches the game afterwards, held until kReplayMs after
// the release: a press a little longer than kComboMs was shown for a few ms only, between two of the game's polls, and
// lost (issue 35). A longer hold reaches it as usual.
constexpr uint64_t kComboMs = 150, kReplayMs = 80;

struct MenuCombo {
    uint64_t back_at = 0, start_at = 0;  // when each went down (0: never)
    bool back_down = false, start_down = false;
    bool fired = false;                           // the menu was opened; until both are let go
    uint64_t back_replay = 0, start_replay = 0;  // a lone press is shown to the game until then (0: none)
};

// Follows the controller's buttons; true when the menu is to open.
inline bool combo_track(MenuCombo& c, uint16_t buttons, uint64_t now) {
    const bool back = (buttons & kButtonBack) != 0, start = (buttons & kButtonStart) != 0;
    if (back && !c.back_down) c.back_at = now;
    if (start && !c.start_down) c.start_at = now;
    if (!back && c.back_down && !c.fired && now - c.back_at < kComboMs + kReplayMs) c.back_replay = now + kReplayMs;
    if (!start && c.start_down && !c.fired && now - c.start_at < kComboMs + kReplayMs) c.start_replay = now + kReplayMs;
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

// What the game sees of Back and Start.
inline uint16_t combo_filter(const MenuCombo& c, uint16_t buttons, uint64_t now) {
    if (c.fired || (c.back_down && now - c.back_at < kComboMs)) buttons &= ~kButtonBack;
    if (c.fired || (c.start_down && now - c.start_at < kComboMs)) buttons &= ~kButtonStart;
    if (now < c.back_replay && !c.back_down && !c.fired) buttons |= kButtonBack;
    if (now < c.start_replay && !c.start_down && !c.fired) buttons |= kButtonStart;
    return buttons;
}

}  // namespace xport::pc
