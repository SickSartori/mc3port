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
        bool credit = false;  // the port's own line, drawn brighter than the game's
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
// The last kLegalHold frames the scroll slows down evenly to kLegalSlow a frame, the credit up: it keeps moving, as a
// screen that stood still looked stuck (8 Dec 2026).
constexpr float kLegalHold = 50, kLegalSlow = 0.6f;

// How far up the lines have gone at `frame`: `speed` a frame, then slowing down over the last kLegalHold frames.
inline float legal_travel(const LegalPage& page, float frame) {
    const float steady = page.end - kLegalHold;
    if (frame <= steady) return page.speed * frame;
    const float t = frame - steady > kLegalHold ? kLegalHold : frame - steady;
    return page.speed * steady + page.speed * t - (page.speed - kLegalSlow) * t * t / (2 * kLegalHold);
}

// `path` is the file the game opened. False, with `why`, for a file this cannot draw as the game does.
bool legal_page_read(std::string_view path, const std::vector<uint8_t>& file, LegalPage& page, std::string& why);

// Where the game's own screen, as drawn from `file`, has the byte to change into kLegalFadeUntil: SIZE_MAX if it is not
// there. Its program fades it in only until the game has loaded, which on a fast PC comes first: the screen stayed half
// faded in, its dark strips see-through and a black line where two of them meet (issue 36). It has to look at whether
// the lines have scrolled by: its name 7, `scrollstatus`, instead of 6, `StartOfTransitionOut`.
constexpr uint8_t kLegalFadeUntil = 7;
size_t legal_fade_byte(const std::vector<uint8_t>& file);

}  // namespace xport::pc
