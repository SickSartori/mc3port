#pragma once

// The Xbox's I3DL2 reverb, which the game sets through DirectSound's SetI3DL2Listener. On the console it runs on the
// audio DSP (the first effect of agestdfx.bin); here XAudio2's own I3DL2 reverb plays its part, inside the mixer, on
// what the voices send to mix bin 10 (reverb_sends in audio_gains.h).
//
// What the game does with it (static analysis of the PAL XBE, lacune/02-audio-dsp-surround.md): it starts with the
// Generic preset, then sets preset 0 (off) and, while driving, one of ten standard presets from a table at 0x4A2468
// (Concert Hall seen in the city), switching the late reverb level on and off by zone.

#include <cstdint>

namespace xport::pc {

// DSI3DL2LISTENER: the same twelve fields as XAudio2's I3DL2 parameters, without WetDryMix.
struct I3dl2Listener {
    int32_t room, room_hf;
    float room_rolloff_factor, decay_time, decay_hf_ratio;
    int32_t reflections;
    float reflections_delay;
    int32_t reverb;
    float reverb_delay, diffusion, density, hf_reference;
};

// Called with the audio lock held. Deferred settings (DS3D_DEFERRED) wait for commit_deferred_audio().
void set_i3dl2_listener(const I3dl2Listener& listener, bool deferred);
void commit_deferred_audio();

// The mixer's side, on the output thread with the audio lock held: the reverb's stereo output for `frames` frames of
// stereo input (the voices' sends), added to `out`.
void reverb_process(const float* input, float* out, uint32_t frames);

// The loudest sample the reverb has given since the last call (before the volume), for the log.
float take_reverb_peak();

}  // namespace xport::pc
