#include "pc/audio_mixer.h"

#include <windows.h>
#include <mmdeviceapi.h>
#include <xaudio2.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <iterator>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include "pc/audio_gains.h"
#include "pc/audio_limiter.h"
#include "pc/audio_reverb.h"
#include "pc/game_pause.h"
#include "pc/handles.h"
#include "pc/kernel_internal.h"
#include "pc/log.h"
#include "pc/loading_music.h"
#include "pc/profile.h"
#include "pc/settings.h"
#include "pc/xbox_types.h"

namespace xport::pc {
namespace {

constexpr uint32_t kFramesPerChunk = kOutputRate / 100;  // 10 ms
constexpr uint32_t kQueuedChunks = 4;
constexpr uint32_t kChunkRing = 8;
constexpr uint16_t kFormatPcm = 1;
constexpr uint16_t kFormatXboxAdpcm = 0x69;
constexpr uint32_t kAdpcmBlockBytes = 36;  // per channel
constexpr uint32_t kAdpcmBlockFrames = 64;
constexpr uint32_t kPacketFlushed = 0x80004004;
constexpr float kFullVolumeGain = 0.9f;

// The 10 ms chunks a film's sound is behind after the device ran out of it, `since` seconds after its queue was filled:
// what the queue held was heard.
// shortcut: a gap over 0.3 s is left alone, the sound late as before: with the whole game stopped that long, a skip of
// any length made Bink stop the film for a second to start its sound again. Upgrade if long gaps are ever reported.
constexpr uint32_t missed_chunks(double since) {
    const double missed = since - kQueuedChunks * 0.01;
    return missed > 0 && missed < 0.31 ? static_cast<uint32_t>(missed * 100) : 0;
}
static_assert(missed_chunks(0) == 0 && missed_chunks(0.049) == 0 && missed_chunks(0.245) == 20 && missed_chunks(0.5) == 0);

std::mutex g_mutex;
std::vector<Voice*> g_voices;
std::vector<CompletedPacket> g_completed;

// Activity since the last report, to confirm in the log that sound actually reaches the device.
struct MixStatistics {
    uint32_t chunks = 0;
    uint32_t audible_chunks = 0;
    float peak = 0;
    uint32_t most_voices = 0;
    uint32_t completed_packets = 0;
    uint32_t limited_samples = 0;  // frames the final limiter turned down: the music went down with them
    uint32_t limited_effects = 0;  // frames the effects' own limiter turned down
    uint32_t underruns = 0;        // times XAudio2 ran out of chunks: a gap in the sound
    float longest_lock_wait = 0;   // ms mix() waited for the voices' lock held by game code
    float effects_peak = 0;        // the effects alone, before the volume and without the reverb (to compare with it)
};
MixStatistics g_statistics;

LimitedBuses g_buses;
std::array<float, kFramesPerChunk * 2> g_effects;  // the effects bus of the chunk being mixed
std::array<float, kFramesPerChunk * 2> g_reverb_in;  // what the voices send to the I3DL2 reverb (mix bin 10)

// --- Xbox ADPCM (IMA ADPCM, 36-byte blocks per channel, 64 samples per block) ---

constexpr int16_t kStepTable[89] = {
    7,     8,     9,     10,    11,    12,    13,    14,    16,    17,    19,    21,    23,    25,    28,
    31,    34,    37,    41,    45,    50,    55,    60,    66,    73,    80,    88,    97,    107,   118,
    130,   143,   157,   173,   190,   209,   230,   253,   279,   307,   337,   371,   408,   449,   494,
    544,   598,   658,   724,   796,   876,   963,   1060,  1166,  1282,  1411,  1552,  1707,  1878,  2066,
    2272,  2499,  2749,  3024,  3327,  3660,  4026,  4428,  4871,  5358,  5894,  6484,  7132,  7845,  8630,
    9493,  10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
constexpr int8_t kIndexTable[8] = {-1, -1, -1, -1, 2, 4, 6, 8};

// Decodes one block into 64 interleaved frames. The header sample is the first one; the data's 64 nibbles give
// 64 more of which the first 63 are kept, so blocks stay 64 frames long as the format declares.
void decode_adpcm_block(const uint8_t* block, uint32_t channels, int16_t* out) {
    for (uint32_t channel = 0; channel < channels; ++channel) {
        const uint8_t* header = block + channel * 4;
        int32_t predictor = static_cast<int16_t>(header[0] | (header[1] << 8));
        int32_t index = std::clamp<int32_t>(header[2], 0, 88);
        out[channel] = static_cast<int16_t>(predictor);
        uint32_t frame = 1;
        // After the headers, data is interleaved in 4-byte words per channel (8 nibbles each).
        for (uint32_t word = 0; word < 8 && frame < kAdpcmBlockFrames; ++word) {
            const uint8_t* bytes = block + channels * 4 + (word * channels + channel) * 4;
            for (uint32_t nibble_index = 0; nibble_index < 8 && frame < kAdpcmBlockFrames; ++nibble_index) {
                const uint8_t nibble = (bytes[nibble_index / 2] >> ((nibble_index & 1) * 4)) & 0xF;
                const int32_t step = kStepTable[index];
                int32_t delta = step >> 3;
                if (nibble & 1) delta += step >> 2;
                if (nibble & 2) delta += step >> 1;
                if (nibble & 4) delta += step;
                predictor = std::clamp<int32_t>(nibble & 8 ? predictor - delta : predictor + delta, -32768, 32767);
                index = std::clamp<int32_t>(index + kIndexTable[nibble & 7], 0, 88);
                out[frame * channels + channel] = static_cast<int16_t>(predictor);
                ++frame;
            }
        }
    }
}

// --- sample access ---

uint32_t bytes_per_frame(const XWaveFormat& format) {
    return std::max<uint32_t>(1, format.channels * std::max<uint32_t>(8, format.bits_per_sample) / 8);
}

// Sample (as float) of `channel` at `frame` bytes-relative to `base` within [data, data + size).
float pcm_sample(const uint8_t* data, uint32_t size, const XWaveFormat& format, uint32_t frame, uint32_t channel) {
    const uint32_t offset = frame * bytes_per_frame(format) + channel * (format.bits_per_sample / 8);
    if (format.bits_per_sample == 8) {
        if (offset >= size) return 0;
        return (static_cast<int32_t>(data[offset]) - 128) / 128.0f;
    }
    if (offset + 1 >= size) return 0;
    return static_cast<int16_t>(data[offset] | (data[offset + 1] << 8)) / 32768.0f;
}

float voice_sample(Voice& voice, const uint8_t* data, uint32_t size, uint32_t frame, uint32_t channel) {
    if (voice.format.format_tag != kFormatXboxAdpcm) return pcm_sample(data, size, voice.format, frame, channel);
    const uint32_t channels = std::max<uint32_t>(1, voice.format.channels);
    const uint32_t block = frame / kAdpcmBlockFrames;
    const uint32_t block_bytes = kAdpcmBlockBytes * channels;
    if ((block + 1) * block_bytes > size) return 0;
    // The cache is keyed by the absolute block address, so it also works across stream packets.
    const int64_t key = static_cast<int64_t>(reinterpret_cast<uintptr_t>(data + block * block_bytes));
    if (voice.decoded_block != key) {
        voice.decoded.resize(kAdpcmBlockFrames * channels);
        decode_adpcm_block(data + block * block_bytes, channels, voice.decoded.data());
        voice.decoded_block = key;
    }
    return voice.decoded[(frame % kAdpcmBlockFrames) * channels + channel] / 32768.0f;
}

double step_for(const Voice& voice) { return std::pow(2.0, effective_pitch(voice) / 4096.0); }

// One output frame of the voice's DLS2 low-pass (Chamberlin state-variable filter) on one source channel.
float filtered(Voice& voice, uint32_t channel, float sample) {
    VoiceFilter& filter = voice.filter;
    if (!filter.enabled) return sample;
    float& low = filter.low[channel];
    float& band = filter.band[channel];
    low += filter.frequency[channel] * band;
    const float high = sample - low - filter.damping[channel] * band;
    band += filter.frequency[channel] * high;
    if (std::abs(low) < 1e-20f) low = 0;  // no denormals once the sound has died away
    if (std::abs(band) < 1e-20f) band = 0;
    return low;
}

// --- amplitude envelope ---

constexpr uint32_t kShortestRelease = 240;  // 5 ms: a release of 0 still must not click

uint32_t stage_frames(const Voice& voice, EnvelopeStage stage) {
    const Envelope& envelope = voice.envelope;
    switch (stage) {
        case EnvelopeStage::kDelay: return envelope.delay;
        case EnvelopeStage::kAttack: return envelope.attack;
        case EnvelopeStage::kHold: return envelope.hold;
        case EnvelopeStage::kDecay: return envelope.decay;
        case EnvelopeStage::kRelease: return std::max(envelope.release, kShortestRelease);
        default: return 0;
    }
}

// Moves the envelope on by one chunk and returns its level at the end of the chunk.
float advance_envelope(Voice& voice, uint32_t frames) {
    EnvelopeStage& stage = voice.envelope_stage;
    if (stage == EnvelopeStage::kOff) return 1;
    voice.envelope_frames += frames;
    while (stage != EnvelopeStage::kSustain && stage != EnvelopeStage::kDone) {
        const uint32_t length = stage_frames(voice, stage);
        if (voice.envelope_frames < length) break;
        voice.envelope_frames -= length;
        stage = static_cast<EnvelopeStage>(static_cast<uint8_t>(stage) + 1);
        if (stage == EnvelopeStage::kRelease) stage = EnvelopeStage::kDone;  // sustain is left only by a release
    }
    const float sustain = voice.envelope.sustain;
    const float t = stage_frames(voice, stage)
                        ? static_cast<float>(voice.envelope_frames) / static_cast<float>(stage_frames(voice, stage))
                        : 1.0f;
    switch (stage) {
        case EnvelopeStage::kDelay: voice.envelope_level = 0; break;
        case EnvelopeStage::kAttack: voice.envelope_level = t; break;
        case EnvelopeStage::kHold: voice.envelope_level = 1; break;
        case EnvelopeStage::kDecay: voice.envelope_level = 1 + (sustain - 1) * t; break;
        case EnvelopeStage::kSustain: voice.envelope_level = sustain; break;
        case EnvelopeStage::kRelease: voice.envelope_level = voice.release_from * (1 - t); break;
        default: voice.envelope_level = 0; break;
    }
    return voice.envelope_level;
}

// The release has faded the voice out: stop it, as the APU does at the end of the envelope.
void finish_release(Voice& voice) {
    trace_voice(voice, "released", 0);
    voice.envelope_stage = EnvelopeStage::kOff;
    voice.envelope_level = 1;
    voice.playing = false;
    if (!voice.is_stream) return;
    voice.end_of_stream = false;
    voice.stream_fed = false;
    voice.stopped_by_flush = true;
    for (const StreamPacket& packet : voice.packets) complete_packet(voice, packet, kPacketFlushed);
    voice.packets.clear();
    voice.stream_fraction = 0;
    voice.decoded_block = -1;
}

// Per-chunk gain ramp: from the previous chunk's gains to the new ones.
struct GainRamp {
    float start[2][2], delta[2][2];
    float send_start[2], send_delta[2];  // each channel's send to the reverb
    GainRamp(Voice& voice, uint32_t frames) {
        float target[2][2], sends[2];
        channel_gains(voice, target);
        reverb_sends(voice, sends);
        const float level = advance_envelope(voice, frames);
        for (int c = 0; c < 2; ++c) target[c][0] *= level, target[c][1] *= level, sends[c] *= level;
        if (!voice.has_last_gains) {
            std::memcpy(voice.last_gains, target, sizeof(target));
            std::memcpy(voice.last_reverb_sends, sends, sizeof(sends));
        }
        for (int c = 0; c < 2; ++c) {
            for (int s = 0; s < 2; ++s) {
                start[c][s] = voice.last_gains[c][s];
                delta[c][s] = (target[c][s] - start[c][s]) / static_cast<float>(frames);
            }
            send_start[c] = voice.last_reverb_sends[c];
            send_delta[c] = (sends[c] - send_start[c]) / static_cast<float>(frames);
        }
        std::memcpy(voice.last_gains, target, sizeof(target));
        std::memcpy(voice.last_reverb_sends, sends, sizeof(sends));
        voice.has_last_gains = true;
    }
    float at(uint32_t channel, uint32_t side, uint32_t n) const { return start[channel][side] + delta[channel][side] * n; }
    // Adds a channel's sample to the reverb's input, on both sides: the reverb is diffuse.
    void send(uint32_t channel, uint32_t n, float sample) const {
        const float value = sample * (send_start[channel] + send_delta[channel] * n);
        g_reverb_in[n * 2] += value;
        g_reverb_in[n * 2 + 1] += value;
    }
};

// --- mixing ---

void mix_buffer_voice(Voice& voice, float* out, uint32_t frames) {
    if (!voice.data || voice.size == 0) {
        voice.playing = false;
        return;
    }
    const uint32_t region_bytes = play_region_bytes(voice);
    const uint8_t* region = voice.data + voice.play_start;
    const uint32_t region_frames = bytes_to_frames(voice, region_bytes);
    if (region_frames == 0) {
        voice.playing = false;
        return;
    }
    uint32_t loop_start = std::min(bytes_to_frames(voice, voice.loop_start), region_frames - 1);
    uint32_t loop_frames = voice.loop_length ? bytes_to_frames(voice, voice.loop_length) : region_frames - loop_start;
    loop_frames = std::max<uint32_t>(1, std::min(loop_frames, region_frames - loop_start));
    const uint32_t loop_end = loop_start + loop_frames;

    const GainRamp gains(voice, frames);
    const uint32_t channels = std::clamp<uint32_t>(voice.format.channels, 1, 2);
    const double step = step_for(voice);

    for (uint32_t n = 0; n < frames; ++n) {
        // Catmull-Rom over four frames (wrapping to the loop start). Effects are mostly 18 kHz loops played at 48 kHz:
        // linear interpolation left copies of their sound between 9 and 16 kHz (2-4 dB more there, measured at full
        // throttle). Streams stay linear: they are music at about the output rate.
        const uint32_t frame = static_cast<uint32_t>(voice.position);
        const float fraction = static_cast<float>(voice.position - frame);
        const uint32_t end = voice.looping ? loop_end : region_frames;
        const auto after = [&](uint32_t f) { return f + 1 < end ? f + 1 : (voice.looping ? loop_start : f); };
        const uint32_t before = voice.looping && frame == loop_start ? loop_end - 1 : (frame > 0 ? frame - 1 : 0);
        const uint32_t next = after(frame), last = after(next);
        for (uint32_t channel = 0; channel < channels; ++channel) {
            float value = voice_sample(voice, region, region_bytes, frame, channel);
            if (fraction > 0) {
                const float p0 = voice_sample(voice, region, region_bytes, before, channel), p1 = value;
                const float p2 = voice_sample(voice, region, region_bytes, next, channel);
                const float p3 = voice_sample(voice, region, region_bytes, last, channel);
                const float t = fraction;
                value = p1 + 0.5f * t * (p2 - p0 + t * (2 * p0 - 5 * p1 + 4 * p2 - p3 + t * (3 * (p1 - p2) + p3 - p0)));
            }
            const float sample = filtered(voice, channel, value);
            out[n * 2] += sample * gains.at(channel, 0, n);
            out[n * 2 + 1] += sample * gains.at(channel, 1, n);
            gains.send(channel, n, sample);
        }
        voice.position += step;
        if (voice.position >= end) {
            if (voice.looping) {
                voice.position = loop_start + std::fmod(voice.position - end, static_cast<double>(loop_frames));
            } else {
                voice.position = region_frames;
                trace_voice(voice, "ended", 0);
                voice.playing = false;
                return;
            }
        }
    }
}

void mix_stream_voice(Voice& voice, float* out, uint32_t frames) {
    const GainRamp gains(voice, frames);
    const uint32_t channels = std::clamp<uint32_t>(voice.format.channels, 1, 2);
    const double step = step_for(voice);

    for (uint32_t n = 0; n < frames && !voice.packets.empty(); ++n) {
        StreamPacket& current = voice.packets.front();
        const auto* data = guest<const uint8_t>(current.packet.buffer);
        const uint32_t packet_frames = bytes_to_frames(voice, current.packet.max_size);
        const uint32_t frame = current.consumed_frames;
        if (frame < packet_frames) {
            const float fraction = static_cast<float>(voice.stream_fraction);
            // A later frame, possibly in the next packet. PCM only there: ADPCM's cache holds one block at a time.
            const auto later = [&](uint32_t ahead, uint32_t channel, float otherwise) {
                if (frame + ahead < packet_frames) {
                    return voice_sample(voice, data, current.packet.max_size, frame + ahead, channel);
                }
                if (voice.packets.size() > 1 && voice.format.format_tag != kFormatXboxAdpcm) {
                    const StreamPacket& following = voice.packets[1];
                    return voice_sample(voice, guest<const uint8_t>(following.packet.buffer), following.packet.max_size,
                                        frame + ahead - packet_frames, channel);
                }
                return otherwise;
            };
            for (uint32_t channel = 0; channel < channels; ++channel) {
                const float p1 = voice_sample(voice, data, current.packet.max_size, frame, channel);
                float value = p1;
                if (fraction > 0) {
                    // Catmull-Rom, as for buffers: linear interpolation took 3-4 dB off the music's top octave.
                    const float p0 = voice.stream_previous[channel], p2 = later(1, channel, p1), p3 = later(2, channel, p2);
                    const float t = fraction;
                    value = p1 + 0.5f * t * (p2 - p0 + t * (2 * p0 - 5 * p1 + 4 * p2 - p3 + t * (3 * (p1 - p2) + p3 - p0)));
                }
                const float sample = filtered(voice, channel, value);
                out[n * 2] += sample * gains.at(channel, 0, n);
                out[n * 2 + 1] += sample * gains.at(channel, 1, n);
                gains.send(channel, n, sample);
            }
            if (voice.stream_fraction + step >= 1) {
                for (uint32_t channel = 0; channel < channels; ++channel) {
                    voice.stream_previous[channel] = voice_sample(voice, data, current.packet.max_size, frame, channel);
                }
            }
        }
        voice.stream_fraction += step;
        const uint32_t advanced = static_cast<uint32_t>(voice.stream_fraction);
        voice.stream_fraction -= advanced;
        current.consumed_frames += advanced;
        if (current.consumed_frames >= packet_frames) {
            complete_packet(voice, current, kStatusSuccess);
            voice.packets.pop_front();
            voice.decoded_block = -1;
        }
    }
    if (voice.packets.empty() && voice.end_of_stream && voice.stream_fed) {
        voice.playing = false;
        voice.end_of_stream = false;
    }
}

// Moves a film's sound on unheard, for a gap in the output: Bink keeps the picture to the clock, so the sound that
// resumed where it was stayed late on it to the film's end. Only a film's: an effect started in the gap would lose its
// beginning, and the scenes made with the game's own engine follow its clock, at most 1/15 s a frame.
void skip_film_sound(uint32_t chunks) {
    std::lock_guard<std::mutex> lock(g_mutex);
    std::array<float, kFramesPerChunk * 2> unheard{};
    for (Voice* voice : g_voices) {
        if (voice->is_stream || is_effects_voice(*voice)) continue;  // Bink's is the only plain buffer
        for (uint32_t n = 0; n < chunks && voice->playing && !voice->paused; ++n, ++voice->active_chunks) {
            mix_buffer_voice(*voice, unheard.data(), kFramesPerChunk);
        }
    }
}

void mix(float* out, uint32_t frames) {
    frames = std::min(frames, kFramesPerChunk);
    std::memset(out, 0, frames * 2 * sizeof(float));
    float* const effects = g_effects.data();
    std::memset(effects, 0, frames * 2 * sizeof(float));
    std::memset(g_reverb_in.data(), 0, frames * 2 * sizeof(float));
    const auto before_lock = std::chrono::steady_clock::now();
    std::lock_guard<std::mutex> lock(g_mutex);
    g_statistics.longest_lock_wait = std::max(
        g_statistics.longest_lock_wait,
        std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - before_lock).count());
    uint32_t active = 0;
    for (Voice* voice : g_voices) {
        if (voice->paused) {
            // A paused voice is silent: a release asked for meanwhile ends at once. The game's music player stops a
            // still-paused stream and waits, holding a lock, for it to stop playing: a release that never advanced
            // froze the game at the title screen.
            if (voice->envelope_stage == EnvelopeStage::kRelease || voice->envelope_stage == EnvelopeStage::kDone) {
                finish_release(*voice);
            }
            continue;
        }
        if (voice->is_stream) {
            if (!voice->packets.empty()) ++active, ++voice->active_chunks;
            mix_stream_voice(*voice, out, frames);
        } else if (voice->playing) {
            ++active, ++voice->active_chunks;
            mix_buffer_voice(*voice, is_effects_voice(*voice) ? effects : out, frames);
        }
        if (voice->envelope_stage == EnvelopeStage::kDone) finish_release(*voice);
    }
    // The reverb's output joins the effects it comes from (only they send to it), before the volume and the limiters.
    for (uint32_t i = 0; i < frames * 2; ++i) g_statistics.effects_peak = std::max(g_statistics.effects_peak, std::abs(effects[i]));
    reverb_process(g_reverb_in.data(), effects, frames);
    loading_music_mix(out, frames, kOutputRate);
    // Master level, then the effects' limiter on their own, then both added and the last limiter (LimitedBuses) for
    // the moments when a loud effect and a loud music peak fall together. With headroom and mix-in voices applied the
    // game's own levels leave room, so little is taken off.
    for (uint32_t i = 0; i < frames * 2; ++i) {
        out[i] *= kFullVolumeGain;
        effects[i] *= kFullVolumeGain;
    }
    // The volume is read every chunk: the in-game menu changes it.
    const float volume = std::clamp(setting("volume"), 0.0f, 100.0f) / 100.0f;
    const LimitedBuses::Turned turned = g_buses.combine(out, effects, frames, volume);
    g_statistics.limited_effects += turned.effects;
    g_statistics.limited_samples += turned.mix;
    float peak = 0;
    for (uint32_t i = 0; i < frames * 2; ++i) peak = std::max(peak, std::abs(out[i]));
    MixStatistics& statistics = g_statistics;
    ++statistics.chunks;
    if (peak > 0.001f) ++statistics.audible_chunks;
    statistics.peak = std::max(statistics.peak, peak);
    statistics.most_voices = std::max(statistics.most_voices, active);
    if (statistics.chunks == 1000) {  // every 10 s
        log_line("audio: last 10 s: %u%% audible, peak %.2f, %u frames turned down (%u of the effects alone), up to %u "
                 "voices, %u stream packets completed, %zu voices, %u gaps, lock waited up to %.1f ms, effects peak %.3f, reverb peak %.3f",
                 statistics.audible_chunks / 10, statistics.peak, statistics.limited_samples, statistics.limited_effects,
                 statistics.most_voices, statistics.completed_packets, g_voices.size(), statistics.underruns,
                 statistics.longest_lock_wait, statistics.effects_peak, take_reverb_peak());
        statistics = MixStatistics{};
        // MC3_AUDIO_VOICES=1: which voices are playing and how loud (for overlaps).
        static const bool list_voices = GetEnvironmentVariableA("MC3_AUDIO_VOICES", nullptr, 0) != 0;
        if (list_voices) {
            for (const Voice* voice : g_voices) {
                const bool active = voice->is_stream ? !voice->packets.empty() : voice->playing;
                if (!active || voice->paused) continue;
                float gains[2][2];
                channel_gains(*voice, gains);
                std::string bins;
                for (int32_t i = 0; i < voice->mix_bin_count; ++i) {
                    char entry[24];
                    std::snprintf(entry, sizeof(entry), " %u:%d", voice->mix_bins[i],
                                  voice->mix_bin_volumes[voice->mix_bins[i] & 31]);
                    bins += entry;
                }
                log_line("  voice %p %s flags %08X fmt %X/%u Hz/%u bit ch %u vol %d pitch %d loop %d size %u region "
                         "%u+%u loop %u+%u pos %.0f age %.1f s gain L %.3f R %.3f bins%s | room %d out %p",
                         static_cast<const void*>(voice), voice->is_stream ? "stream" : "buffer", voice->create_flags,
                         voice->format.format_tag, voice->format.samples_per_second, voice->format.bits_per_sample,
                         voice->format.channels, voice->volume, effective_pitch(*voice), voice->looping, voice->size,
                         voice->play_start, voice->play_length, voice->loop_start, voice->loop_length,
                         voice->position, voice->active_chunks / 100.0, gains[0][0] + gains[1][0],
                         gains[0][1] + gains[1][1], bins.c_str(), voice->headroom,
                         static_cast<const void*>(voice->output));
            }
        }
    }
}

// MC3_AUDIO_DUMP=<seconds>: the first <seconds> of mixer output are written to audio.wav (16-bit stereo), to check
// the sound without listening to it.
class WavDump {
public:
    WavDump() {
        char value[16] = {};
        if (!GetEnvironmentVariableA("MC3_AUDIO_DUMP", value, sizeof(value))) return;
        limit_ = static_cast<uint32_t>(std::atof(value) * kOutputRate);
        file_ = std::fopen("audio.wav", "wb");
        if (file_) write_header();
    }
    void add(const float* samples, uint32_t frames) {
        if (!file_) return;
        frames = std::min(frames, limit_ - written_);
        std::vector<int16_t> pcm(frames * 2);
        for (uint32_t i = 0; i < frames * 2; ++i) pcm[i] = static_cast<int16_t>(std::lround(samples[i] * 32767.0f));
        std::fwrite(pcm.data(), sizeof(int16_t), pcm.size(), file_);
        written_ += frames;
        write_header();
        if (written_ >= limit_) {
            std::fclose(file_);
            file_ = nullptr;
            log_line("audio: audio.wav written (%u frames)", written_);
        }
    }

private:
    void write_header() {
        const uint32_t data_bytes = written_ * 4;
        const uint32_t header[11] = {0x46464952, 36 + data_bytes, 0x45564157, 0x20746D66, 16, 0x00020001,
                                     kOutputRate, kOutputRate * 4, 0x00100004, 0x61746164, data_bytes};
        const long position = std::ftell(file_);
        std::fseek(file_, 0, SEEK_SET);
        std::fwrite(header, sizeof(header), 1, file_);
        std::fseek(file_, position < 44 ? 44 : position, SEEK_SET);
    }

