#pragma once

// mc3port's legal screen (setting legal_screen): the game's own, drawn again from the pieces in its Flash file on the
// player's disc (flash\legal_<language>_x.xbck: its font, its lines and its pictures), so the port's credit can be one
// more paragraph of the scroll, lettered as the rest. This reads and lays out; launcher_ui.cpp draws.
//
// Everything is in the game's 720 x 480. Where the game keeps its sizes and times is in the movie's own program, not
// read here: they were measured on its screen, frame by frame, for the five files of the European disc.

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "pc/launcher_art.h"  // DxtImage

namespace xport::pc {

struct LegalPage {
    struct Letter {
        uint32_t atlas;
        float x, y, width, height;  // before scrolling
        float u0, v0, u1, v1;
    };
    struct Atlas {
        uint32_t side = 0;
        std::vector<uint8_t> coverage;  // side x side, one byte per pixel
    };
    std::vector<Atlas> atlases;
    std::vector<Letter> letters;
    DxtImage star, dolby, logo;      // the R* and Dolby Digital pictures scroll with the lines; the logo stays
    float star_x = 0, star_y = 0, dolby_y = 0;  // top left corners, before scrolling
    float speed = 0;                 // the scroll goes up this much a frame, from kLegalScrollStart
    float end = 0;                   // the frame the screen has faded to black by
};

constexpr float kLegalScrollStart = 276.4f;  // how far down the lines are at the screen's first frame
constexpr float kLegalFadeFrames = 13;       // in from black, and out to it

// `path` is the file the game opened. False, with `why`, for a file this cannot draw as the game does.
bool legal_page_read(std::string_view path, const std::vector<uint8_t>& file, LegalPage& page, std::string& why);

}  // namespace xport::pc
