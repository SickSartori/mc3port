// The fixed frame step: whole units at a steady pace, the frames' real time when the PC does not keep it.

#include <initializer_list>

#include "pc/frame_step.h"
#include "test.h"

using namespace xport::pc;

int main() {
    const auto feed = [](FramePace& pace, std::initializer_list<float> frames, int times) {
        float step = 0;
        for (int i = 0; i < times; ++i)
            for (const float f : frames) step = pace.add(f);
        return step;
    };
    const auto near_to = [](float a, float b, float off) { return std::fabs(a - b) <= off; };
    FramePace pace;
    CHECK(feed(pace, {1}, 7) == 0);  // not known yet
    CHECK(pace.add(1) == 1);
    feed(pace, {1}, 60);
    CHECK(pace.add(2) == 1);  // one late frame: nothing changes
    feed(pace, {1}, 40);
    float most = 0;  // a burst of late frames: no jump to the double step (rounded, this was 1/30 s), then back
    for (const float f : {2.0f, 1.0f, 2.0f, 1.0f, 2.0f, 1.0f, 1.0f, 1.0f}) most = std::max(most, pace.add(f));
    CHECK(most > 1 && most < 1.15f);
    CHECK(feed(pace, {1}, 40) == 1);
    // 90 of 120 frames a second (and 45 of 60): the game's time is the real one, and the step does not wander.
    CHECK(near_to(feed(pace, {1, 1, 2}, 30), 4.0f / 3, 0.05f));
    const float held = pace.add(1);
    CHECK(feed(pace, {1, 2, 1}, 40) == held);
    CHECK(near_to(feed(pace, {1, 1, 1, 1, 2}, 30), 1.2f, 0.06f));  // 100 of 120
    CHECK(near_to(feed(pace, {1, 2}, 30), 1.5f, 0.06f));
    CHECK(feed(pace, {2}, 40) == 2);  // a steady half: whole again
    CHECK(feed(pace, {1}, 8) == 1);   // clearly faster: at once
    feed(pace, {1}, 30);
    CHECK(feed(pace, {3}, 8) == 3);   // clearly slower: at once
    CHECK(feed(pace, {0.5f}, 40) == 1);  // never under the shortest step
    // Uneven frames below 30 fps (17 fps on average here): the time of the long ones counts too.
    feed(pace, {1, 1, 7, 1, 7}, 20);
    float passed = 0;
    for (int i = 0; i < 40; ++i)
        for (const float f : {1.0f, 1.0f, 7.0f, 1.0f, 7.0f}) passed += pace.add(f);
    CHECK(near_to(passed / 200, 3.4f, 0.1f));
    CHECK(feed(pace, {1, 1, 7, 1, 7}, 20) > 2.5f);
    for (int i = 0; i < 40; ++i) pace.add(i % 2 ? 7.0f : 1.0f, 4, false);
    CHECK(near_to(pace.add(1, 4, false), 2.5f, 0.2f));  // in a menu: four of the shortest at most
    CHECK(feed(pace, {30}, 40) == 4);     // never over the longest step
    CHECK(feed(pace, {1}, 40) == 1);
    CHECK(pace.add(60) < 1.15f);          // a hitch of a second at a steady pace: hardly seen after it
    pace.restart();
    CHECK(pace.add(2) == 0);

    // A clock's whole sixtieths, from steps of 1/30, 1/60 and 1/120 s: 2, 1 and every other frame 1.
    float clock = 0;
    uint32_t total = 0;
    for (int i = 0; i < 120; ++i, clock += 1.0f / 120) total += whole_steps_passed(clock, 1.0f / 120, 60);
    CHECK(total == 60);
    CHECK(whole_steps_passed(10.0f, 1.0f / 30, 60) == 2);
    CHECK(whole_steps_passed(10.0f, 1.0f / 60, 60) == 1);
    CHECK(whole_steps_passed(10.0f, 1.0f / 30, 30) == 1);
    CHECK(whole_steps_passed(10.0f, 0, 60) == 0);

    // A filter's share for part of a frame: two halves or four quarters make the whole share, one frame the share.
    CHECK(std::fabs(share_over(0.2f, 1) - 0.2f) < 1e-6f);
    const float half = share_over(0.2f, 0.5f), quarter = share_over(0.2f, 0.25f);
    CHECK(std::fabs((1 - half) * (1 - half) - 0.8f) < 1e-6f);
    CHECK(std::fabs(std::pow(1 - quarter, 4.0f) - 0.8f) < 1e-6f);
    CHECK(share_over(0.2f, 0) == 0);
    CHECK(share_over(1, 0.25f) == 1);
    CHECK(share_over(0, 1) == 0);
    return test_result();
}
