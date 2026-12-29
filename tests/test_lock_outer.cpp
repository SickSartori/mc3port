// A playlist's thread and the game's take the same two locks in opposite orders (issue 74): neither may wait for good.

#include "pc/lock_outer.h"
#include "test.h"

#include <cstdlib>
#include <future>
#include <mutex>

using namespace xport::pc;

// Whether another thread could take it now.
bool is_free(std::mutex& lock) {
    return std::async(std::launch::async, [&] { return std::unique_lock<std::mutex>(lock, std::try_to_lock).owns_lock(); }).get();
}

int main() {
    std::thread([] {
        std::this_thread::sleep_for(std::chrono::seconds(5));
        std::puts("FAILED: the two threads wait for each other");
        std::fflush(stdout);
        std::_Exit(1);
    }).detach();

    // The game's thread has `outer` and waits for `held`: it gets it, then both are the playlist's.
    for (const bool wanted : {true, false}) {
        std::mutex held, outer;
        std::promise<void> outer_taken;
        bool stopped = false;
        held.lock();
        std::thread game([&] {
            std::lock_guard<std::mutex> first(outer);
            outer_taken.set_value();
            std::lock_guard<std::mutex> second(held);
            stopped = true;
        });
        outer_taken.get_future().wait();
        CHECK(lock_outer(held, outer, [&] { return wanted || !stopped; }) == wanted);
        CHECK(stopped);
        game.join();
        CHECK(!is_free(held));
        CHECK(is_free(outer) == !wanted);
        if (wanted) outer.unlock();
        held.unlock();
    }
    return test_result();
}
