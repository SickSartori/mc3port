// The fixed frame step: whole sixtieths, changed only when the frames clearly change pace.

#include "pc/frame_step.h"
#include "test.h"

using namespace xport::pc;

int main() {
    CHECK(step_sixtieths(0, 1.2f) == 1);   // first measurement: the nearest, at least one
    CHECK(step_sixtieths(0, 0.4f) == 1);
    CHECK(step_sixtieths(0, 2.2f) == 2);
    CHECK(step_sixtieths(1, 1.6f) == 1);   // a few late frames: still 1/60 s (rounded, this was 1/30)
    CHECK(step_sixtieths(1, 1.74f) == 1);
    CHECK(step_sixtieths(1, 1.8f) == 2);   // clearly slower: 1/30 s
    CHECK(step_sixtieths(2, 1.45f) == 2);  // just back under 1.5: stays
    CHECK(step_sixtieths(2, 1.35f) == 1);  // clearly back to 60 fps
    CHECK(step_sixtieths(2, 3.0f) == 3);   // much slower: straight to 1/20 s
    CHECK(step_sixtieths(3, 1.0f) == 1);   // back to full speed in one go

    // A clock's whole sixtieths, from steps of 1/30, 1/60 and 1/120 s: 2, 1 and every other frame 1.
    float clock = 0;
    uint32_t total = 0;
    for (int i = 0; i < 120; ++i, clock += 1.0f / 120) total += whole_steps_passed(clock, 1.0f / 120, 60);
    CHECK(total == 60);
    CHECK(whole_steps_passed(10.0f, 1.0f / 30, 60) == 2);
    CHECK(whole_steps_passed(10.0f, 1.0f / 60, 60) == 1);
    CHECK(whole_steps_passed(10.0f, 1.0f / 30, 30) == 1);
    CHECK(whole_steps_passed(10.0f, 0, 60) == 0);
    return test_result();
}