    std::FILE* file_ = nullptr;
    uint32_t limit_ = 0, written_ = 0;
};

// --- XAudio2 output ---

class ChunkCallback : public IXAudio2VoiceCallback {
public:
    explicit ChunkCallback(HANDLE event) : event_(event) {}
    void STDMETHODCALLTYPE OnBufferEnd(void*) override { SetEvent(event_); }
    void STDMETHODCALLTYPE OnStreamEnd() override {}
    void STDMETHODCALLTYPE OnVoiceProcessingPassEnd() override {}
    void STDMETHODCALLTYPE OnVoiceProcessingPassStart(UINT32) override {}
    void STDMETHODCALLTYPE OnBufferStart(void*) override {}
    void STDMETHODCALLTYPE OnLoopEnd(void*) override {}
    void STDMETHODCALLTYPE OnVoiceError(void*, HRESULT) override {}

private:
    HANDLE event_;
};

void output_thread(HANDLE ready, bool* ok) {
    // Off the game's core: it takes the voices' lock, which game code holds too (see GameLock).
    if (const unsigned long cores = emulation_cores()) SetThreadAffinityMask(GetCurrentThread(), cores);
    profile_name_thread(false, "audio");
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    IXAudio2* engine = nullptr;
    IXAudio2MasteringVoice* master = nullptr;
    IXAudio2SourceVoice* source = nullptr;
    HANDLE chunk_done = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    ChunkCallback callback(chunk_done);

    WAVEFORMATEX format{};
    format.wFormatTag = WAVE_FORMAT_IEEE_FLOAT;
    format.nChannels = 2;
    format.nSamplesPerSec = kOutputRate;
    format.wBitsPerSample = 32;
    format.nBlockAlign = 8;
    format.nAvgBytesPerSec = kOutputRate * 8;

    HRESULT hr = audio_output_present() ? XAudio2Create(&engine, 0, XAUDIO2_DEFAULT_PROCESSOR) : E_FAIL;
    if (SUCCEEDED(hr)) hr = engine->CreateMasteringVoice(&master, 2, kOutputRate);
    if (SUCCEEDED(hr)) hr = engine->CreateSourceVoice(&source, &format, 0, XAUDIO2_DEFAULT_FREQ_RATIO, &callback);
    if (SUCCEEDED(hr)) hr = source->Start();
    *ok = SUCCEEDED(hr);
    if (!*ok) log_line("audio: XAudio2 initialisation failed (%08lX), the game will be silent", hr);
    SetEvent(ready);
    if (!*ok) {
        // No device (none plugged in, or all disabled): the voices still move on in time, into nothing. Without the
        // mix a stream's packets were never played, and XACT waited for them for good when a race started.
        std::array<float, kFramesPerChunk * 2> chunk;
        auto due = std::chrono::steady_clock::now();
        for (;;) {
            if (!game_paused()) mix(chunk.data(), kFramesPerChunk);
            due += std::chrono::milliseconds(kFramesPerChunk * 1000 / kOutputRate);
            std::this_thread::sleep_until(due);
        }
    }
    log_line("audio: XAudio2 output, stereo %u Hz, %u ms chunks", kOutputRate, kFramesPerChunk * 1000 / kOutputRate);

    std::vector<std::array<float, kFramesPerChunk * 2>> ring(kChunkRing);
    uint32_t next = 0;
    WavDump dump;
    bool primed = false;
    std::array<float, kFramesPerChunk * 2> nothing;
    constexpr uint32_t kPatience = 25;  // waits in a row, half a second
    uint32_t unanswered = 0;
    auto filled = std::chrono::steady_clock::now();
    for (;;) {
        XAUDIO2_VOICE_STATE state;
        source->GetState(&state, XAUDIO2_VOICE_NOSAMPLESPLAYED);
        if (primed && state.BuffersQueued == 0) {
            ++g_statistics.underruns;  // the device played silence meanwhile
            const std::chrono::duration<double> since = std::chrono::steady_clock::now() - filled;
            if (!game_paused()) skip_film_sound(missed_chunks(since.count()));
        }
        primed = true;
        while (state.BuffersQueued < kQueuedChunks) {
            auto& chunk = ring[next];
            next = (next + 1) % kChunkRing;
            if (game_paused()) {
                chunk.fill(0);  // silence, and no voice moves on
            } else {
                mix(chunk.data(), kFramesPerChunk);
            }
            dump.add(chunk.data(), kFramesPerChunk);
            XAUDIO2_BUFFER buffer{};
            buffer.AudioBytes = kFramesPerChunk * 8;
            buffer.pAudioData = reinterpret_cast<const BYTE*>(chunk.data());
            source->SubmitSourceBuffer(&buffer);
            ++state.BuffersQueued;
        }
        filled = std::chrono::steady_clock::now();
        if (WaitForSingleObject(chunk_done, 20) == WAIT_OBJECT_0) {
            if (unanswered >= kPatience) log_line("audio: the output device plays again");
            unanswered = 0;
            continue;
        }
        // The device is there and takes nothing (its driver restarted, or it changed state): the voices move on all the same,
        // 20 ms a wait, as with no device above.
        if (++unanswered < kPatience) continue;
        if (unanswered == kPatience) log_line("audio: the output device takes no sound, the game goes on without");
        for (int chunk = 0; chunk < 2 && !game_paused(); ++chunk) mix(nothing.data(), kFramesPerChunk);
    }
}

}  // namespace

std::mutex& audio_lock() { return g_mutex; }

void trace_voice(const Voice& voice, const char* what, uint32_t flags) {
    static const bool enabled = GetEnvironmentVariableA("MC3_AUDIO_TRACE", nullptr, 0) != 0;
    static uint32_t logged = 0;
    if (!enabled || logged++ >= 4000) return;
    log_line("audio: t %.2f %s %x %s %p data %p fmt %u/%u Hz ch %u vol %d pitch %d loop %u region %u+%u pos %.0f "
             "age %.2f s bins %d",
             GetTickCount64() / 1000.0, what, flags, voice.is_stream ? "stream" : "buffer", static_cast<const void*>(&voice),
             static_cast<const void*>(voice.data), voice.format.format_tag, voice.format.samples_per_second,
             voice.format.channels, voice.volume, voice.pitch, voice.looping, voice.play_start, voice.play_length,
             voice.position, voice.active_chunks / 100.0, voice.mix_bin_count);
}

bool audio_output_present() {
    // COM may already be up on this thread, in either model: S_FALSE and RPC_E_CHANGED_MODE both leave it usable.
    const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    IMMDeviceEnumerator* enumerator = nullptr;
    IMMDevice* device = nullptr;
    HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator),
                                  reinterpret_cast<void**>(&enumerator));
    if (SUCCEEDED(hr)) hr = enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device);
    if (device) device->Release();
    if (enumerator) enumerator->Release();
    if (SUCCEEDED(com)) CoUninitialize();
    if (FAILED(hr)) log_line("audio: no output device (%08lX)", hr);
    return SUCCEEDED(hr);
}

