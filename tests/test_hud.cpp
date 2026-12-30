// mc3port's HUD leaves the game's dials out from the first frame they are drawn in, and nothing else of that frame.
// The pieces are those of a drive's first frame and of a split screen race's, as logged on 31 Dec 2026.
#include "pc/hud.h"
#include "pc/log.h"
#include "pc/renderer_d3d11.h"
#include "pc/settings.h"
#include "test.h"

namespace xport::pc {  // what hud.cpp asks of the rest of the port
float setting(const char* key) { return std::string(key) == "hud_style" ? 1.0f : 0.0f; }
float setting_at_start(const char* key) { return setting(key); }
void log_line(const char*, ...) {}
void renderer_replacement_folder(const char*) {}
float renderer_aspect() { return 16.0f / 9; }
ShownPicture renderer_shown_picture() { return {0, 0, 720, 480, 0, 0, 1280, 720, 720, 480}; }
}  // namespace xport::pc

using namespace xport::pc;

struct Piece {
    bool left_half, program;
    uint32_t texture;
    float x, y, width, height, u0, v0, u1, v1, alpha;
    bool dial;  // the game's dials: left out
};

// Whether every piece of the frame was left out or drawn as it should.
bool frame_as_expected(const std::vector<Piece>& frame) {
    bool good = true;
    for (const Piece& p : frame) {
        HudQuad q{p.left_half, p.program, p.texture, {p.x, p.x + p.width, p.x + p.width, p.x},
                  {p.y, p.y, p.y + p.height, p.y + p.height}, {p.u0, p.u1, p.u1, p.u0}, {p.v0, p.v0, p.v1, p.v1},
                  {1, 0.5f, 0, p.alpha}};
        if (hud_take_quad(q) == p.dial) continue;
        std::printf("the piece at %.0f,%.0f of %.0f x %.0f is %s\n", p.x, p.y, p.width, p.height, p.dial ? "drawn" : "left out");
        good = false;
    }
    hud_frame_shown();
    return good;
}

int main() {
    // A drive in the city with one player, nitrous and a special ability; the clock's digits are a race's.
    const std::vector<Piece> drive = {
        {false, true, 0x10, 609, 130, 44, 235, 0, 0, 0.172f, 0.918f, 0.30f, true},             // the slipstream's track
        {false, true, 0x10, 609, 347, 44, 0, 0.184f, 0.070f, 0.355f, 0.070f, 1, true},         // its charge, none
        {false, true, 0x10, 618, 188, 80, 160, 0.375f, 0.070f, 0.688f, 0.695f, 1, true},       // the nitrous
        {false, true, 0x20, 497, 39, 26, 24, 0.527f, 0.246f, 0.724f, 0.427f, 1, false},        // a digit of the clock
        {false, true, 0x20, 608, 79, 13, 12, 0.004f, 0.645f, 0.201f, 0.826f, 1, false},        // a letter, near the circle's place
        {false, true, 0x60, 462, 367, 32, 32, 0, 0, 1, 1, 1, false},                           // a whole square picture
        {false, true, 0x30, 577, 291, 63, 63, 0, 0, 0.625f, 0.625f, 0.74f, true},              // the rev counter's face
        {false, false, 0x30, 593, 322, 26, 12, 0.828f, 0, 0.891f, 0.250f, 0.74f, true},        // its needle
        {true, true, 0x10, 58, 131, 43, 221, 0.027f, 0, 0.195f, 0.863f, 0.30f, true},          // the special ability's track
        {true, true, 0x10, 58, 343, 43, 0, 0.207f, 0.043f, 0.375f, 0.043f, 1, true},           // its charge, none
        {false, true, 0x40, 634, 341, 40, 44, 0.016f, 0.648f, 0.328f, 0.992f, 0.50f, true},    // the gear's circle
        {false, true, 0x40, 643, 352, 21, 19, 0.500f, 0.852f, 0.664f, 1, 1, true},             // the gear
        {false, true, 0x50, 541, 355, 108, 108, 0, 0, 0.844f, 0.844f, 0.90f, true},            // the speedometer's face
        {false, false, 0x50, 562, 403, 44, 39, 0.883f, 0, 0.953f, 0.391f, 0.90f, true},        // its needle
        {true, false, 0x70, 48, 326, 127, 127, 0.5f, 0.5f, 1, 1, 1, false},                    // the radar
    };
    hud_speed(0, 0, 175);  // the game is about to draw them
    CHECK(frame_as_expected(drive));
    hud_speed(0, 0, 175);
    CHECK(frame_as_expected(drive));
    CHECK(!hud_boxes().empty());  // read by now

    // Gone for a menu: a picture with a face's shape is drawn, the game not drawing its dials.
    for (int i = 0; i < 40; ++i) hud_frame_shown();
    CHECK(hud_boxes().empty());
    CHECK(frame_as_expected({{false, true, 0x80, 541, 355, 108, 108, 0, 0, 0.844f, 0.844f, 1, false}}));

    // Split screen, the lower player's half: smaller, on textures not seen yet.
    hud_speed(1, 0, 175);
    CHECK(frame_as_expected({{false, true, 0x11, 619, 268, 44, 192, 0, 0, 0.172f, 0.918f, 0.30f, true},
                             {false, true, 0x21, 518, 256, 19, 17, 0.527f, 0.246f, 0.724f, 0.427f, 1, false},
                             {false, true, 0x31, 614, 330, 40, 40, 0, 0, 0.625f, 0.625f, 0.74f, true},
                             {false, false, 0x31, 624, 350, 16, 5, 0.828f, 0, 0.891f, 0.250f, 0.74f, true},
                             {false, true, 0x41, 636, 366, 24, 26, 0.016f, 0.648f, 0.328f, 0.992f, 0.50f, true},
                             {false, true, 0x41, 640, 371, 15, 14, 0.500f, 0.852f, 0.664f, 1, 1, true},
                             {false, true, 0x51, 573, 372, 76, 76, 0, 0, 0.844f, 0.844f, 0.90f, true}}));

    // Its first song's title waits through "Player 1 press START" for the race; with one player it shows at once.
    for (int i = 0; i < 40; ++i) hud_frame_shown();
    hud_speed(1, 0, 175);
    hud_song_title("a song");
    CHECK(!hud_song_title_shown());
    for (int i = 0; i < 1000; ++i) hud_frame_shown();
    CHECK(!hud_song_title_shown());
    hud_speed(0, 0, 175);
    frame_as_expected(drive);
    frame_as_expected(drive);
    CHECK(hud_song_title_shown());
    for (int i = 0; i < 1000; ++i) hud_frame_shown();
    hud_song_title("another");
    CHECK(hud_song_title_shown());
    return test_result();
}
