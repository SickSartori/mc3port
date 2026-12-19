// The garage's palette tinted as the city's was (src/pc/decal_pages.cpp), on made-up palettes: no game bytes.

#include <algorithm>
#include <cstdlib>
#include <cstring>

#include "pc/decal_pages.h"
#include "test.h"

using namespace xport::pc;

namespace {

// Entries as a vinyl's are: one of the two colour masks, or the grey, with an alpha.
void made_up(uint8_t* palette, uint32_t seed) {
    for (int i = 0; i < 256; ++i) {
        seed = seed * 1103515245u + 12345u;
        uint8_t* e = palette + 4 * i;
        std::memset(e, 0, 4);
        e[(seed >> 8) % 3] = static_cast<uint8_t>(seed >> 16);
        if ((seed >> 4 & 7) == 0) e[2] = static_cast<uint8_t>(seed >> 12);
        e[3] = static_cast<uint8_t>(seed >> 24);
    }
}

// The game's own arithmetic (0xF5830), in single precision as there.
void game_tint(const uint8_t* e, const float a[4], const float b[4], uint8_t* bgra) {
    const float k = 1.0f / 255.0f, m1 = e[0] * k, m2 = e[1] * k, grey = e[2] * k, alpha = e[3] * k;
    float c[4];
    for (int i = 0; i < 4; ++i) c[i] = std::min(std::max(a[i] * m1 + b[i] * m2, 0.0f), 1.0f);
    bgra[2] = static_cast<uint8_t>(((0.5f - c[0]) * grey + c[0]) * 255.0f);
    bgra[1] = static_cast<uint8_t>(((0.5f - c[1]) * grey + c[1]) * 255.0f);
    bgra[0] = static_cast<uint8_t>(((0.5f - c[2]) * grey + c[2]) * 255.0f);
    bgra[3] = static_cast<uint8_t>(((1.0f - c[3]) * grey + c[3]) * alpha * 255.0f);
}

}  // namespace

int main() {
    uint8_t city[1024], garage[1024], other[1024], shown[1024], out[1024], expected[1024];
    made_up(city, 1), made_up(garage, 2), made_up(other, 3);
    const float colours[3][2][4] = {{{1, 1, 1, 1}, {1, 1, 1, 1}},
                                    {{0.9f, 0.1f, 0.05f, 1}, {0.2f, 0.3f, 1, 0.6f}},
                                    {{0, 0, 0, 1}, {1, 0.8f, 0, 1}}};
    for (const auto& pair : colours) {
        for (int i = 0; i < 256; ++i) {
            game_tint(city + 4 * i, pair[0], pair[1], shown + 4 * i);
            game_tint(garage + 4 * i, pair[0], pair[1], expected + 4 * i);
        }
        CHECK(decal_palette(city, shown, garage, out));
        int worst = 0;
        for (int i = 0; i < 1024; ++i) worst = std::max(worst, std::abs(out[i] - expected[i]));
        CHECK(worst <= 2);
        CHECK(!decal_palette(other, shown, garage, out));  // not that picture's palette
    }
    // Entries whose two masks add up to more than 1 (the game clamps them): the vinyl of a tC in the city had some,
    // and the fit's alpha colours went wrong with them.
    uint8_t heavy[1024];
    made_up(heavy, 4);
    for (int i = 0; i < 256; i += 3) heavy[4 * i] = 136, heavy[4 * i + 1] = 128, heavy[4 * i + 2] = 57, heavy[4 * i + 3] = 254;
    const float opaque[2][4] = {{1, 1, 1, 1}, {0, 0, 0, 1}};  // a white vinyl on black
    for (int i = 0; i < 256; ++i) {
        game_tint(heavy + 4 * i, opaque[0], opaque[1], shown + 4 * i);
        game_tint(garage + 4 * i, opaque[0], opaque[1], expected + 4 * i);
    }
    CHECK(decal_palette(heavy, shown, garage, out));
    int worst_heavy = 0;
    for (int i = 0; i < 1024; ++i) worst_heavy = std::max(worst_heavy, std::abs(out[i] - expected[i]));
    CHECK(worst_heavy <= 2);
    // A vinyl with its own colours: red and blue swapped, nothing else.
    for (int i = 0; i < 256; ++i) shown[4 * i] = city[4 * i + 2], shown[4 * i + 1] = city[4 * i + 1], shown[4 * i + 2] = city[4 * i], shown[4 * i + 3] = city[4 * i + 3];
    CHECK(decal_palette(city, shown, garage, out));
    CHECK(out[0] == garage[2] && out[2] == garage[0] && out[3] == garage[3] && out[1021] == garage[1021]);
    return test_result();
}