bool start_audio_output() {
    static bool started = false;
    static bool ok = false;
    if (started) return ok;
    started = true;
    HANDLE ready = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    std::thread(output_thread, ready, &ok).detach();
    WaitForSingleObject(ready, 5000);
    CloseHandle(ready);
    return ok;
}

Voice* create_voice(bool is_stream) {
    auto* voice = new Voice();
    voice->is_stream = is_stream;
    g_voices.push_back(voice);
    return voice;
}

void destroy_voice(Voice* voice) {
    g_voices.erase(std::remove(g_voices.begin(), g_voices.end(), voice), g_voices.end());
    for (Voice* other : g_voices) {
        if (other->output == voice) other->output = nullptr;
    }
    delete voice;
}

void start_envelope(Voice& voice) {
    voice.envelope_frames = 0;
    if (!voice.envelope.enabled) {
        voice.envelope_stage = EnvelopeStage::kOff;
        voice.envelope_level = 1;
        return;
    }
    voice.envelope_stage = static_cast<EnvelopeStage>(std::clamp<uint32_t>(voice.envelope.first_stage, 1, 3));
    voice.envelope_level = voice.envelope_stage == EnvelopeStage::kHold ? 1.0f : 0.0f;
}

void release_voice(Voice& voice) {
    if (voice.envelope_stage == EnvelopeStage::kRelease || voice.envelope_stage == EnvelopeStage::kDone) return;
    voice.release_from = voice.envelope_level;
    voice.envelope_stage = EnvelopeStage::kRelease;
    voice.envelope_frames = 0;
}

