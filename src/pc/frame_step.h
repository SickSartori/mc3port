#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace xport::pc {

// The fixed step, from the time the last frames stayed on screen, in units of the shortest step (1/60 s, 1/120 s at
// 120 fps). A whole number of units while the frames come at a steady pace, and what they really take when they do not:
// kept whole (until 0.4.4), a PC that made 90 of 120 frames a second ran the game at 75% of its speed (issue 58).
// Rounded at the half, a few late frames (a burst of new textures entering the city) took the step from 1/60 to 1/30 s
// and back: a jump in the picture, the micro stutter of the 0.3.6 reports. Over 32 frames one late frame changes
// nothing and a few change the step by their share only.
class FramePace {
public:
    // A frame shown for `units`. The step to use from now on, `longest` at most; 0 until 8 frames are known.
    // One frame counts for four steps at most, so that a hitch does not speed the game up after it. In a race four of
    // the step in use, not of the shortest: below 30 fps with uneven frames every third one is longer than 4/60 s, and
    // the time cut from them ran the game at 80% of its speed. Not in the menus: there the longer steps repeated a
    // D-pad tap of 0.2 s.
    float add(float units, float longest = 4, bool race = true) {
        units = std::min(units, race ? 4 * std::max(1.0f, step_) : 4.0f);
        if (count_ == kLong) {
            std::copy(last_ + 1, last_ + kLong, last_);
            --count_;
        }
        last_[count_++] = units;
        if (count_ < kShort) return 0;
        // A new pace (a loading screen's end): only the last 8 frames count, until all of them are of the new one.
        if (std::fabs(average(kShort) - average(count_)) >= 0.6f) settling_ = kShort;
        if (settling_ > 0) {
            --settling_;
            std::copy(last_ + count_ - kShort, last_ + count_, last_);
            count_ = kShort;
        }
        const float measured = std::clamp(average(count_), 1.0f, longest), whole = std::round(measured);
        const float wanted = std::fabs(measured - whole) <= 0.05f ? whole : measured;
        // Not at every frame's wobble; a whole step is always gone back to.
        if (wanted == whole || std::fabs(wanted - step_) > 0.04f * step_) step_ = wanted;
        return step_;
    }
    // Measured afresh.
    void restart() { count_ = settling_ = 0, step_ = 0; }

private:
    static constexpr int kShort = 8, kLong = 32;
    float average(int frames) const {
        float total = 0;
        for (int i = count_ - frames; i < count_; ++i) total += last_[i];
        return total / static_cast<float>(frames);
    }
    float last_[kLong] = {};
    int count_ = 0, settling_ = 0;
    float step_ = 0;
};

// Whole steps of 1/rate s a clock passes going from `before` to `before + step`: the frame's share of something the
// game did once a frame at 60 or 30 fps. A thousandth of a step more, so that a clock a hair under a whole step
// still counts it.
inline uint32_t whole_steps_passed(float before, float step, float rate) {
    if (step <= 0) return 0;
    return static_cast<uint32_t>(std::floor((before + step) * rate + 0.001f) - std::floor(before * rate + 0.001f));
}

// The share a filter written as "old * (1 - share) + new * share" once a frame takes in `frames` of those frames (a
// half at twice the frame rate), so that it settles in the same time at any frame rate.
inline float share_over(float share, float frames) {
    if (share <= 0 || frames <= 0) return 0;
    if (share >= 1) return 1;
    return 1 - std::pow(1 - share, frames);
}

}  // namespace xport::pc
