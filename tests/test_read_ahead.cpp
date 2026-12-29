// The music's next piece, read ahead: the same bytes as read from the disc, and only when they are the ones asked.

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <thread>
#include <vector>

#include "pc/read_ahead.h"
#include "test.h"

using namespace xport::pc;

int main() {
    std::vector<uint8_t> disc(1000);
    for (size_t i = 0; i < disc.size(); ++i) disc[i] = static_cast<uint8_t>(i * 7);
    const ReadAhead::Read read = [&disc](uint64_t offset, void* to, size_t size) {
        const size_t count = offset < disc.size() ? std::min<size_t>(size, disc.size() - offset) : 0;
        std::memcpy(to, disc.data() + offset, count);
        return count;
    };
    std::vector<uint8_t> out(400);
    const auto same = [&](uint64_t offset, size_t size) { return std::memcmp(out.data(), disc.data() + offset, size) == 0; };

    ReadAhead ahead;
    CHECK(!ahead.take(0, 0, out.data(), 10));  // nothing asked yet

    ahead.ask(1, 100, 300, read);
    ahead.read_next();
    CHECK(ahead.take(1, 100, out.data(), 300) && same(100, 300));
    CHECK(ahead.take(1, 100, out.data(), 120) && same(100, 120));  // a song's last piece is shorter
    CHECK(ahead.take(1, 150, out.data(), 50) && same(150, 50));
    CHECK(!ahead.take(2, 100, out.data(), 300));  // another file
    CHECK(!ahead.take(1, 500, out.data(), 100));  // another song
    CHECK(!ahead.take(1, 90, out.data(), 100));
    CHECK(!ahead.take(1, 350, out.data(), 100));

    ahead.ask(1, 900, 300, read);  // past the end of the file
    ahead.read_next();
    CHECK(ahead.take(1, 900, out.data(), 100) && same(900, 100));
    CHECK(!ahead.take(1, 900, out.data(), 101));

    ahead.ask(1, 0, 100, [](uint64_t, void*, size_t) { return size_t{0}; });  // a read that fails
    ahead.read_next();
    CHECK(!ahead.take(1, 0, out.data(), 100));

    // A piece being read is waited for; one that is not wanted any more is not.
    std::atomic<bool> go{false}, reading{false};
    const ReadAhead::Read slow = [&](uint64_t offset, void* to, size_t size) {
        reading = true;
        while (!go) std::this_thread::yield();
        return read(offset, to, size);
    };
    ahead.ask(1, 200, 100, slow);
    std::thread reader([&ahead] {
        for (int i = 0; i < 3; ++i) ahead.read_next();
    });
    while (!reading) std::this_thread::yield();
    CHECK(!ahead.take(1, 600, out.data(), 100));  // at once, with the reader still held
    std::thread let_go([&go] {
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
        go = true;
    });
    CHECK(ahead.take(1, 200, out.data(), 100) && same(200, 100));
    let_go.join();

    go = false;
    reading = false;
    ahead.ask(1, 300, 100, slow);
    while (!reading) std::this_thread::yield();
    ahead.ask(1, 700, 100, read);  // the song changed while its piece was being read
    go = true;
    CHECK(ahead.take(1, 700, out.data(), 100) && same(700, 100));
    CHECK(!ahead.take(1, 300, out.data(), 100));
    reader.join();

    // Songs read in turns, in the order of issue 68's log: a song's next piece is there however many started since, up
    // to four, and a new song takes the place of the one read the longest ago.
    SongsAhead songs;
    const auto play = [&](uint64_t offset) {
        const int song = songs.take(1, offset, out.data(), 10);
        if (song >= 0) CHECK(same(offset, 10));
        songs.read_next(songs.ask(song, 1, offset + 10, 10, read));
        return song >= 0;
    };
    CHECK(!play(100) && !play(200) && play(110) && play(210) && play(120) && play(220));
    CHECK(!play(300) && play(230) && play(130) && play(240) && play(310) && play(140) && play(250) && play(320));
    CHECK(!play(400) && play(150) && play(260) && play(330) && play(410));
    CHECK(!play(500) && !play(160) && play(340) && play(420) && play(510));  // the fifth took the first one's place
    return test_result();
}