int32_t pitch_for_rate(uint32_t samples_per_second) {
    if (samples_per_second == 0) return 0;
    return static_cast<int32_t>(std::lround(4096.0 * std::log2(samples_per_second / static_cast<double>(kOutputRate))));
}

uint32_t bytes_to_frames(const Voice& voice, uint32_t bytes) {
    if (voice.format.format_tag == kFormatXboxAdpcm) {
        const uint32_t block = kAdpcmBlockBytes * std::max<uint32_t>(1, voice.format.channels);
        return bytes / block * kAdpcmBlockFrames;
    }
    return bytes / bytes_per_frame(voice.format);
}

uint32_t frames_to_bytes(const Voice& voice, uint32_t frames) {
    if (voice.format.format_tag == kFormatXboxAdpcm) {
        const uint32_t block = kAdpcmBlockBytes * std::max<uint32_t>(1, voice.format.channels);
        return frames / kAdpcmBlockFrames * block;
    }
    return frames * bytes_per_frame(voice.format);
}

uint32_t play_region_bytes(const Voice& voice) {
    if (voice.play_start >= voice.size) return 0;
    const uint32_t available = voice.size - voice.play_start;
    return voice.play_length ? std::min(voice.play_length, available) : available;
}

void complete_packet(Voice& voice, const StreamPacket& packet, uint32_t status) {
    ++g_statistics.completed_packets;
    if (packet.packet.completed_size) {
        *guest<uint32_t>(packet.packet.completed_size) =
            status == kStatusSuccess ? packet.packet.max_size
                                     : std::min(packet.packet.max_size, frames_to_bytes(voice, packet.consumed_frames));
    }
    if (packet.packet.status) *guest<uint32_t>(packet.packet.status) = status;
    if (voice.callback) {
        g_completed.push_back(
            CompletedPacket{voice.callback, voice.callback_context, packet.packet.completion_event_or_context, status});
    } else if (packet.packet.completion_event_or_context) {
        if (const uint32_t event = object_from_handle(packet.packet.completion_event_or_context)) set_event(event);
    }
}

std::vector<CompletedPacket> take_completed_packets() {
    std::vector<CompletedPacket> completed;
    completed.swap(g_completed);
    return completed;
}

std::vector<CompletedPacket> take_completed_packets(const Voice& voice) {
    std::vector<CompletedPacket> taken;
    const auto of_voice = [&](const CompletedPacket& packet) {
        return packet.callback == voice.callback && packet.stream_context == voice.callback_context;
    };
    std::copy_if(g_completed.begin(), g_completed.end(), std::back_inserter(taken), of_voice);
    g_completed.erase(std::remove_if(g_completed.begin(), g_completed.end(), of_voice), g_completed.end());
    return taken;
}

}  // namespace xport::pc
