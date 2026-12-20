#include "pc/audio_reverb.h"

#include <windows.h>
#include <xapo.h>
#include <xaudio2.h>
#include <xaudio2fx.h>

#include <algorithm>
#include <cmath>
#include <cstring>

#include "pc/audio_mixer.h"
#include "pc/log.h"
#include "pc/settings.h"

namespace xport::pc {
namespace {

I3dl2Listener g_pending{};
I3dl2Listener g_current{};
bool g_has_pending = false;
bool g_has_listener = false;  // nothing is heard until the game sets one
uint32_t g_generation = 0;    // bumped when g_current changes

// I3DL2's ranges, which XAudio2 checks its parameters against.
I3dl2Listener clamped(I3dl2Listener l) {
    l.room = std::clamp(l.room, -10000, 0);
    l.room_hf = std::clamp(l.room_hf, -10000, 0);
    l.room_rolloff_factor = std::clamp(l.room_rolloff_factor, 0.0f, 10.0f);
    l.decay_time = std::clamp(l.decay_time, 0.1f, 20.0f);
    l.decay_hf_ratio = std::clamp(l.decay_hf_ratio, 0.1f, 2.0f);
    l.reflections = std::clamp(l.reflections, -10000, 1000);
    l.reflections_delay = std::clamp(l.reflections_delay, 0.0f, 0.3f);
    l.reverb = std::clamp(l.reverb, -10000, 2000);
    l.reverb_delay = std::clamp(l.reverb_delay, 0.0f, 0.1f);
    l.diffusion = std::clamp(l.diffusion, 0.0f, 100.0f);
    l.density = std::clamp(l.density, 0.0f, 100.0f);
    l.hf_reference = std::clamp(l.hf_reference, 20.0f, 20000.0f);
    return l;
}

void apply(const I3dl2Listener& listener) {
    if (g_has_listener && std::memcmp(&listener, &g_current, sizeof(listener)) == 0) return;
    g_current = listener;
    g_has_listener = true;
    ++g_generation;
}

// XAudio2's reverb run as an XAPO, outside an XAudio2 graph: the mixer calls it on its own buffers, so the reverb
// takes part in the limiter and in MC3_AUDIO_DUMP like every other sound.
class Reverb {
public:
    bool ready() {
        if (tried_) return xapo_ != nullptr;
        tried_ = true;
        IUnknown* effect = nullptr;
        HRESULT hr = XAudio2CreateReverb(&effect, 0);
        if (SUCCEEDED(hr)) hr = effect->QueryInterface(__uuidof(IXAPO), reinterpret_cast<void**>(&xapo_));
        if (SUCCEEDED(hr)) hr = effect->QueryInterface(__uuidof(IXAPOParameters), reinterpret_cast<void**>(&parameters_));
        if (effect) effect->Release();
        WAVEFORMATEX format{};
        format.wFormatTag = WAVE_FORMAT_IEEE_FLOAT;
        format.nChannels = 2;
        format.nSamplesPerSec = kOutputRate;
        format.wBitsPerSample = 32;
        format.nBlockAlign = 8;
        format.nAvgBytesPerSec = kOutputRate * 8;
        if (SUCCEEDED(hr)) {
            const XAPO_LOCKFORPROCESS_PARAMETERS lock{&format, kOutputRate / 100};
            hr = xapo_->LockForProcess(1, &lock, 1, &lock);
        }
        if (FAILED(hr)) {
            log_line("audio: the I3DL2 reverb could not be set up (%08lX); the game plays without it", hr);
            if (parameters_) parameters_->Release();
            if (xapo_) xapo_->Release();
            parameters_ = nullptr;
            xapo_ = nullptr;
            return false;
        }
        log_line("audio: I3DL2 reverb ready (XAudio2's, run in the mixer)");
        return true;
    }

    void set(const I3dl2Listener& l) {
        XAUDIO2FX_REVERB_I3DL2_PARAMETERS i3dl2{};
        i3dl2.WetDryMix = 100;  // the mixer adds the wet signal to the dry mix itself
        i3dl2.Room = l.room;
        i3dl2.RoomHF = l.room_hf;
        i3dl2.RoomRolloffFactor = l.room_rolloff_factor;
        i3dl2.DecayTime = l.decay_time;
        i3dl2.DecayHFRatio = l.decay_hf_ratio;
        i3dl2.Reflections = l.reflections;
        i3dl2.ReflectionsDelay = l.reflections_delay;
        i3dl2.Reverb = l.reverb;
        i3dl2.ReverbDelay = l.reverb_delay;
        i3dl2.Diffusion = l.diffusion;
        i3dl2.Density = l.density;
        i3dl2.HFReference = l.hf_reference;
        XAUDIO2FX_REVERB_PARAMETERS native{};
        ReverbConvertI3DL2ToNative(&i3dl2, &native, FALSE);
        parameters_->SetParameters(&native, sizeof(native));
    }

    void process(const float* input, float* output, uint32_t frames) {
        XAPO_PROCESS_BUFFER_PARAMETERS in{const_cast<float*>(input), XAPO_BUFFER_VALID, frames};
        XAPO_PROCESS_BUFFER_PARAMETERS out{output, XAPO_BUFFER_VALID, frames};
        xapo_->Process(1, &in, 1, &out, TRUE);
    }

private:
    bool tried_ = false;
    IXAPO* xapo_ = nullptr;
    IXAPOParameters* parameters_ = nullptr;
};

Reverb g_reverb;
uint32_t g_applied_generation = 0;
float g_wet[kOutputRate / 100 * 2];
float g_wet_peak = 0;  // since the last take_reverb_peak()

}  // namespace

void set_i3dl2_listener(const I3dl2Listener& listener, bool deferred) {
    const I3dl2Listener l = clamped(listener);
    if (deferred) {
        g_pending = l;
        g_has_pending = true;
    } else {
        apply(l);
    }
}

void commit_deferred_audio() {
    if (!g_has_pending) return;
    g_has_pending = false;
    apply(g_pending);
}

void reverb_process(const float* input, float* out, uint32_t frames) {
    // reverb = 0 in the settings: dry, as mc3port was before.
    if (!g_has_listener || setting("reverb") == 0 || frames > kOutputRate / 100 || !g_reverb.ready()) return;
    if (g_applied_generation != g_generation) {
        g_reverb.set(g_current);
        g_applied_generation = g_generation;
    }
    g_reverb.process(input, g_wet, frames);
    for (uint32_t i = 0; i < frames * 2; ++i) {
        out[i] += g_wet[i];
        g_wet_peak = std::max(g_wet_peak, std::abs(g_wet[i]));
    }
}

float take_reverb_peak() {
    const float peak = g_wet_peak;
    g_wet_peak = 0;
    return peak;
}

}  // namespace xport::pc
