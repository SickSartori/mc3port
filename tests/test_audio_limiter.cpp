// The mixer's limiters: an impact turns the effects down and leaves the music as it is.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "pc/audio_limiter.h"
#include "test.h"

using namespace xport::pc;

namespace {

constexpr uint32_t kChunk = kOutputRate / 100;  // the mixer's 10 ms
const double kTwoPi = 6.283185307179586;

// The same noise in [-1, 1] every run: an impact is a crowd of voices, not a tone.
struct Noise {
    uint32_t state = 12345;
    float next() {
        state = state * 1664525u + 1013904223u;
        return static_cast<int32_t>(state) / 2147483648.0f;
    }
};

// Stereo frames of a sine of `amplitude` and `hertz`, `seconds` long.
std::vector<float> sine(float amplitude, double hertz, double seconds) {
    std::vector<float> frames(static_cast<size_t>(seconds * kOutputRate) * 2);
    for (size_t n = 0; n < frames.size() / 2; ++n) {
        frames[n * 2] = frames[n * 2 + 1] = amplitude * static_cast<float>(std::sin(kTwoPi * hertz * n / kOutputRate));
    }
    return frames;
}

// `seconds` of silence, then `loud` of noise of `amplitude`, then silence again up to `total`.
std::vector<float> impact(float amplitude, double seconds, double loud, double total) {
    std::vector<float> frames(static_cast<size_t>(total * kOutputRate) * 2);
    Noise noise;
    const size_t from = static_cast<size_t>(seconds * kOutputRate), to = static_cast<size_t>((seconds + loud) * kOutputRate);
    for (size_t n = from; n < to; ++n) {
        frames[n * 2] = amplitude * noise.next();
        frames[n * 2 + 1] = amplitude * noise.next();
    }
    return frames;
}

float peak_of(const std::vector<float>& frames) {
    float peak = 0;
    for (const float sample : frames) peak = std::max(peak, std::abs(sample));
    return peak;
}

void test_quiet_signal_is_only_delayed() {
    Limiter limiter(0.5f, 0.15f);
    std::vector<float> in = sine(0.3f, 440, 0.2), out = in;
    CHECK(limiter.process(out.data(), static_cast<uint32_t>(out.size() / 2)) == 0);
    const size_t delay = Limiter::kLookAhead * 2;
    bool same = true;
    for (size_t i = delay; i < out.size(); ++i) same = same && out[i] == in[i - delay];
    CHECK(same);
    CHECK(limiter.gain() == 1.0f);
}

void test_loud_signal_stays_under_the_ceiling_and_recovers() {
    Limiter limiter(0.5f, 0.15f);
    std::vector<float> loud = impact(4.4f, 0.0, 0.4, 0.4);
    limiter.process(loud.data(), static_cast<uint32_t>(loud.size() / 2));
    CHECK(peak_of(loud) <= 0.5f + 0.0001f);
    CHECK(limiter.gain() < 0.3f);
    std::vector<float> quiet = sine(0.2f, 100, 1.0);
    limiter.process(quiet.data(), static_cast<uint32_t>(quiet.size() / 2));
    CHECK(limiter.gain() > 0.99f);  // back to normal a second later
}

// What the mixer did before: the effects and the music through one limiter on the sum.
float lowest_gain_of_one_limiter(const std::vector<float>& music, const std::vector<float>& effects) {
    Limiter limiter(LimitedBuses::kMixCeiling, LimitedBuses::kRelease);
    float lowest = 1;
    for (size_t at = 0; at < music.size(); at += kChunk * 2) {
        std::vector<float> chunk(music.begin() + at, music.begin() + std::min(at + kChunk * 2, music.size()));
        for (size_t i = 0; i < chunk.size(); ++i) chunk[i] += effects[at + i];
        limiter.process(chunk.data(), static_cast<uint32_t>(chunk.size() / 2));
        lowest = std::min(lowest, limiter.gain());
    }
    return lowest;
}

void test_an_impact_turns_down_the_effects_and_not_the_music() {
    const std::vector<float> music = sine(0.5f, 220, 1.5);
    const std::vector<float> effects = impact(4.4f, 0.3, 0.4, 1.5);  // +13 dB over full scale, as the race's crashes

    CHECK(lowest_gain_of_one_limiter(music, effects) < 0.3f);  // the old way: the music went down with them

    LimitedBuses buses;
    float lowest_effects = 1, lowest_mix = 1, loudest = 0;
    bool music_untouched_before = true;
    for (size_t at = 0; at < music.size(); at += kChunk * 2) {
        std::vector<float> out(music.begin() + at, music.begin() + at + kChunk * 2);
        std::vector<float> fx(effects.begin() + at, effects.begin() + at + kChunk * 2);
        const LimitedBuses::Turned turned = buses.combine(out.data(), fx.data(), kChunk);
        lowest_effects = std::min(lowest_effects, buses.effects_gain());
        lowest_mix = std::min(lowest_mix, buses.mix_gain());
        loudest = std::max(loudest, peak_of(out));
        if (at < 0.25 * kOutputRate * 2) {  // before the impact: nothing turned down, the music as it is
            music_untouched_before = music_untouched_before && turned.effects == 0 && turned.mix == 0;
        }
    }
    CHECK(music_untouched_before);
    CHECK(lowest_effects < 0.3f);  // the effects went down a lot
    CHECK(lowest_mix > 0.75f);     // the music, at most 2.5 dB
    CHECK(loudest <= LimitedBuses::kMixCeiling + 0.0001f);
}

void test_a_low_volume_keeps_the_balance() {
    std::vector<float> full = sine(0.5f, 220, 0.8), low = full;
    std::vector<float> effects = impact(4.4f, 0.2, 0.4, 0.8), same_effects = effects;
    LimitedBuses at_full, at_low;
    at_full.combine(full.data(), effects.data(), static_cast<uint32_t>(full.size() / 2));
    at_low.combine(low.data(), same_effects.data(), static_cast<uint32_t>(low.size() / 2), 0.05f);
    bool same = true;
    for (size_t i = 0; i < full.size(); ++i) same = same && low[i] == full[i] * 0.05f;
    CHECK(same);
}

void test_engine_level_effects_are_left_alone() {
    const std::vector<float> music = sine(0.5f, 220, 0.5);
    const std::vector<float> effects = sine(0.3f, 130, 0.5);  // together under the last ceiling
    LimitedBuses buses;
    uint32_t turned_down = 0;
    for (size_t at = 0; at < music.size(); at += kChunk * 2) {
        std::vector<float> out(music.begin() + at, music.begin() + at + kChunk * 2);
        std::vector<float> fx(effects.begin() + at, effects.begin() + at + kChunk * 2);
        const LimitedBuses::Turned turned = buses.combine(out.data(), fx.data(), kChunk);
        turned_down += turned.effects + turned.mix;
    }
    CHECK(turned_down == 0);
}

}  // namespace

int main() {
    test_quiet_signal_is_only_delayed();
    test_loud_signal_stays_under_the_ceiling_and_recovers();
    test_an_impact_turns_down_the_effects_and_not_the_music();
    test_a_low_volume_keeps_the_balance();
    test_engine_level_effects_are_left_alone();
    return test_result();
}
