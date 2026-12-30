#pragma once

#include <chrono>
#include <thread>

namespace xport::pc {

// Takes `outer` while holding `held`, where other threads take them the other way round: waiting for `outer` with `held` in
// hand could wait for good, each for the other. While it is busy `held` is given back for a moment, and if what `held`
// guards has changed by then (`wanted`) the answer is false, with `held` alone.
template <class Held, class Outer, class Wanted>
bool lock_outer(Held& held, Outer& outer, Wanted wanted) {
    while (!outer.try_lock()) {
        held.unlock();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        held.lock();
        if (!wanted()) return false;
    }
    return true;
}

}  // namespace xport::pc
