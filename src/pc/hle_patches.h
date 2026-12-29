#pragma once

#include <cstdint>

#include "core/xbe.h"

namespace xport::pc {

// Replaces XDK library functions that drive hardware the port does not emulate (the USB host controller behind
// the controllers and memory units) with host implementations. Addresses are specific to the PAL disc's XBE;
// every patch checks the original bytes first and is skipped, with a log line, if they differ.
void apply_hle_patches(const Xbe& xbe);

// The career's money in the game's memory, or nullptr when no career is loaded.
int32_t* career_money();

// Whether a replay is being shown (the race played again from its recorded inputs).
bool replay_playing();

// The cheats of the in-game menu. They last until the game closes; nothing of them is saved.
enum class Cheat {
    kInfiniteNitro,  // 0 or 1: the players' bottles are full again at each use
    kNoDamage,       // 0 or 1: the game's code "ontheroad"
    kAbility,        // -1 each vehicle's own, 0 Zone, 1 Agro, 2 Roar: the codes "allin", "dfens" and "Rjnr"
};
int cheat(Cheat which);
void set_cheat(Cheat which, int value);

// The display showed a new game frame, `vblanks` vertical blanks after the previous one: the game's fixed time step
// follows how long its frames really stay on screen (see hle_patches.cpp, frame step).
void time_frame_shown(uint32_t vblanks);

// Logs who holds XACT's voices when few are left; with MC3_TRACE_XACT=1 also every 10 s.
void watch_xact_voices();

}  // namespace xport::pc
