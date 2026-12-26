// The legal screen's reader (src/pc/legal_screen.h) on files it cannot draw: it says why and reads nothing out of
// bounds. It needs no game file; the screen itself is compared with the game's frames by hand.

#include <cstring>
#include <random>

#include "pc/legal_screen.h"
#include "test.h"

using namespace xport::pc;

int main() {
    const auto refused = [](const char* path, const std::vector<uint8_t>& file) {
        LegalPage page;
        std::string why;
        return !legal_page_read(path, file, page, why) && !why.empty();
    };
    const char* it = R"(d:\flash\legal_it_x.xbck)";
    CHECK(refused(R"(d:\flash\legal_x.xbck)", std::vector<uint8_t>(0x2000)));  // a language not measured
    CHECK(refused(it, {}));
    CHECK(refused(it, std::vector<uint8_t>(0x2000)));

    // Noise with, here and there, what the reader looks for: texture headers, font markers and text records.
    std::mt19937 random(1);
    const uint8_t texture[] = {0x01, 0x00, 0x04, 0x00}, font[] = {0xA0, 0xD7, 0x08, 0x00, 0x05},
                  text[] = {0x02, 0x00, 0, 0, 0, 0xFF, 0x01, 0x00};
    for (int round = 0; round < 200; ++round) {
        std::vector<uint8_t> file(0x1000 + random() % 0x3000);
        for (uint8_t& byte : file) byte = static_cast<uint8_t>(random() % (round % 2 ? 256 : 8));
        for (int i = 0; i < 40; ++i) {
            const size_t at = (random() % (file.size() - 16)) & ~size_t{3};
            if (i % 3 == 0) std::memcpy(file.data() + at, texture, sizeof(texture));
            if (i % 3 == 1) std::memcpy(file.data() + at, font, sizeof(font));
            if (i % 3 == 2) std::memcpy(file.data() + at, text, sizeof(text));
        }
        CHECK(refused(it, file));
    }

    // The byte of the game's own screen that ends its fade in: found by the instructions around it, nothing elsewhere.
    const uint8_t condition[] = {0x96, 2, 0, 8, 6, 0x4E, 0x96, 9, 0, 6, 0, 0, 0, 0, 0, 0, 0, 0, 0x49, 0x12};
    std::vector<uint8_t> movie(0x2000);
    CHECK(legal_fade_byte(movie) == SIZE_MAX);
    CHECK(legal_fade_byte({}) == SIZE_MAX);
    std::memcpy(movie.data() + 0x1234, condition, sizeof(condition));
    CHECK(legal_fade_byte(movie) == 0x1238);
    return test_result();
}
