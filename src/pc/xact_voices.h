#pragma once

#include <cstdint>

namespace xport::pc {

// True once 40 voices or fewer have been free for 10 s on end, and again every 5 minutes while that lasts. A big crash
// takes nearly all of them for a second or two, which is as the game is. `report_at` starts at 0.
inline bool voices_running_out(uint32_t free, uint64_t now_ms, uint64_t& report_at) {
    if (free > 40) {
        report_at = 0;
    } else if (!report_at) {
        report_at = now_ms + 10'000;
    } else if (now_ms >= report_at) {
        report_at = now_ms + 300'000;
        return true;
    }
    return false;
}

}  // namespace xport::pc
