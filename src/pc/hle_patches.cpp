#include "pc/hud.h"
#include "pc/hle_patches.h"

#include <windows.h>
#include <intrin.h>

#include <cstdint>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <mutex>
#include <tuple>
#include <vector>

#include "pc/exec_memory.h"
#include "pc/flash_narrow.h"
#include "pc/frame_step.h"
#include "pc/game_pause.h"
#include "pc/input_hle.h"
#include "pc/lock_outer.h"
#include "pc/log.h"
#include "pc/nv2a.h"
#include "pc/renderer_d3d11.h"
#include "pc/settings.h"
#include "pc/xact_voices.h"

namespace xport::pc {
namespace {

// --- picture shape and field of view ---
//
// The game's video modes (0x4B4D80, 16 bytes each: size, flags, shape) give its 720x480 widescreen modes 16/9; the
// camera's perspective (0x2D4AE0) keeps the vertical angle and divides by that shape, so a wider value widens the view
// to the sides. Setting widescreen 2 puts the screen's shape there (renderer_aspect). The same function turns the
// vertical angle (degrees) into half of it in radians with fmul [0x476EBC] (pi / 360, read nowhere else): that
// instruction reads g_half_degree instead, scaled by setting field_of_view.
constexpr uint32_t kWideModeShapes[] = {0x004B4D98, 0x004B4DB8};
constexpr uint32_t kSixteenNinths = 0x3FE38E39;  // 16/9 as the game stores it
constexpr uint32_t kHalfDegreeSite = 0x002D4B24;   // fmul dword ptr [0x476EBC]
constexpr float kHalfDegree = 0.0087266462f;        // pi / 360
volatile float g_half_degree = kHalfDegree;

// The menus drawn on the city's buildings, on a screen wider than 4:3: the camera a little nearer (the angle 87%, about
// 15% larger), so the menu fills more of the width and less empty city shows beside it (asked 8 Dec 2026). Not in the
// city, races or the garage, whose camera keeps field_of_view alone.
constexpr float kMenuView = 0.87f;

void scale_field_of_view() {
    const bool menus = !input_in_world() && !input_in_garage() && renderer_aspect() > 1.34f;
    g_half_degree = kHalfDegree * std::clamp(setting("field_of_view"), 50.0f, 150.0f) / 100 * (menus ? kMenuView : 1);
}

void patch_shape_and_field_of_view() {
    const float shape = renderer_aspect();
    for (const uint32_t address : kWideModeShapes) {
        auto* value = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(address));
        if (*value != kSixteenNinths) {
            log_line("HLE: video mode shape at %08X does not match this XBE, not changed", address);
        } else if (shape > 16.0f / 9.0f) {
            std::memcpy(value, &shape, sizeof(shape));
            log_line("HLE: video mode shape at %08X set to %.3f", address, shape);
        }
    }
    auto* code = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(kHalfDegreeSite));
    static const uint8_t kFmul[] = {0xD8, 0x0D, 0xBC, 0x6E, 0x47, 0x00};
    if (std::memcmp(code, kFmul, sizeof(kFmul)) != 0) {
        log_line("HLE: field of view at %08X does not match this XBE, not patched", kHalfDegreeSite);
        return;
    }
    const auto ours = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&g_half_degree));
    std::memcpy(code + 2, &ours, sizeof(ours));
    scale_field_of_view();
    log_line("HLE: field of view at %08X reads the port's copy", kHalfDegreeSite);
}

// --- time stamp counter ---
//
// The game turns the CPU time stamp counter into time assuming the Xbox's 733 MHz: its millisecond clock (0x1A1C00)
// divides rdtsc by 733333 and XAPI's QueryPerformanceFrequency returns 733333333. The PC's counter runs at several
// GHz, so everything timed that way went 5-6 times too fast (menu key repeat made the controller "too sensitive").
// These rdtsc sites read a 733 MHz counter made from the game's performance counter instead (game_ticks: from the
// game's start, without the time it spent paused in the in-game menu).
//
// From the start: counted from Windows' start, after days of uptime the menus' float clock ([0x534674]+0x160, read
// by mcFeMemCard) began at hundreds of thousands of seconds, where a 1/60 s step is under half a float step and is
// lost: the clock stood still and "Checking saved games" waited for ever for its 0.5 s (issue #12; at 30 fps the
// 1/30 s step rounded up and it passed).

constexpr uint64_t kXboxCpuHz = 733333333;

uint64_t xbox_time_stamp() {
    static const uint64_t frequency = [] {
        LARGE_INTEGER value;
        QueryPerformanceFrequency(&value);
        return static_cast<uint64_t>(value.QuadPart);
    }();
    const auto counter = static_cast<uint64_t>(game_ticks());
    return counter / frequency * kXboxCpuHz + counter % frequency * kXboxCpuHz / frequency;
}

// Replaces "rdtsc; ret": the result in edx:eax, every other register kept.
__declspec(naked) void rdtsc_function() {
    __asm {
        push ecx
        call xbox_time_stamp
        pop ecx
        ret
    }
}

// Replaces "push edx; rdtsc; pop edx; ret": the low half in eax, edx kept.
__declspec(naked) void rdtsc_low_function() {
    __asm {
        push ecx
        push edx
        call xbox_time_stamp
        pop edx
        pop ecx
        ret
    }
}

// XAPI QueryPerformanceCounter (0x32633B): rdtsc into the LARGE_INTEGER, returns TRUE.
uint32_t __stdcall query_performance_counter(uint64_t* counter) {
    *counter = xbox_time_stamp();
    return 1;
}

// --- frame step ---
//
// The game's time manager (0x20B6F0) gives every frame a step in seconds, read by physics and animation (0x4B2D48).
// Most of the game uses a fixed step, set by 0x20BB00 for the frame rate it had on the Xbox: 1/60 s in menus, 1/30 s in
// races (a frame every second 60 Hz blank). The port's 60 fps doubles the vertical blank, so a race draws twice as
// many frames and ran at double speed. The fixed step is now the time the game's frames really take on screen: the
// average number of blanks between the last shown frames (time_frame_shown), at the port's blank rate.
//
// Elsewhere the measured frame time is rounded *up* to 1/60, 1/30, 1/20 or 1/15 s: exact on the Xbox, whose frames
// came on whole blanks, but here the measurement jitters and a frame a little over 1/60 s became 1/30. It is now
// rounded to the nearest 1/60 s, the error carried to the next frame so that game time follows real time.

float* const g_step = reinterpret_cast<float*>(0x4B2D48);           // this frame's step
float* const g_steps_per_second = reinterpret_cast<float*>(0x4B2D50);
float* const g_fixed_rate = reinterpret_cast<float*>(0x4B2D54);
float* const g_fixed_step = reinterpret_cast<float*>(0x4B2D58);
uint32_t* const g_fixed_count = reinterpret_cast<uint32_t*>(0x4B2D64);
uint32_t* const g_fixed_mode = reinterpret_cast<uint32_t*>(0x534770);

std::atomic<float> g_frame_period{0};  // seconds between the game's shown frames; 0 until measured

// Also from the GPU thread (time_frame_shown), at any moment of the game's frame: only the fixed step, which the time
// manager reads once a frame (and a replay records, replay_fixed_step). The steps a second the game's physics read
// (0x4B2D50) are set from that step by the time manager itself, on the game's thread (0x20BA1F): written from here,
// in the middle of a frame, a race and its replay could read them at other frames (issue 30).
void use_fixed_step(float step) {
    *g_fixed_step = step;
    static float logged = 0;  // only clear changes (the step follows the frame rate)
    if (step > logged * 1.2f || step < logged / 1.2f) {
        log_line("time: fixed frame step %.4f s", step);
        logged = step;
    }
}

// From a race's start (the race's state 2, a new race or its replay) to the moment it goes (state 3, half a second of
// the countdown later) the fixed step is the frame rate's: 1/30, 1/60 or 1/120 s. Measured there, it took the pace of
// the loading screen's last frames in a new race (2/60 or 3/120 s) and not in its replay, which starts from the race
// already loaded: the car settled otherwise on its wheels, and the replay, checked against the race every 30 frames,
// ended at once (issue 30). time_frame_shown leaves the step alone in between and measures afresh after it.
std::atomic<bool> g_race_starting{false};
float nominal_step() { return 1.0f / std::clamp(setting_at_start("frame_rate"), 30.0f, 120.0f); }

// The frames a second the game had on the Xbox where it is now (count * rate: 60 in menus, 30 in races), for what it
// does once a frame (the smoke below).
float g_xbox_frame_rate = 30;

void __cdecl set_fixed_step(float rate, uint32_t count) {
    const float xbox_rate = std::clamp(static_cast<float>(count) * rate, 15.0f, 120.0f);
    if (xbox_rate != g_xbox_frame_rate) log_line("time: %.0f frames a second on the Xbox here", xbox_rate);
    g_xbox_frame_rate = xbox_rate;
    *g_fixed_rate = rate;
    *g_fixed_count = count;
    *g_fixed_mode = 1;
    const float period = g_frame_period;
    use_fixed_step(period > 0 ? period : 1.0f / (static_cast<float>(count) * rate));
    *g_step = *g_fixed_step;
    *g_steps_per_second = 1.0f / *g_fixed_step;
}
// The shortest step and the unit steps are whole multiples of: 1/60 s as on the Xbox, 1/120 s at 120 fps
// (apply_hle_patches sets it before the game runs).
float g_step_unit = 1.0f / 60;
constexpr float kMaximumCarry = 1.0f / 20;

// Steps a second at the shortest step: 60, or 120 with frame_rate 120.
float step_rate() { return nv2a_vblank_hz() >= 240 ? 120.0f : 60.0f; }
float g_step_carry = 0;

// Replaces the round-up (0x20B737, measured seconds in xmm0); stores the step and continues at 0x20B776 like it.
__declspec(naked) void quantize_frame_step() {
    __asm {
        addss xmm0, g_step_carry  // wanted = measured + carry
        movss xmm1, xmm0
        divss xmm1, g_step_unit
        cvtss2si eax, xmm1        // nearest whole sixtieths, at least one
        cmp eax, 1
        jge whole
        mov eax, 1
    whole:
        cvtsi2ss xmm1, eax
        mulss xmm1, g_step_unit
        subss xmm0, xmm1          // carry = wanted - step, kept small
        movss xmm2, kMaximumCarry
        minss xmm0, xmm2
        xorps xmm2, xmm2
        subss xmm2, kMaximumCarry
        maxss xmm0, xmm2
        movss g_step_carry, xmm0
        movaps xmm0, xmm1
        mov eax, 0x004B2D70
        movss dword ptr [eax], xmm0
        push 0x0020B776
        ret
    }
}

// A replay is the race played again from its inputs, checked against the car's recorded place every 30 frames
// (0x2DAC0): any difference ends it ("EndReplay", issue 30). The time manager records the measured step in the
// replay's stream (0x20E9C0, 2 bytes in 1/65535 s) and reads it back when playing (0x20E2D0), but not the fixed step
// (0x20B942), constant on the Xbox. Here the fixed step follows the frames shown (time_frame_shown), on another
// thread: at 60 and 120 fps it changed at other frames in the replay than in the race, and the replay ended within
// a second or two. The fixed step now goes in the stream too while one is open ([0x534AC4]), read back when it plays
// ([0x534A9C]), the same 2 bytes as the measured step; with no stream it is used as it is.
const float kReplayStepScale = 65535.0f;
__declspec(naked) void replay_fixed_step() {  // replaces "movss xmm0,[4B2D58h]" at 0x20B942, back at 0x20B94A
    __asm {
        mov eax, 0x004B2D58
        movss xmm0, dword ptr [eax]  // the fixed step
        mov eax, 0x00534AC4
        cmp dword ptr [eax], 0
        je done                      // no replay stream open
        sub esp, 16
        movups [esp], xmm1           // the game's clock, used after
        mov eax, 0x00534A9C
        cmp byte ptr [eax], 0
        je record
        mov eax, 0x0020E2D0          // playing: the step as it was recorded
        call eax
        jmp decode
    record:
        mulss xmm0, kReplayStepScale
        cvtss2si eax, xmm0
        push eax                     // kept
        push eax
        mov edx, 0x0020E9C0
        call edx
        add esp, 4
        pop eax
    decode:
        movzx eax, ax                // both ways the step the stream holds, so that the race and its replay agree
        cvtsi2ss xmm0, eax
        mov eax, 0x00448D88          // the game's 1/65535
        mulss xmm0, dword ptr [eax]
        movups xmm1, [esp]
        add esp, 16
    done:
        push 0x0020B94A
        ret
    }
}

// --- GPU channel ---
//
// Direct3D's kick-off (0x4163C0) flushes the write-back cache and writes PUT about 2,400 times a second, and a helper
// (0x416260) reads GET about 1,300 times: 11,000 of the game's 14,000 register traps a second, half of its core's time
// in the kernel. The flush does nothing on a PC (caches are coherent), so it goes, and PUT and GET are reached by a
// call. [device+0x1C20] can also point at a channel in memory (0x416440): that one is accessed as before.

// Replaces 0x4163E7-0x41641A: PUT in edx, device in esi; continues at 0x41641B with ecx and edx as the original left them.
__declspec(naked) void kick_off_without_trap() {
    __asm {
        mov ecx, dword ptr [esi + 0x1C20]
        and edx, 0x0FFFFFFF
        cmp ecx, kNv2aUserChannel
        jne in_memory
        push ecx
        push edx
        push edx
        call nv2a_kick_off
        add esp, 4
        pop edx
        pop ecx
        jmp done
    in_memory:
        mov dword ptr [ecx + 0x40], edx
    done:
        push 0x0041641B
        ret
    }
}

// Replaces 0x416260-0x416268: device in ecx, GET wanted in eax; edx is not live.
__declspec(naked) void read_get_without_trap() {
    __asm {
        mov eax, dword ptr [ecx + 0x1C20]
        cmp eax, kNv2aUserChannel
        jne in_memory
        push ecx
        call nv2a_dma_get
        pop ecx
        jmp done
    in_memory:
        mov eax, dword ptr [eax + 0x44]
    done:
        push 0x00416269
        ret
    }
}

// The WMA music decoder's overlap-add (WMADEC, 0x42CDCC and 0x42D12C) runs its loop of 16 samples as a do-while: with
// fewer than 16 samples left (the rest goes to the code after it) the count is 0, the first "dec eax" makes it -1,
// and the loop ran on for 4 billion turns, reading and writing past its buffers until a page was missing: the crash
// at a song change (issue #13; at 0x42D351 eax was -2231). On the Xbox it evidently never came to that; here, with
// the port's timing, it did. A count of 0 now goes straight past the loop, its registers as they were.
// D3D's fence wait (0x4165A0), when the GPU is still far from the fence (8 KB of commands or more), turns the NOPs
// reserved at the fence into a software method that sets an event (device+0x1DCC) and sleeps on it (0x4166E8). Far is
// measured from GET, which here follows the drawing; with the render thread the GPU thread has read well past it, so
// the NOPs could already be read as NOPs: the event never came and the game froze (switching cars in the garage at
// 120 fps, report 159174). The wait now also ends when the fence is passed, as the spin for a near fence does (signed,
// like the patched loop at 0x4166DD).
// The game's own KeWaitForSingleObject (in edi at the hook) waits on the event as before, so its set wakes the game
// at once; a timeout of 1 ms looks at the fence. (Polling with Sleep(1) cost frames: up to 15 ms a wait.)
void __stdcall wait_near_fence(uint32_t device, uint32_t fence);
using KeWaitForSingleObjectFunction = int32_t(__stdcall*)(uint32_t object, uint32_t reason, uint32_t mode,
                                                          uint32_t alertable, int64_t* timeout);
void __cdecl wait_fence_or_event(uint32_t device, uint32_t fence, uint32_t wait_function) {
    const auto wait = reinterpret_cast<KeWaitForSingleObjectFunction>(static_cast<uintptr_t>(wait_function));
    const auto issued = reinterpret_cast<volatile uint32_t*>(device + 0x2C);
    const auto* done = reinterpret_cast<volatile uint32_t*>(*reinterpret_cast<volatile uint32_t*>(device + 0x30));
    // DEBUG: how often the event came, how often the fence was passed without it, and the time spent.
    static uint32_t waits = 0, by_event = 0, by_fence = 0;
    static uint64_t spent_us = 0;
    static ULONGLONG logged_at = GetTickCount64();
    LARGE_INTEGER start, end, frequency;
    QueryPerformanceCounter(&start);
    ++waits;
    for (;;) {
        int64_t timeout = -10000;  // 1 ms, relative, in 100 ns
        if (wait(device + 0x1DCC, 6, 1, 0, &timeout) == 0) {  // Executive, UserMode, as the game's own call
            // The event can be one left set by an earlier wait that ended on its fence, and it comes when the GPU
            // thread reads the method, before that fence is drawn: either way the fence may not be passed yet, and
            // the caller (0x416710) then hands out the space behind it without reading GET again.
            ++by_event;
            wait_near_fence(device, fence);
            break;
        }
        // Most waits outlast 1 ms with the event still to come (the GPU is simply far from the fence): sleep on it
        // again. Spinning here instead (4 ms of SwitchToThread after each timeout) kept the game's core busy most
        // of the time, 650 ms a second in a drive (28 Nov 2026), for frames a slower or hotter PC could not spare.
        if (static_cast<int32_t>(*issued - fence) >= static_cast<int32_t>(*issued - *done)) {
            ++by_fence;
            break;
        }
    }
    QueryPerformanceCounter(&end);
    QueryPerformanceFrequency(&frequency);
    spent_us += static_cast<uint64_t>((end.QuadPart - start.QuadPart) * 1000000 / frequency.QuadPart);
    if (GetTickCount64() - logged_at >= 10000) {
        log_line("d3d: DEBUG fence waits %u in 10 s: %u woken by the event, %u by the fence (event late or lost), %llu ms waited",
                 waits, by_event, by_fence, static_cast<unsigned long long>(spent_us / 1000));
        waits = by_event = by_fence = 0, spent_us = 0, logged_at = GetTickCount64();
    }
}

// D3D's wait for a near fence (0x4166CD) spins on the fence word until the GPU passes it. On the Xbox the GPU passes
// it in microseconds; here the render thread writes it once it has drawn that far, and at 60 fps the game spent half
// its core's time in that loop (CPU samples, 1 Dec 2026): a core kept busy for nothing, which a laptop pays for in
// clock speed. The wait now spins for 200 us (20 us cost frames at 120 fps), then sleeps on the word, which the render
// thread wakes when it writes a fence (nv2a.cpp, kBackEndWriteSemaphoreRelease); 1 ms at most per sleep, should a
// wake be missed.
void __stdcall wait_near_fence(uint32_t device, uint32_t fence) {
    const uint32_t issued = *reinterpret_cast<volatile uint32_t*>(device + 0x2C);
    auto* done = reinterpret_cast<volatile uint32_t*>(*reinterpret_cast<volatile uint32_t*>(device + 0x30));
    const auto passed = [&](uint32_t value) {
        return static_cast<int32_t>(issued - fence) >= static_cast<int32_t>(issued - value);
    };
    static const LONGLONG spin_ticks = [] {
        LARGE_INTEGER frequency;
        QueryPerformanceFrequency(&frequency);
        return frequency.QuadPart / 5000;  // 200 us
    }();
    LARGE_INTEGER start, now;
    QueryPerformanceCounter(&start);
    for (;;) {
        const uint32_t value = *done;
        if (passed(value)) return;
        QueryPerformanceCounter(&now);
        if (now.QuadPart - start.QuadPart < spin_ticks) {
            _mm_pause();
            continue;
        }
        uint32_t seen = value;
        WaitOnAddress(const_cast<uint32_t*>(done), &seen, sizeof(seen), 1);
    }
}

// Replaces "mov edx,[esi+30h]; mov esi,[esi+2Ch]" at 0x4166CD (esi = device, edi = fence) and the loop after it,
// then leaves as its epilogue at 0x4166E1 does.
__declspec(naked) void d3d_near_fence_wait() {
    __asm {
        push edi
        push esi
        call wait_near_fence
        push 004166E1h
        ret
    }
}

// Replaces "add esi,1DCCh" at 0x4166EE (esi = device, edi = KeWaitForSingleObject just loaded, ebp = the fence's record, whose first word the spin at 0x4166CD
// waits for when it comes from the same place) and returns for the function, as its own epilogue at 0x416703 does: pop
// ebx, ebp, edi, esi; ret 8.
__declspec(naked) void d3d_fence_event_wait() {
    __asm {
        push edi
        push dword ptr [ebp]
        push esi
        call wait_fence_or_event
        add esp, 12
        pop ebx
        pop ebp
        pop edi
        pop esi
        ret 8
    }
}

__declspec(naked) void wma_overlap_first() {
    __asm {
        movd mm0, dword ptr [ebp - 1Ch]
        movd mm1, dword ptr [ebp - 24h]
        mov eax, dword ptr [ebp - 30h]
        test eax, eax
        jz none
        push 0042CDCCh
        ret
    none:
        push 0042D0A8h
        ret
    }
}
__declspec(naked) void wma_overlap_second() {
    __asm {
        movd mm0, dword ptr [ebp - 1Ch]
        movd mm1, dword ptr [ebp - 24h]
        mov eax, dword ptr [ebp - 40h]
        test eax, eax
        jz none
        push 0042D12Ch
        ret
    none:
        push 0042D428h
        ret
    }
}

// The WMA decoder's Process (0x4259B1) fills a packet in a loop: each turn decodes up to 2048 samples (0x4268AF), and a
// short turn makes the next one first move to the next WMA packet (0x426732). A song stopped with the D-pad is read on
// by XACT to its end (its late packets go back as played, issue 43), but the game has already closed a custom
// soundtrack's file: every read fails, every turn decodes nothing, the next packet is "found" each time, and the loop
// never ended (the game froze at a song change, custom playlists, 0.4.4). After 64 empty turns in a row the packet ends
// with the error the loop gives when the next WMA packet cannot be found. Replaces "cmp eax,edi; jae; or [esi+40h],1"
// at 0x425A22; back at 0x425A2A, or at 0x425A37 (the error).
uint32_t g_wma_empty_turns = 0;  // XACT decodes on the game's thread only

void __cdecl log_wma_stopped() {
    static uint32_t logged = 0;
    if (logged++ < 10) log_line("music: a WMA stream decoded nothing 64 times in a row (its file closed?): ended with an error");
}

__declspec(naked) void wma_turn_check() {
    __asm {
        cmp eax, edi
        jae progress
        or dword ptr [esi + 40h], 1
        test eax, eax
        jnz progress
        inc g_wma_empty_turns
        cmp g_wma_empty_turns, 64
        jb back
        mov g_wma_empty_turns, 0
        call log_wma_stopped
        push 00425A37h
        ret
    progress:
        mov g_wma_empty_turns, 0
    back:
        push 00425A2Ah
        ret
    }
}

// XACT plays a custom playlist's next song from a thread of the list's own (0x410B07): under the list's lock (+7Ch) it opens
// the file (+1Ch) and starts the sound, which takes XACT's lock (0x410FBC). The game's thread, inside XACT's lock, takes the
// list's when it stops a song of the list (0x4106EC): each waited for the other and the game stopped for good as a song
// ended (issue 74). In place of "call 0x40EDB3" (start the sound) at 0x410B8A, after the file is open: XACT's lock held while
// a slow drive opened it stopped the picture.
struct GameLock {  // a critical section of the game's, through the kernel functions it imports
    uint32_t section;
    template <class Result>
    Result call(uint32_t import) const {
        return (*reinterpret_cast<Result(__stdcall* const*)(uint32_t)>(import))(section);
    }
    void lock() const { call<void>(0x447738); }
    void unlock() const { call<void>(0x447734); }
    bool try_lock() const { return call<uint8_t>(0x447838) != 0; }
};
int32_t __stdcall start_playlist_song(uint8_t* list, uint32_t bank, const void* cue, void** started) {
    const GameLock lists{address_of(list + 0x7C)}, xact{0x410FBC};
    uint32_t& state = *reinterpret_cast<uint32_t*>(list + 0x5C);  // 2 a song plays, 3 it stopped, 4 the list is going
    const uint32_t& file = *reinterpret_cast<const uint32_t*>(list + 0x1C);  // closed when another song is asked for
    if (!lock_outer(lists, xact, [&] { return state != 4 && file != 0xFFFFFFFF; })) return 0;
    if (state == 3) state = 2;  // the last song's stop, which came in between
    using Function = int32_t(__stdcall*)(uint32_t, const void*, void**);
    const int32_t result = reinterpret_cast<Function>(0x40EDB3)(bank, cue, started);
    xact.unlock();
    return result;
}
__declspec(naked) void start_playlist_song_hook() {
    __asm {
        push esi  // before the call's own three
        call start_playlist_song
        push 00410B8Fh
        ret
    }
}

// MC3_TRACE_UNLOCK=1: what the game asks its "is it unlocked?" (0x292CD0, thiscall (type, id, default), ret 0Ch,
// answer in AL; sick-xport analisi-0.5.0/E-sblocca-xbe.md), for an "unlock all" of our own: each (type, id, caller) in
// the log once, and again when its answer changes, with how deep in the progress cache's recount (0x292D70) it came.
// Nothing changes for the game.
volatile int g_unlock_cache_depth = 0;  // the game's code runs on one core

void __stdcall trace_unlock(uint32_t type, uint32_t id, uint32_t fallback, uint32_t from, uint32_t result) {
    static std::mutex mutex;
    static std::map<std::tuple<uint32_t, uint32_t, uint32_t>, uint32_t> seen;
    std::lock_guard<std::mutex> lock(mutex);
    const auto [it, added] = seen.try_emplace({type, id, from}, result);
    if (!added && it->second == result) return;
    it->second = result;
    log_line("unlock: type %u id %08X default %u from %08X cache %d -> %u", type, id, fallback, from,
             g_unlock_cache_depth, result);
}

__declspec(naked) void unlock_query_original() {  // the 7 bytes the jump covers, then the rest of it
    __asm {
        sub esp, 14h
        mov edx, dword ptr [esp + 20h]
        push 0x00292CD7
        ret
    }
}
__declspec(naked) void unlock_query_traced() {
    __asm {
        push ecx                         // this
        push dword ptr [esp + 16]        // default
        push dword ptr [esp + 16]        // id
        push dword ptr [esp + 16]        // type
        mov ecx, dword ptr [esp + 12]
        call unlock_query_original       // ret 0Ch
        movzx eax, al
        push eax                         // kept
        push eax                         // result
        push dword ptr [esp + 12]        // caller
        push dword ptr [esp + 28]        // default
        push dword ptr [esp + 28]        // id
        push dword ptr [esp + 28]        // type
        call trace_unlock
        pop eax
        pop ecx
        ret 0Ch
    }
}
__declspec(naked) void unlock_cache_original() {  // the 5 bytes the jump covers
    __asm {
        push ebp
        mov ebp, dword ptr [esp + 8]
        push 0x00292D75
        ret
    }
}
__declspec(naked) void unlock_cache_traced() {  // thiscall (list, notify), ret 8; ecx untouched
    __asm {
        inc g_unlock_cache_depth
        push dword ptr [esp + 8]
        push dword ptr [esp + 8]
        call unlock_cache_original
        dec g_unlock_cache_depth
        ret 8
    }
}

// The nitrous gauge (0xD4440, hudNitro's draw: edi = the car, esi = the widget, its player at +0xC) at 0xD4486, where
// it takes the car's nitrous (car +0x180): the bottles it holds (+0xE, the game shows 5 at most), those left (+0x12)
// and, while one burns (+0x20), what is left of that one (+0x1C). mc3port's HUD draws them. The same bytes in the
// European and USA executables.
void __stdcall nitro_gauge_drawn(const uint8_t* widget, const uint8_t* car) {
    const uint8_t* nitrous = *reinterpret_cast<const uint8_t* const*>(car + 0x180);
    const int bottles = *reinterpret_cast<const int16_t*>(nitrous + 0x0E);
    const int full = std::min<int>(*reinterpret_cast<const int16_t*>(nitrous + 0x12), 5);
    const float burning = nitrous[0x20] ? std::clamp(*reinterpret_cast<const float*>(nitrous + 0x1C), 0.0f, 1.0f) : 0;
    hud_nitro(*reinterpret_cast<const uint32_t*>(widget + 0x0C), bottles, static_cast<float>(full) + burning);
}
__declspec(naked) void nitro_gauge_hook() {
    __asm {
        pushad
        push edi
        push esi
        call nitro_gauge_drawn
        popad
        mov ecx, dword ptr [edi + 180h]  // the 6 bytes the jump covers
        push 0x000D448C
        ret
    }
}

// The dials: the speedometer's draw (0xDA500, ebx = the widget, its player at +0xC) where it takes the car (+0x440, its
// speed in m/s at +0xB0; none in the garage) to turn the needle by speed over the dial's end (one over it at +0x3C), and
// the rev counter's (0xD3C20) where it takes the engine (+0x43C: its speed at +8 and the most at +0x40, in radians a
// second). mc3port's HUD shows them in figures and on dials of its own. The same bytes in the European and USA executables.
void __stdcall speedometer_drawn(const uint8_t* widget) {
    const uint8_t* car = *reinterpret_cast<const uint8_t* const*>(widget + 0x440);
    hud_speed(*reinterpret_cast<const uint32_t*>(widget + 0x0C), car ? *reinterpret_cast<const float*>(car + 0xB0) * 2.237f : 0,
              1 / *reinterpret_cast<const float*>(widget + 0x3C));
}
__declspec(naked) void speedometer_hook() {
    __asm {
        pushad
        push ebx
        call speedometer_drawn
        popad
        mov eax, dword ptr [ebx + 440h]  // the 6 bytes the jump covers
        push 0x000DA51A
        ret
    }
}
void __stdcall rev_counter_drawn(const uint8_t* widget) {
    const uint8_t* engine = *reinterpret_cast<const uint8_t* const*>(widget + 0x43C);
    constexpr float kRpm = 9.5493f;  // a radian a second
    hud_revs(*reinterpret_cast<const uint32_t*>(widget + 0x0C), *reinterpret_cast<const float*>(engine + 0x08) * kRpm,
             *reinterpret_cast<const float*>(engine + 0x40) * kRpm);
}
__declspec(naked) void rev_counter_hook() {
    __asm {
        pushad
        push ebx
        call rev_counter_drawn
        popad
        mov ecx, dword ptr [ebx + 43Ch]  // the 6 bytes the jump covers
        push 0x000D3C3A
        ret
    }
}

// The cheats are for one's own games: off in a network one, as the game does with its own "no damage" code.
bool in_network_game() {
    const auto* session = *reinterpret_cast<const uint8_t* const*>(0x0053F2E0);
    return session && session[0x108];
}

// Infinite nitrous: whether a player can light a bottle (0x128CA0, ecx = the car's nitrous), asked only where a
// player's button is read (0x2CA159; the opponents ask 0x128E00), so the bottles are filled up there. A car without
// any gets one. The same bytes in the European and USA executables.
bool g_infinite_nitro = false;
void __stdcall refill_nitro(uint8_t* nitrous) {
    if (!g_infinite_nitro || in_network_game()) return;
    auto* left = reinterpret_cast<int16_t*>(nitrous + 0x12);
    *left = std::max({*left, *reinterpret_cast<const int16_t*>(nitrous + 0x0E), int16_t{1}});
}
__declspec(naked) void nitro_usable() {
    __asm {
        pushad
        push ecx
        call refill_nitro
        popad
        mov eax, 0x0050A190
        mov al, byte ptr [eax]  // the instruction the jump covers
        push 0x00128CA5
        ret
    }
}

// Whether the career has unlocked the vehicle's special ability (0x289EB0, thiscall (vehicle's class), ret 4), asked
// only when a car is made (0x2BFAB1 and after), in Arcade too: with an ability chosen in the Cheats page it has.
bool g_ability_chosen = false;
bool __cdecl ability_given() { return g_ability_chosen && !in_network_game(); }
__declspec(naked) void ability_unlocked() {
    __asm {
        push ecx
        call ability_given
        pop ecx
        test al, al
        jnz given
        mov eax, 0x0053F2F0
        mov al, byte ptr [eax]  // the instruction the jump covers
        push 0x00289EB5
        ret
    given:
        ret 4
    }
}

// XACT in the game. Its engine (the pointer at 0x410FA8) is made with 176 voices, 168 of them 2D, and a wave bank
// holds one while it is registered. The game ignores a registration that fails, marks the bank loaded anyway and later
// unregisters the null pointer, which XACT reads (0x40701F): the crash in the garage. Why a registration fails is not
// known yet, so a failure goes to the log with XACT's counts. The same bytes in the European and USA executables.
uint32_t xact_list_length(const uint8_t* head) {
    uint32_t count = 0;
    for (const uint8_t* node = *reinterpret_cast<const uint8_t* const*>(head); node && node != head && count < 2000;
         node = *reinterpret_cast<const uint8_t* const*>(node)) {
        ++count;
    }
    return count;
}

// The game's 80 sound slots (0x564508, 0xBC bytes each) begin with the source that places the slot's sound: a voice too.
// A slot that gets a new source writes it over the old one (0x33A47D), which it releases only once a frame, if its sound
// has ended by then (0x33A6F0): the voice of a source lost that way never came back.
uint32_t g_lost_sources_freed = 0, g_lost_sources_held = 0;  // held: by its sound, which frees it when it ends

uint32_t slots_with_source() {
    uint32_t count = 0;
    for (uint32_t slot = 0; slot < 80; ++slot) count += *reinterpret_cast<const uint32_t*>(0x564508 + slot * 0xBC) != 0;
    return count;
}

void log_xact_state(const char* what) {
    const uint8_t* engine = *reinterpret_cast<const uint8_t* const*>(0x410FA8);
    if (!engine) return;
    const auto value = [engine](uint32_t at) { return *reinterpret_cast<const uint32_t*>(engine + at); };
    log_line("xact: %s: %u 2D and %u 3D voices free, %u released voices kept, %u waiting for a read, %u wave banks, "
             "%u sounds, %u slots with a source, %u lost sources released (%u still playing)",
             what, value(0x80), value(0x88), xact_list_length(engine + 0x1C), xact_list_length(engine + 0x24),
             xact_list_length(engine + 0x44), xact_list_length(engine + 0x5C), slots_with_source(),
             g_lost_sources_freed + g_lost_sources_held, g_lost_sources_held);
}

void log_wave_bank_failure(int32_t result) {
    static uint32_t logged = 0;
    if (logged++ >= 20) return;
    char what[64] = {};
    std::snprintf(what, sizeof(what), "wave bank not registered (error %08X)", static_cast<uint32_t>(result));
    log_xact_state(what);
}

// The first instructions of each function, which the jump covers, then on with the rest of it.
__declspec(naked) void register_wave_bank_original() {
    __asm {
        push esi
        push edi
        push 0x00407597
        push 0x00405A80
        ret
    }
}
__declspec(naked) void register_streamed_wave_bank_original() {
    __asm {
        push esi
        push edi
        push 0x004075DA
        push 0x00405A80
        ret
    }
}

__declspec(naked) void create_sound_source_original() {
    __asm {
        push esi
        push edi
        push 0x00407515
        push 0x00405A80
        ret
    }
}

// IXACTEngine::CreateSoundSource, which only the slots' code calls: the source still in the slot is released first.
int32_t __stdcall create_sound_source(void* engine, uint32_t flags, void** source) {
    if (*source) {
        const uint32_t references = reinterpret_cast<uint32_t(__stdcall*)(void*)>(0x4079FB)(*source);
        ++(references ? g_lost_sources_held : g_lost_sources_freed);
        *source = nullptr;
    }
    using Function = int32_t(__stdcall*)(void*, uint32_t, void**);
    return reinterpret_cast<Function>(&create_sound_source_original)(engine, flags, source);
}

int32_t __stdcall register_wave_bank(void* engine, void* data, uint32_t size, void** bank) {
    using Function = int32_t(__stdcall*)(void*, void*, uint32_t, void**);
    const int32_t result = reinterpret_cast<Function>(&register_wave_bank_original)(engine, data, size, bank);
    if (result < 0) log_wave_bank_failure(result);
    return result;
}

int32_t __stdcall register_streamed_wave_bank(void* engine, void* parameters, void** bank) {
    using Function = int32_t(__stdcall*)(void*, void*, void**);
    const int32_t result =
        reinterpret_cast<Function>(&register_streamed_wave_bank_original)(engine, parameters, bank);
    if (result < 0) log_wave_bank_failure(result);
    return result;
}

void __cdecl log_null_wave_bank() {
    static uint32_t logged = 0;
    if (logged++ < 20) log_line("xact: a wave bank that was never registered is unregistered: skipped");
}

// IXACTEngine::UnRegisterWaveBank (stdcall (engine, bank)): without a bank there is nothing to do, and 0 is "done".
__declspec(naked) void unregister_wave_bank() {
    __asm {
        cmp dword ptr [esp + 8], 0
        je no_bank
        push esi
        push edi
        push 0x00407619
        push 0x00405A80
        ret
    no_bank:
        call log_null_wave_bank
        xor eax, eax
        ret 8
    }
}

// --- smoke at 60 and 120 fps ---
//
// The game's particles move and age by the frame's step (0x4B2D48), but three things in its smoke count frames, made
// for the frame rate the game had on the Xbox (g_xbox_frame_rate: 60 in menus, 30 in races):
//  - a tyre smoke (0x79BB0, per car, while [[0x4D6308]] is on): each wheel whose flag says it slips emits one particle
//    a frame (Emit(1), 0x7A160). Now one an Xbox frame at any frame rate,
//    a count kept per car and wheel in 1/120 s.
//  - the second kind of particles (update 0x21E380: surface, skid and burnout smoke) fade and turn by whole steps a
//    frame, written for 1/60 s and scaled by step * 60, then cut to whole numbers (cvttss2si 0x21E586, 0x21E5DD): at
//    120 fps a -1 a sixtieth became 0 a frame and the smoke never faded, then vanished at the end of its life. The
//    scale is now the whole sixtieths a clock kept for the system passed this frame: 2 at 30 fps as before, 1 at 60,
//    0 or 1 at 120. Its size, a float, keeps growing by step * 60 (0x21E5E8).
//  - the same system turns its pictures one frame a call (0x21E6B0) and counts [this+0x3C] down by one (0x21E728): now
//    by the Xbox frames that clock passed.
// Particles do not move cars, but their emitter may draw the game's random numbers: the counts restart with each
// race and its replay (race_state_changed), and they follow the replay's steps, so both emit alike.

struct WheelSmoke {
    uint32_t car;
    float clocks[4];  // per wheel, under a second
};
WheelSmoke g_wheel_smoke[16] = {};
uint32_t g_wheel_smoke_next = 0;  // slot taken when no slot has the car

// MC3_TRACE_SMOKE=1: the tyre smoke's calls and particles every 10 s (diagnostic).
const bool g_trace_smoke = GetEnvironmentVariableA("MC3_TRACE_SMOKE", nullptr, 0) != 0;
uint32_t g_smoke_calls = 0, g_smoke_emitted = 0, g_smoke_updates = 0, g_smoke_sixtieths = 0;

void trace_smoke() {
    static uint64_t next = 0;
    const uint64_t now = GetTickCount64();
    if (next == 0) next = now + 10000;
    if (now < next) return;
    next = now + 10000;
    const auto* flag = *reinterpret_cast<const uint8_t* const*>(0x4D6308);  // the tyre smoke's switch (0x7A002)
    log_line("smoke: last 10 s, tyre smoke %u calls, %u particles (switch %d); particle updates %u, %u sixtieths",
             g_smoke_calls, g_smoke_emitted, flag ? *flag : -1, g_smoke_updates, g_smoke_sixtieths);
    g_smoke_calls = g_smoke_emitted = g_smoke_updates = g_smoke_sixtieths = 0;
}

// Particles for this car's wheel (0..3) this frame: one an Xbox frame of game time.
uint32_t __cdecl tyre_smoke_count(uint32_t car, uint32_t wheel) {
    WheelSmoke* slot = nullptr;
    for (WheelSmoke& s : g_wheel_smoke) {
        if (s.car == car) slot = &s;
    }
    if (!slot) {
        slot = &g_wheel_smoke[g_wheel_smoke_next++ % 16];
        *slot = {car, {}};
    }
    float& clock = slot->clocks[wheel & 3];
    const float step = std::clamp(*g_step, 0.0f, 1.0f);
    const uint32_t count = whole_steps_passed(clock, step, g_xbox_frame_rate);
    clock = std::fmod(clock + step, 1.0f);
    if (g_trace_smoke) {
        ++g_smoke_calls;
        g_smoke_emitted += count;
        trace_smoke();
    }
    return count;
}

// Replaces "mov ecx,[5018E0h]; mov edx,[ecx]; push 1; call [edx+10h]" at 0x7A160 (esi the car, ebp the wheel times
// 0x14), back at 0x7A16D.
__declspec(naked) void tyre_smoke_emit() {
    __asm {
        mov eax, ebp
        mov ecx, 0x14
        xor edx, edx
        div ecx
        push eax
        push esi
        call tyre_smoke_count
        add esp, 8
        test eax, eax
        jz done
        push eax
        mov ecx, 0x005018E0
        mov ecx, dword ptr [ecx]
        mov edx, dword ptr [ecx]
        call dword ptr [edx + 10h]
    done:
        push 0x0007A16D
        ret
    }
}

uint32_t g_particle_frames = 0;  // this call's Xbox frames, for the pictures and the countdown
float g_particle_growth = 0;     // this call's step * 60 as before, for the size, which grows smoothly

// The scale for the whole steps: sixtieths (and Xbox frames) that pass on this system's clock in this step. The
// clock is the port's: [this+0x40] starts again every update. Kept under a second, a whole number of both.
std::map<uint32_t, float> g_particle_clocks;

float __cdecl particle_sixtieths(uint32_t system, float step) {
    if (g_particle_clocks.size() > 256) g_particle_clocks.clear();  // systems come and go with the places
    float& clock = g_particle_clocks[system];
    const uint32_t sixtieths = whole_steps_passed(clock, step, 60);
    g_particle_frames = whole_steps_passed(clock, step, g_xbox_frame_rate);
    g_particle_growth = step * 60;
    if (step > 0) clock = std::fmod(clock + step, 1.0f);
    if (g_trace_smoke) {
        ++g_smoke_updates;
        g_smoke_sixtieths += sixtieths;
        trace_smoke();
    }
    return static_cast<float>(sixtieths);
}

// Replaces "mulss xmm0,[448DF0h]" (step * 60) at 0x21E392 (ebp the system, xmm0 and xmm5 the step), back at 0x21E39A.
__declspec(naked) void particle_scale() {
    __asm {
        sub esp, 8
        movss dword ptr [esp + 4], xmm5
        mov dword ptr [esp], ebp
        call particle_sixtieths
        fstp dword ptr [esp]
        movss xmm0, dword ptr [esp]
        mov eax, 0x004B2D48
        movss xmm5, dword ptr [eax]  // the step again, as 0x21E383 read it
        add esp, 8
        push 0x0021E39A
        ret
    }
}

// Replaces "movss xmm1,[eax+20h]; lea ecx,[ebx+edx+4]; mulss xmm1,xmm0" at 0x21E5E8, back at 0x21E5F5: the size
// grows by step * 60 as before, not by whole sixtieths.
__declspec(naked) void particle_growth() {
    __asm {
        movss xmm1, dword ptr [eax + 20h]
        lea ecx, [ebx + edx + 4]
        mulss xmm1, g_particle_growth
        push 0x0021E5F5
        ret
    }
}

// Replaces the picture's next frame at 0x21E6A5 (ecx the first, esi the end, eax free), back at 0x21E6BA:
// first + (frame - first + Xbox frames) % (end - first).
__declspec(naked) void particle_picture() {
    __asm {
        mov eax, dword ptr [ebp + 10h]
        lea edi, [ebx + eax]
        movsx eax, byte ptr [edi]
        sub eax, ecx
        add eax, g_particle_frames
        sub esi, ecx
        cdq
        idiv esi
        add dl, cl
        mov byte ptr [edi], dl
        push 0x0021E6BA
        ret
    }
}

// Replaces the countdown at 0x21E721 ("if ([ebp+3Ch] > 0) [ebp+3Ch]--"), back at 0x21E72C; not below 0.
__declspec(naked) void particle_countdown() {
    __asm {
        mov eax, dword ptr [ebp + 3Ch]
        test eax, eax
        jle done
        sub eax, g_particle_frames
        jge store
        xor eax, eax
    store:
        mov dword ptr [ebp + 3Ch], eax
    done:
        push 0x0021E72C
        ret
    }
}

// --- camera shake at 60 and 120 fps (issue 41) ---
//
// The camera's shakes (tune/camera/default.camfx: Shake, Rumble and DrivingRumble, the last one on while driving
// fast) add per axis amp * sin(phase), the phase moving by freq * the frame's time, and a random offset within
// +-random (0x2C4DB0, called three times a frame by 0x2C4F50). The sine follows time, but the random offset was drawn
// anew every frame: 30 times a second in a race on the Xbox, 120 here at 120 fps, so the camera shook four times as
// fast. It now changes once an Xbox frame of the frame's time (g_xbox_frame_rate) and is held in between. The game's
// random numbers are still drawn on every call, as before, so nothing else that draws them sees a different sequence.

float* const g_frame_time = reinterpret_cast<float*>(0x4B2D70);  // the frame's time, set by the time manager
uint32_t* const g_random_state = reinterpret_cast<uint32_t*>(0x4B2D04);

struct ShakeHold {
    float clock = 0;  // under a second, a whole number of Xbox frames
    float offset[3] = {};
    bool drawn = false;
};
std::map<const float*, ShakeHold> g_shake_holds;  // by the wave's phase, three a shake

// MC3_TRACE_SHAKE=1: the waves computed and the random offsets taken every 10 s (diagnostic).
const bool g_trace_shake = GetEnvironmentVariableA("MC3_TRACE_SHAKE", nullptr, 0) != 0;
uint32_t g_shake_calls = 0, g_shake_taken = 0;

void __cdecl camera_shake_wave(float* phase, const float* random, float* out, const float* frequency,
                               const float* amplitude, float rate, float scale) {
    const float time = *g_frame_time;
    if (g_shake_holds.size() > 256) g_shake_holds.clear();  // cameras come and go
    ShakeHold& hold = g_shake_holds[phase];
    const bool take = !hold.drawn || whole_steps_passed(hold.clock, time, g_xbox_frame_rate) > 0;
    for (int i = 0; i < 3; ++i) {
        phase[i] += frequency[i] * (time * rate);
        *g_random_state = *g_random_state * 214013 + 2531011;
        const float drawn = static_cast<float>((*g_random_state >> 16) & 0x7FFF);
        const float low = 0 - random[i];
        if (take) hold.offset[i] = (random[i] - low) * drawn * (1.0f / 32768) + low;
        out[i] = (hold.offset[i] + amplitude[i] * static_cast<float>(std::sin(phase[i]))) * scale;
    }
    hold.drawn = true;
    if (time > 0) hold.clock = std::fmod(hold.clock + time, 1.0f);
    if (g_trace_shake) {
        ++g_shake_calls;
        g_shake_taken += take;
        static uint64_t next = 0;
        const uint64_t now = GetTickCount64();
        if (next == 0) log_line("camera shake: the first wave");
        if (next == 0) next = now + 10000;
        if (now >= next) {
            next = now + 10000;
            log_line("camera shake: last 10 s, %u waves, %u random offsets taken (%.0f Xbox frames a second)",
                     g_shake_calls, g_shake_taken, g_xbox_frame_rate);
            g_shake_calls = g_shake_taken = 0;
        }
    }
}

// Replaces the wave at 0x2C4DB0: ecx the phase, edx the random range, eax the result (returned in eax), then on the
// stack the frequency, the amplitude, the rate and the scale (the caller removes them). After "push eax" each
// argument in turn is 0x14 above esp.
__declspec(naked) void camera_shake_wave_hook() {
    __asm {
        push eax
        push dword ptr [esp + 14h]  // scale
        push dword ptr [esp + 14h]  // rate
        push dword ptr [esp + 14h]  // amplitude
        push dword ptr [esp + 14h]  // frequency
        push eax
        push edx
        push ecx
        call camera_shake_wave
        add esp, 28
        pop eax
        ret
    }
}

// --- how much of a shake stays in the camera, at 60 and 120 fps (issue 67) ---
//
// The shakes are added to the camera's own matrix (0x2C4F50, its only call at 0x2C5C67), and the next frame the camera
// moves on from there: it goes back to its place by a part of the way that follows the frame's time, while a whole
// shake is added every frame. At 120 fps they piled up, up to four times as far as in a race on the Xbox: at a turbo's
// start the camera swung round to the car's side. The frame shown keeps the whole shake; the camera now goes on with
// the frame's part of an Xbox frame of it, so that as much stays in a second at any frame rate.

struct ShakenCamera {
    float* matrix = nullptr;  // the camera's: three axes and the position
    float shown[12], next[12];
};
std::map<uint32_t, ShakenCamera> g_shaken_cameras;  // by the player's cameras (0x2C5B30), one a player

void __cdecl camera_shake(uint32_t cameras, float* matrix, const float* car) {
    ShakenCamera& camera = g_shaken_cameras[cameras];
    float before[12];
    std::copy(matrix, matrix + 12, before);
    void* const shakes = *reinterpret_cast<void**>(cameras + 0x14);
    reinterpret_cast<void(__thiscall*)(void*, float*, const float*)>(0x2C4F50)(shakes, matrix, car);
    camera.matrix = matrix;
    std::copy(matrix, matrix + 12, camera.shown);
    // The axes in between two are a hair short of 1: the camera takes its angles from them and makes them anew (0x362940).
    const float part = std::clamp(*g_frame_time * g_xbox_frame_rate, 0.0f, 1.0f);
    for (int i = 0; i < 12; ++i) camera.next[i] = before[i] + (matrix[i] - before[i]) * part;
}

// Before the cameras move on: the matrix the last shake left, unless the camera changed or something else moved it.
void __cdecl camera_shake_kept(uint32_t cameras) {
    const auto found = g_shaken_cameras.find(cameras);
    if (found == g_shaken_cameras.end() || !found->second.matrix) return;
    ShakenCamera& camera = found->second;
    const uint32_t view = *reinterpret_cast<uint32_t*>(cameras + 0xC);
    float* const matrix = reinterpret_cast<float*>(*reinterpret_cast<uint32_t*>(view + 0x2C) + 0xC);
    if (matrix == camera.matrix && std::memcmp(matrix, camera.shown, sizeof(camera.shown)) == 0)
        std::copy(camera.next, camera.next + 12, matrix);
    camera.matrix = nullptr;
}

// Replaces the call at 0x2C5C62 (esi the player's cameras, ecx the matrix, edx the car's position), back at 0x2C5C6C.
__declspec(naked) void camera_shake_hook() {
    __asm {
        push edx
        push ecx
        push esi
        call camera_shake
        add esp, 12
        push 0x002C5C6C
        ret
    }
}

// The start of the cameras' update (0x2C5B30, ecx the player's cameras), then its first instructions.
__declspec(naked) void cameras_update_hook() {
    __asm {
        push ecx
        push ecx
        call camera_shake_kept
        add esp, 4
        pop ecx
        push esi
        mov esi, ecx
        mov eax, dword ptr [esi + 5Ch]
        push 0x002C5B36
        ret
    }
}

// --- flights over the city in the menus, by time (issue 67) ---
//
// The camera's flight from one menu to another (mc3FeView, 0x15A1E0) lasts CityTransitions (3) counted 0.033 a frame:
// a second and a half at the 60 frames a second the menus had on the Xbox, half of it at 120 fps.

const float* const g_flight_step = reinterpret_cast<const float*>(0x448CA0);  // the game's 0.033

// Replaces "addss xmm1, [0x448CA0]" at 0x15A799 (the flags of the comparison before it are used after), back at
// 0x15A7A1.
__declspec(naked) void city_flight_step() {
    __asm {
        mov eax, g_flight_step
        movss xmm2, dword ptr [eax]
        mov eax, g_frame_time
        mulss xmm2, dword ptr [eax]
        mulss xmm2, g_xbox_frame_rate
        addss xmm1, xmm2
        push 0x0015A7A1
        ret
    }
}

// --- camera on hills and at speed, at 60 and 120 fps (issue 41) ---
//
// The chase camera tilts with the slope under the car's wheels (tune HillMin, HillMax, HillLerp; 0x3554E0) and sets its
// distance and field of view from the car's speed (0x2CF760). Both are smoothed by a fixed share of the way a frame,
// whatever the frame's time: at 120 fps they followed four times as fast as in a race on the Xbox, and the camera went
// up and down with every bump. The share is now that of the frame's time (share_over).

float __cdecl camera_share(float share) { return share_over(share, *g_frame_time * g_xbox_frame_rate); }

// Replaces "test eax,eax; movss [esp+4],xmm1" at 0x3555A8 (xmm1 the share; eax and xmm0 used after), back at 0x3555B0
// with the test's flags.
__declspec(naked) void hill_camera_share() {
    __asm {
        push eax
        sub esp, 8
        movss dword ptr [esp + 4], xmm0
        movss dword ptr [esp], xmm1
        call camera_share
        fstp dword ptr [esp]
        movss xmm1, dword ptr [esp]
        movss xmm0, dword ptr [esp + 4]
        add esp, 8
        pop eax
        movss dword ptr [esp + 4], xmm1
        test eax, eax
        push 0x003555B0
        ret
    }
}

// Replaces "old * (1 - share) + speed * share" at 0x2CF7AE (esi the camera: +268h the share, +26Ch the old value;
// [esp+0Ch] the speed), back at 0x2CF7D3 with the sum in xmm0, 0 in xmm3 and 1 in xmm4 as there.
__declspec(naked) void speed_camera_share() {
    __asm {
        push dword ptr [esi + 268h]
        call camera_share
        fstp dword ptr [esp]
        movss xmm1, dword ptr [esp]
        add esp, 4
        xorps xmm3, xmm3
        mov eax, 0x00447C1C  // the game's 1
        movss xmm4, dword ptr [eax]
        movaps xmm0, xmm4
        subss xmm0, xmm1
        mulss xmm0, dword ptr [esi + 26Ch]
        mulss xmm1, dword ptr [esp + 0Ch]
        addss xmm0, xmm1
        push 0x002CF7D3
        ret
    }
}

// --- pedestrians at 60 and 120 fps (issue 57) ---
//
// The pedestrians' animation moves on by a fixed count of its pictures an update, not by the step it is given
// (0x22B150), and the way it covers between two pictures is how far they walk: updated every frame, they walked twice
// as fast as in a race on the Xbox at 60 fps and four times at 120. Their update (0x2224A0, its only call at 0x1EDA6)
// now runs once an Xbox frame of the frame's time, with the steps since the last one. It draws the game's random
// numbers, so its clock starts again with each race and its replay, like the smoke's.

float g_pedestrian_clock = 0;  // under a second
float g_pedestrian_step = 0;   // steps since their last update

bool __cdecl pedestrians_due(float* step) {
    const float time = *g_frame_time;
    const bool due = whole_steps_passed(g_pedestrian_clock, time, g_xbox_frame_rate) > 0;
    if (time > 0) g_pedestrian_clock = std::fmod(g_pedestrian_clock + time, 1.0f);
    g_pedestrian_step += *g_step;
    if (!due) return false;
    *step = g_pedestrian_step;
    g_pedestrian_step = 0;
    return true;
}

// Replaces "mov edx,[4B2D48h]; push edx; call 2224A0h" at 0x1ED9F (ecx the pedestrians), back at 0x1EDAB.
__declspec(naked) void pedestrians_update() {
    __asm {
        sub esp, 4  // the step, the update's argument
        mov eax, esp
        push ecx
        push eax
        call pedestrians_due
        add esp, 4
        pop ecx
        test al, al
        jz skip
        mov eax, 0x002224A0
        call eax  // removes its argument
        push 0x0001EDAB
        ret
    skip:
        add esp, 4
        push 0x0001EDAB
        ret
    }
}

// The race's state (0x1C3B70, thiscall (state), ret 4; called with 2 by 0x273537 for a new race and for its replay):
// from 2 to the next state the fixed step is the frame rate's (g_race_starting).
void __stdcall race_state_changed(uint32_t state) {
    if (state == 2) {
        g_race_starting = true;
        std::fill(std::begin(g_wheel_smoke), std::end(g_wheel_smoke), WheelSmoke{});
        g_particle_clocks.clear();
        g_wheel_smoke_next = 0;
        g_pedestrian_clock = g_pedestrian_step = 0;
        g_frame_period = nominal_step();
        use_fixed_step(g_frame_period);
    } else {
        g_race_starting = false;
    }
}
__declspec(naked) void race_state_set() {
    __asm {
        pushad
        push dword ptr [esp + 36]  // the state
        call race_state_changed
        popad
        push esi                   // the 6 bytes the jump covers
        push edi
        mov edi, dword ptr [esp + 0Ch]
        push 0x001C3B76
        ret
    }
}

struct JumpPatch {
    const char* name;
    uint32_t address;
    std::vector<uint8_t> original;  // checked before patching
    const void* target;
};

// The song's title on a song change: the function at 0x1BDF0 looks the song's text up (or takes a custom soundtrack's
// name) and gives it to the HUD's message 0x18 with "call 0xB4B10" at 0x1BEDC (ecx = the HUD's messages, then 0x18
// and the text, UTF-16, on the stack). mc3port takes the text there. With its own HUD it draws it itself (hud.cpp)
// and gives the game an empty one; with the game's HUDs the game writes it, as on the Xbox, narrowed to the right
// width on screen (renderer_game.cpp; issue 34, asked to stay the game's on 3 Dec 2026). The same bytes in the
// European and the USA executables. (With the pause menu up the text goes to 0x144220 instead, the Flash variable
// "musicTrack": not taken.) A pick whose song the game did not take shows no title (song_pick_dropped).
const wchar_t kNoTitle[1] = {};
const wchar_t* g_title_for_game = nullptr;  // what the game's HUD is given: the text, or kNoTitle

bool song_pick_dropped();

void __cdecl song_title_set(const wchar_t* text) {
    if (song_pick_dropped()) {
        log_line("music: the song picked was not taken (the one that just ended, or not found): its title not shown");
        g_title_for_game = kNoTitle;
        return;
    }
    char utf8[512] = {};
    if (text) WideCharToMultiByte(CP_UTF8, 0, text, -1, utf8, sizeof(utf8) - 1, nullptr, nullptr);
    hud_song_title(utf8);
    g_title_for_game = hud_enabled() ? kNoTitle : text;
}

__declspec(naked) void song_title_hook() {
    __asm {
        pushad
        push dword ptr [esp + 36]  // the text, above the 32 bytes of pushad and the 0x18
        call song_title_set
        add esp, 4
        popad
        push eax
        mov eax, dword ptr [g_title_for_game]
        mov dword ptr [esp + 8], eax  // the text's place, past the pushed eax
        pop eax
        push 0x0001BEE1  // as the call did: its return address, then the function
        push 0x000B4B10
        ret
    }
}

// The garage's menus on a screen wider than 4:3 and up to 16:9, narrowed in the game's SWF player (flash_narrow.h).
// A movie is drawn by 0x64A20: it builds an identity state for the root and calls the root's Render (0x659D0,
// thiscall, the parent's state on the stack, ret 4). Render writes an instance's world matrix (0x65ABC: esi the
// instance, nothing drawn yet) and then draws its character, a leaf (0x65B98: "mov ecx,[esi+4]; mov edx,[ecx];
// push eax; push ebp; call [edx+4]"), or its children. The garage's movies are drawn twice: once to measure, the
// leaves' draws skipped, then for real, each group's world narrowed. The same bytes in the European and USA executables.
// Wider than 16:9 the renderer lays the garage as on a 16:9 screen in the middle (renderer_game.cpp).
struct FlashWorld {
    float m[6];
};
struct FlashFrame {
    FlashExtents counted;
    std::map<const uint8_t*, FlashWorld> wide;
    std::map<const uint8_t*, bool> unseen;
    FlashAnchors anchors;
    float factor = 1;
    bool measuring = false, narrowing = false;
};
FlashFrame g_flash;

// Measuring: the leaf's extent, its draw skipped. Drawing: a wide piece as laid, an unseen one skipped.
bool __stdcall flash_leaf_drawn(uint8_t* instance) {
    float* w = reinterpret_cast<float*>(instance + kFlashWorld);
    if (!g_flash.measuring) {
        if (!g_flash.narrowing) return false;
        if (const auto wide = g_flash.wide.find(instance); wide != g_flash.wide.end()) {
            std::memcpy(w, wide->second.m, sizeof(wide->second.m));
        }
        return g_flash.unseen.count(instance) != 0;
    }
    const uint8_t* character = flash_at<const uint8_t*>(instance, kFlashCharacter);
    FlashExtent e;
    if (character && character[4] == kFlashShape) {
        e = flash_shape_extent(character, w);
    } else if (character && character[4] == kFlashEditText) {
        const float point = flash_text_point(character, w);
        e.take(point, point);
    } else {
        e.take(w[4], w[4]);  // a static text or a button: where it is placed
    }
    if (!e.any()) return true;
    switch (flash_piece(e)) {
    case FlashPiece::unseen:
        g_flash.unseen[instance] = true;
        break;
    case FlashPiece::wide:
        std::memcpy(g_flash.wide[instance].m, w, sizeof(FlashWorld::m));
        break;
    case FlashPiece::counted:
        g_flash.counted[instance] = e;
        break;
    }
    return true;
}
__declspec(naked) void flash_leaf_hook() {
    __asm {
        pushad
        push esi
        call flash_leaf_drawn
        test al, al
        popad
        jnz skip
        mov ecx, dword ptr [esi + 4]  // the 5 bytes the jump covers
        mov edx, dword ptr [ecx]
        push 0x00065B9D
        ret
    skip:
        push 0x00065BA2  // past "push eax; push ebp; call [edx+4]"
        ret
    }
}

// Drawing: a group's world narrowed, before its children take it.
void __stdcall flash_instance_placed(uint8_t* instance) {
    if (!g_flash.narrowing) return;
    const auto found = g_flash.anchors.find(instance);
    if (found != g_flash.anchors.end()) {
        flash_narrow_world(reinterpret_cast<float*>(instance + kFlashWorld), g_flash.factor, found->second);
    }
}
__declspec(naked) void flash_instance_hook() {
    __asm {
        pushad
        push esi
        call flash_instance_placed
        popad
        lea eax, [edi + 38h]  // the 7 bytes the jump covers
        push eax
        lea ecx, [esi + 38h]
        push 0x00065AC3
        ret
    }
}

// The garage's two movies: one holds the clip "garage" (its menus), the other "bot2" (its frame, prompts and help).
bool flash_is_garage(const uint8_t* root) {
    for (const uint8_t* c = flash_at<const uint8_t*>(root, kFlashChild); c; c = flash_at<const uint8_t*>(c, kFlashNext)) {
        const char* name = flash_at<const char*>(c, 0x7C);
        if (name && (!std::strcmp(name, "garage") || !std::strcmp(name, "bot2"))) return true;
    }
    return false;
}
__declspec(naked) void __stdcall flash_render(const uint8_t* /*root*/, const void* /*state*/) {
    __asm {
        mov ecx, dword ptr [esp + 4]
        push dword ptr [esp + 8]
        mov eax, 0x000659D0
        call eax
        ret 8
    }
}
void __stdcall flash_movie_drawn(const void* state, const uint8_t* root) {
    g_flash.narrowing = false;
    // The game's 4:3 stage over the picture: narrowed by 4:3 over the picture's shape (16:9: 0.75).
    const float aspect = renderer_aspect();
    if (!hud_aspect_on() || aspect < 1.34f || aspect > 16.0f / 9.0f + 0.01f) return;
    if (!root || !input_in_garage() || !flash_is_garage(root)) return;
    g_flash.counted.clear(), g_flash.wide.clear(), g_flash.unseen.clear();
    g_flash.measuring = true;
    flash_render(root, state);
    g_flash.measuring = false;
    g_flash.anchors = flash_groups(root, g_flash.counted);
    g_flash.factor = 4.0f / 3.0f / aspect;
    g_flash.narrowing = true;
}
__declspec(naked) void flash_movie_hook() {
    __asm {
        pushad
        push dword ptr [esp + 84h]  // the root: [esp+64h] here, read as [esp+68h] after the push below
        lea eax, [esp + 28h]        // the root's state: [esp+4] here
        push eax
        call flash_movie_drawn
        popad
        lea ecx, [esp + 4]  // the 5 bytes the jump covers
        push ecx
        push 0x00064A86
        ret
    }
}

// A song picked at random (issue 43: songs that change by themselves). The game's music update (0x1D190) jumps to
// 0x1CA60 when its player's stream reads as not playing: the end of a song, an event's start, or a stream cut short.
// The D-pad goes through 0x1CB10 instead. Logged: who jumped there, how long since the last pick, and the player's two
// slots as the update read them (+0x0C state, +0x1C, the stream's state at +0x0C and its "playing" method, vtable
// +0x48), to tell a status gap right after a start from a song cut short. The same bytes in the European and the USA
// executables.
template <typename T>
bool read_game(uint32_t address, T& value) {
    if (address < 0x10000) return false;  // contiguous memory lies above 0x80000000
    __try {
        value = *reinterpret_cast<const T*>(address);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// The pick of a song at random (0x1CA60) asks for it (0x60350), then shows its title (0x1BDF0). The ask is dropped
// when the song is the one that just ended (the slot's +0x18) or is not found, and the next frame picks again: two
// titles came one over the other (issue 43). The slot's song and request before the pick, to tell at the title.
uint32_t g_pick_slot = 0, g_pick_song = 0, g_pick_request = 0;
uint64_t g_pick_at = 0;  // the title follows the pick in the same call; 0 once read

void __cdecl song_picked(uint32_t music, uint32_t caller) {
    static uint64_t last = 0;
    const uint64_t now = GetTickCount64();
    {
        uint32_t player = 0;
        g_pick_slot = g_pick_song = g_pick_request = 0;
        if (read_game(0x005364B4, player) && player && read_game(player + 8, g_pick_slot) && g_pick_slot) {
            read_game(g_pick_slot + 0x18, g_pick_song);
            read_game(g_pick_slot + 0x1C, g_pick_request);
        }
        g_pick_at = now;
    }
    char line[512];
    int used = std::snprintf(line, sizeof(line), "music: song picked at random, from %08X, %llu ms after the last",
                             caller, last ? static_cast<unsigned long long>(now - last) : 0ull);
    last = now;
    uint32_t player = 0, guard = 0;
    read_game(0x005364B4, player);
    read_game(music + 0xC, guard);
    float guard_s = 0;
    std::memcpy(&guard_s, &guard, 4);
    used += std::snprintf(line + used, sizeof(line) - used, "; guard %.2f s", guard_s);
    for (uint32_t i = 0; i < 2; ++i) {
        uint32_t slot = 0, kind = 0, state = 0, id = 0, preparing = 0, stream = 0, stream_state = 0, vtable = 0,
                 playing = 0;
        if (!read_game(player + 8 + 4 * i, slot) || !slot) {
            used += std::snprintf(line + used, sizeof(line) - used, "; slot %u: none", i);
            continue;
        }
        read_game(slot + 8, kind);
        read_game(slot + 0xC, state);
        read_game(slot + 0x10, id);
        read_game(slot + 0x1C, preparing);
        if (read_game(slot + 0x14, stream) && stream) {
            read_game(stream + 0xC, stream_state);
            if (read_game(stream, vtable)) read_game(vtable + 0x48, playing);
        }
        used += std::snprintf(line + used, sizeof(line) - used,
                              "; slot %u: kind %u state %u id %u +1C %u, stream %08X state %u playing() at %08X", i,
                              kind, state, id, preparing, stream, stream_state, playing);
    }
    log_line("%s", line);
}

// At the title after a pick: whether its ask was dropped (the slot's song and request as before it).
bool song_pick_dropped() {
    const bool due = g_pick_at && GetTickCount64() - g_pick_at < 100;
    g_pick_at = 0;
    if (!due) return false;
    uint32_t song = 0, request = 0;
    if (!g_pick_slot || !read_game(g_pick_slot + 0x18, song) || !read_game(g_pick_slot + 0x1C, request)) return false;
    return song == g_pick_song && request == g_pick_request;
}

__declspec(naked) void song_pick_hook() {
    __asm {
        pushad
        push dword ptr [esp + 32]  // who jumped here: the return address left by the update's caller
        push ecx                   // the music object
        call song_picked
        add esp, 8
        popad
        sub esp, 40h               // the 6 bytes the jump covers
        push esi
        mov esi, ecx
        push 0x0001CA66
        ret
    }
}

// A music slot's stream started (0x21A430, vtable +0x08; the slot update 0x60970 calls it when it swaps in the next
// song). It returns without starting when its volume (own +0x24 times its group's +0x0C) is under 0.005, when it has
// no sound (+0x04 and +0x1C both 0), when its sound answers neither 0 nor 1 (vtable +0x10), or when no voice is free
// (+0x14 0 and the pool empty). Logged, to tell these apart when a song just picked does not start (issue 43).
void __cdecl music_stream_started(uint32_t stream) {
    uint32_t player = 0, music_stream = 0;
    read_game(0x005364B4, player);
    bool music = false;
    for (uint32_t i = 0; i < 2 && !music; ++i) {
        uint32_t slot = 0;
        music = read_game(player + 8 + 4 * i, slot) && slot && read_game(slot + 0x14, music_stream) &&
                music_stream == stream;
    }
    if (!music) return;
    float own = 0, group_volume = 0;
    uint32_t group = 0, sound = 0, wave = 0, voice = 0, state = 0, pool = 0;
    read_game(stream + 0x24, own);
    if (read_game(stream + 8, group) && group) read_game(group + 0xC, group_volume);
    read_game(stream + 4, sound);
    read_game(stream + 0x1C, wave);
    read_game(stream + 0x14, voice);
    read_game(stream + 0xC, state);
    read_game(0x004B2E20, pool);
    log_line("music: stream %08X started: volume %.3f x group %08X %.3f, sound %08X, +1C %08X, voice %08X, state %u, "
             "free voices %s",
             stream, own, group, group_volume, sound, wave, voice, state, pool == 0x004B2E18 ? "none" : "some");
}

__declspec(naked) void music_stream_start_hook() {
    __asm {
        pushad
        push ecx
        call music_stream_started
        add esp, 4
        popad
        sub esp, 10h  // the 6 bytes the jump covers
        push esi
        mov esi, ecx
        push 0x0021A436
        ret
    }
}

const JumpPatch kJumpPatches[] = {
    {"WMA decoder reading nothing, packet ended", 0x00425A22, {0x3B, 0xC7, 0x73, 0x04, 0x83, 0x4E, 0x40, 0x01},
     reinterpret_cast<const void*>(&wma_turn_check)},
    {"Song picked at random, logged", 0x0001CA60, {0x83, 0xEC, 0x40, 0x56, 0x8B, 0xF1},
     reinterpret_cast<const void*>(&song_pick_hook)},
    {"music stream started, logged", 0x0021A430, {0x83, 0xEC, 0x10, 0x56, 0x8B, 0xF1},
     reinterpret_cast<const void*>(&music_stream_start_hook)},
    {"garage menus, the movie drawn", 0x00064A81, {0x8D, 0x4C, 0x24, 0x04, 0x51},
     reinterpret_cast<const void*>(&flash_movie_hook)},
    {"garage menus, an object placed", 0x00065ABC, {0x8D, 0x47, 0x38, 0x50, 0x8D, 0x4E, 0x38},
     reinterpret_cast<const void*>(&flash_instance_hook)},
    {"garage menus, a piece drawn", 0x00065B98, {0x8B, 0x4E, 0x04, 0x8B, 0x11}, reinterpret_cast<const void*>(&flash_leaf_hook)},
    {"Song title drawn by mc3port",0x0001BEDC, {0xE8, 0x2F, 0x8C, 0x09, 0x00},
     reinterpret_cast<const void*>(&song_title_hook)},
    {"D3D fence wait, near: sleeps", 0x004166CD, {0x8B, 0x56, 0x30, 0x8B, 0x76, 0x2C},
     reinterpret_cast<const void*>(&d3d_near_fence_wait)},
    {"D3D fence wait, the event", 0x004166EE, {0x81, 0xC6, 0xCC, 0x1D, 0x00, 0x00},
     reinterpret_cast<const void*>(&d3d_fence_event_wait)},
    {"WMA overlap-add, first loop", 0x0042CDC1, {0x0F, 0x6E, 0x45, 0xE4, 0x0F, 0x6E, 0x4D, 0xDC, 0x8B, 0x45, 0xD0},
     reinterpret_cast<const void*>(&wma_overlap_first)},
    {"WMA overlap-add, second loop", 0x0042D121, {0x0F, 0x6E, 0x45, 0xE4, 0x0F, 0x6E, 0x4D, 0xDC, 0x8B, 0x45, 0xC0},
     reinterpret_cast<const void*>(&wma_overlap_second)},
    {"game rdtsc", 0x001A1BF0, {0x0F, 0x31, 0xC3, 0xCC, 0xCC}, reinterpret_cast<const void*>(&rdtsc_function)},
    {"game rdtsc (low half)", 0x0020E140, {0x52, 0x0F, 0x31, 0x5A, 0xC3},
     reinterpret_cast<const void*>(&rdtsc_low_function)},
    {"XAPI QueryPerformanceCounter", 0x0032633B, {0x8B, 0x4C, 0x24, 0x04, 0x0F},
     reinterpret_cast<const void*>(&query_performance_counter)},
    {"D3D rdtsc", 0x0041B040, {0x0F, 0x31, 0xC3, 0xCC, 0xCC}, reinterpret_cast<const void*>(&rdtsc_function)},
    {"time manager fixed step", 0x0020BB00, {0x8B, 0x44, 0x24, 0x08, 0x85}, reinterpret_cast<const void*>(&set_fixed_step)},
    {"time manager round-up", 0x0020B737, {0xF3, 0x0F, 0x10, 0x0D, 0xF0},
     reinterpret_cast<const void*>(&quantize_frame_step)},
    {"race state, the step at a start", 0x001C3B70, {0x56, 0x57, 0x8B, 0x7C, 0x24, 0x0C},
     reinterpret_cast<const void*>(&race_state_set)},
    {"time manager fixed step in replays", 0x0020B942, {0xF3, 0x0F, 0x10, 0x05, 0x58, 0x2D, 0x4B, 0x00},
     reinterpret_cast<const void*>(&replay_fixed_step)},
    {"infinite nitrous", 0x00128CA0, {0xA0, 0x90, 0xA1, 0x50, 0x00}, reinterpret_cast<const void*>(&nitro_usable)},
    {"special ability chosen", 0x00289EB0, {0xA0, 0xF0, 0xF2, 0x53, 0x00}, reinterpret_cast<const void*>(&ability_unlocked)},
    {"nitrous bottles, for the HUD", 0x000D4486, {0x8B, 0x8F, 0x80, 0x01, 0x00, 0x00},
     reinterpret_cast<const void*>(&nitro_gauge_hook)},
    {"speedometer, for the HUD", 0x000DA514, {0x8B, 0x83, 0x40, 0x04, 0x00, 0x00},
     reinterpret_cast<const void*>(&speedometer_hook)},
    {"rev counter, for the HUD", 0x000D3C34, {0x8B, 0x8B, 0x3C, 0x04, 0x00, 0x00},
     reinterpret_cast<const void*>(&rev_counter_hook)},
    {"playlist thread, the next song's start", 0x00410B8A, {0xE8, 0x24, 0xE2, 0xFF, 0xFF},
     reinterpret_cast<const void*>(&start_playlist_song_hook)},
    {"XACT CreateSoundSource", 0x0040750E, {0x56, 0x57, 0xE8, 0x6B, 0xE5, 0xFF, 0xFF},
     reinterpret_cast<const void*>(&create_sound_source)},
    {"XACT RegisterWaveBank", 0x00407590, {0x56, 0x57, 0xE8, 0xE9, 0xE4, 0xFF, 0xFF},
     reinterpret_cast<const void*>(&register_wave_bank)},
    {"XACT RegisterStreamedWaveBank", 0x004075D3, {0x56, 0x57, 0xE8, 0xA6, 0xE4, 0xFF, 0xFF},
     reinterpret_cast<const void*>(&register_streamed_wave_bank)},
    {"XACT UnRegisterWaveBank", 0x00407612, {0x56, 0x57, 0xE8, 0x67, 0xE4, 0xFF, 0xFF},
     reinterpret_cast<const void*>(&unregister_wave_bank)},
    {"tyre smoke, by Xbox frames", 0x0007A160, {0x8B, 0x0D, 0xE0, 0x18, 0x50, 0x00, 0x8B, 0x11, 0x6A, 0x01, 0xFF, 0x52, 0x10},
     reinterpret_cast<const void*>(&tyre_smoke_emit)},
    {"particle fade, whole sixtieths", 0x0021E392, {0xF3, 0x0F, 0x59, 0x05, 0xF0, 0x8D, 0x44, 0x00},
     reinterpret_cast<const void*>(&particle_scale)},
    {"particle size, by the step", 0x0021E5E8, {0xF3, 0x0F, 0x10, 0x48, 0x20, 0x8D, 0x4C, 0x13, 0x04, 0xF3, 0x0F, 0x59, 0xC8},
     reinterpret_cast<const void*>(&particle_growth)},
    {"particle pictures, by Xbox frames", 0x0021E6A5, {0x8B, 0x45, 0x10, 0x8D, 0x3C, 0x03, 0x0F, 0xBE, 0x07},
     reinterpret_cast<const void*>(&particle_picture)},
    {"camera shake, random by Xbox frames", 0x002C4DB0, {0x83, 0xEC, 0x0C, 0xF3, 0x0F, 0x10, 0x05, 0x70, 0x2D, 0x4B, 0x00},
     reinterpret_cast<const void*>(&camera_shake_wave_hook)},
    {"camera shake, what stays of it", 0x002C5C62, {0x52, 0x51, 0x8B, 0x4E, 0x14, 0xE8, 0xE4, 0xF2, 0xFF, 0xFF},
     reinterpret_cast<const void*>(&camera_shake_hook)},
    {"cameras' update", 0x002C5B30, {0x56, 0x8B, 0xF1, 0x8B, 0x46, 0x5C}, reinterpret_cast<const void*>(&cameras_update_hook)},
    {"city flights in the menus, by time", 0x0015A799, {0xF3, 0x0F, 0x58, 0x0D, 0xA0, 0x8C, 0x44, 0x00},
     reinterpret_cast<const void*>(&city_flight_step)},
    {"hill camera, by the frame's time", 0x003555A8, {0x85, 0xC0, 0xF3, 0x0F, 0x11, 0x4C, 0x24, 0x04},
     reinterpret_cast<const void*>(&hill_camera_share)},
    {"camera at speed, by the frame's time", 0x002CF7AE, {0xF3, 0x0F, 0x10, 0x8E, 0x68, 0x02, 0x00, 0x00},
     reinterpret_cast<const void*>(&speed_camera_share)},
    {"pedestrians, by Xbox frames", 0x0001ED9F, {0x8B, 0x15, 0x48, 0x2D, 0x4B, 0x00, 0x52, 0xE8, 0xF5, 0x36, 0x20, 0x00},
     reinterpret_cast<const void*>(&pedestrians_update)},
    {"particle countdown, by Xbox frames", 0x0021E721, {0x8B, 0x45, 0x3C, 0x85, 0xC0, 0x7E, 0x04, 0x48, 0x89, 0x45, 0x3C},
     reinterpret_cast<const void*>(&particle_countdown)},
    {"D3D kick-off", 0x004163E7, {0x8B, 0x88, 0x10, 0x04, 0x10}, reinterpret_cast<const void*>(&kick_off_without_trap)},
    {"D3D read of GET", 0x00416260, {0x8B, 0x81, 0x20, 0x1C, 0x00}, reinterpret_cast<const void*>(&read_get_without_trap)},
};

struct Patch {
    const char* name;
    uint32_t address;
    std::vector<uint8_t> original;  // checked before patching
    std::vector<uint8_t> replacement;
};

// XAPI input functions (XPP library, XDK 5849), found from the game's call sequence at 0x84B40:
//   XInitDevices(0, 0); while (XGetDeviceEnumerationStatus() == BUSY); XGetDevices(XDEVICE_TYPE_GAMEPAD); ...
// XInitDevices would start the USB host controller driver; instead nothing is enumerated here, and the controllers
// come from the host through the redirected XGetDevices/XInputOpen/XInputGetState (input_hle.cpp).
const Patch kPatches[] = {
    {"XInitDevices", 0x0043F0E7, {0x55, 0x8D, 0x6C, 0x24, 0x90}, {0xC2, 0x08, 0x00}},       // ret 8
    {"XGetDeviceEnumerationStatus", 0x004411A2, {0x56, 0x33, 0xF6}, {0x33, 0xC0, 0xC3}},   // return IDLE (0)
    // XACT, having read a stream's last data, asks (0x40603C) whether a read is still on its way: on the Xbox it is. Here
    // reads finish at once, so a sound that fits in one read (the pedestrians' voices) had its data dropped unplayed
    // and the stream closed. Streams without a decoder ([esi+4Ch] == 0) skip the question; the WMA music keeps the
    // original outcome (no read in flight: clear bit 3), else its decoder overran its buffer at a song change.
    // D3D's wait for a fence (0x4165A0) compares "handed to the GPU minus fence" with "handed minus done" unsigned, the
    // first read once. When another thread hands more work and the GPU passes the first reading meanwhile, "done" is
    // past "handed", the difference wraps and the last loop spins forever: on the Xbox the window is microseconds,
    // with fast frames here it froze the game at "Checking saved games". Signed: jge and jl instead of jae and jb.
    {"D3D fence wait, first check", 0x004165BC, {0x3B, 0xCA, 0x0F, 0x83, 0x1F, 0x01, 0x00, 0x00}, {0x3B, 0xCA, 0x0F, 0x8D}},
    {"D3D fence wait, loop", 0x004166DD, {0x3B, 0xC7, 0x72, 0xF6}, {0x3B, 0xC7, 0x7C}},
    // D3D's vertical blank work (0x41B170) retires a queued flip only when its count of blanks equals the flip's
    // target (cmp count, target; jne). The count moves on the game's own poll of the interrupt registers as well as on
    // the interrupt, two threads here where the Xbox had one, so a blank can be counted twice and skip the target: the
    // flip then waits for the count to come round. Retire at or past the target (jl: not yet while count < target).
    {"D3D flip retirement at or past the target", 0x0041B1B4, {0x75, 0x7F, 0xC7, 0x01, 0x00, 0x00}, {0x7C, 0x7F}},
    // A stream the game reads while driving (0x130D80, its blocks decoded at 0x132330) is filled by its own thread a
    // block ahead (0x130C60, which looks again every millisecond). When the reader catches up it sleeps 100 ms before
    // looking again: a 100 ms hitch on screen (two of them, 200), seen in the hitch log of a city drive with the game's
    // thread in that sleep and the filling thread idle. It looks again after 1 ms. The same bytes in the European and
    // the USA executables.
    {"stream reader's wait for its next block, 1 ms", 0x00130DFD, {0x6A, 0x64, 0xE8, 0xDC, 0x0D, 0x07, 0x00}, {0x6A, 0x01}},
    // The rewards screen hands each reward movie its layout (targetMenuHeight from the movie's FlashHeight, offsets)
    // for a count of 5 frames after loading it, then stops. An item reward's movie sets FlashHeight from the length of
    // its text only from its fourth frame: 5 frames at 30 fps covered that, at the port's 60 fps the count ran out
    // first and the frame kept the movie's starting 70, ending under the picture with the text and OK bare. 10
    // frames, the same sixth of a second as at 30 fps.
    {"rewards screen layout count, after loading a reward", 0x0018937E, {0xC7, 0x87, 0x20, 0x02, 0x00, 0x00, 0x05},
     {0xC7, 0x87, 0x20, 0x02, 0x00, 0x00, 0x0A}},
    {"rewards screen layout count, on showing", 0x001891C8, {0xC7, 0x86, 0x20, 0x02, 0x00, 0x00, 0x05},
     {0xC7, 0x86, 0x20, 0x02, 0x00, 0x00, 0x0A}},
    {"rewards screen layout count, on creation", 0x00189919, {0xC7, 0x86, 0x20, 0x02, 0x00, 0x00, 0x05},
     {0xC7, 0x86, 0x20, 0x02, 0x00, 0x00, 0x0A}},
    {"XACT reads in flight", 0x0040B5B0,
     {0xFF, 0x76, 0x40, 0x8B, 0x0D, 0xA8, 0x0F, 0x41, 0x00, 0xE8, 0x7E, 0xAA, 0xFF, 0xFF, 0x85, 0xC0, 0x75, 0x03, 0x80, 0x26, 0xF7},
     {0x83, 0x7E, 0x4C, 0x00, 0x74, 0x0F, 0x80, 0x26, 0xF7, 0xEB, 0x0A}},  // cmp; je 40B5C5; and; jmp 40B5C5
};

}  // namespace

// From DirectSoundDoWork, on the game's thread and inside XACT's lock (0x4073D9). MC3_TRACE_XACT=1 (diagnostic): XACT's
// counts every 10 s as well.
void watch_xact_voices() {
    static uint64_t report_at = 0;
    const uint8_t* engine = *reinterpret_cast<const uint8_t* const*>(0x410FA8);
    if (engine && voices_running_out(*reinterpret_cast<const uint32_t*>(engine + 0x80), GetTickCount64(), report_at)) {
        log_xact_state("few voices left");
    }
    static const bool enabled = GetEnvironmentVariableA("MC3_TRACE_XACT", nullptr, 0) != 0;
    static uint64_t next = 0;
    if (!enabled || GetTickCount64() < next) return;
    next = GetTickCount64() + 10000;
    log_xact_state("now");
}

// On the GPU thread, for each new frame shown: `vblanks` since the previous one. The average over the last frames sets
// the fixed step, so that game time follows real time even when frames come late now and then.
void time_frame_shown(uint32_t vblanks) {
    // A frame of 100 ms or more (MC3_LONG_FRAME_MS=<ms> sets another limit) is a hitch the player sees: in the log, to
    // find what made it.
    static const uint32_t long_frame_ms = [] {
        char value[16] = {};
        return GetEnvironmentVariableA("MC3_LONG_FRAME_MS", value, sizeof(value)) ? std::max(1, std::atoi(value)) : 100;
    }();
    if (vblanks * 1000 >= long_frame_ms * nv2a_vblank_hz() && vblanks < nv2a_vblank_hz() * 10) {
        log_line("time: a frame took %u ms", vblanks * 1000 / nv2a_vblank_hz());
    }
    static FramePace pace;
    scale_field_of_view();  // the in-game menu changes it while playing
    if (g_race_starting) {
        pace.restart();  // the frames of the start forgotten, measured afresh after it
        return;
    }
    const float units = pace.add(static_cast<float>(vblanks) / static_cast<float>(nv2a_vblank_hz()) * step_rate(),
                                 step_rate() / 15, g_xbox_frame_rate <= 30);  // in 1/120 s at 120 fps, 1/60 s otherwise: from one to 1/15 s
    if (units == 0) return;
    // MC3_STEP_FLOOR=<seconds> raises the result (diagnostic).
    static const float floor = [] {
        char value[32] = {};
        return GetEnvironmentVariableA("MC3_STEP_FLOOR", value, sizeof(value)) ? static_cast<float>(std::atof(value)) : 0.0f;
    }();
    const float period = std::max(units / step_rate(), floor);
    if (g_race_starting) return;  // a start began while this was measured
    g_frame_period = period;
    if (*g_fixed_mode == 1) use_fixed_step(period);
}
bool g_game_loaded = false;  // the XBE is in place: its variables can be read

int32_t* career_money() {
    if (!g_game_loaded) return nullptr;
    // The career's money: what the game's codes rimbuk and kubmir change by one (0x001924F7),
    // [[0x00557F0C] + 0xC] + 0xACC.
    const auto readable = [](uint32_t address) {
        MEMORY_BASIC_INFORMATION info{};
        return address >= 0x10000 &&
               VirtualQuery(reinterpret_cast<void*>(static_cast<uintptr_t>(address)), &info, sizeof(info)) &&
               info.State == MEM_COMMIT;
    };
    const uint32_t game = *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(0x00557F0C));
    if (!readable(game + 0xC)) return nullptr;
    const uint32_t player = *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(game + 0xC));
    if (!readable(player + 0xACC)) return nullptr;
    return reinterpret_cast<int32_t*>(static_cast<uintptr_t>(player + 0xACC));
}

// The two that replay_fixed_step tests: a stream open, and read rather than recorded.
bool replay_playing() {
    return g_game_loaded && *reinterpret_cast<const volatile uint32_t*>(0x00534AC4) != 0 &&
           *reinterpret_cast<const volatile uint8_t*>(0x00534A9C) != 0;
}

// What the game's own codes set (0x1923B0); read when a car is hit (0x103621) and when a car is made (0x2BF920).
uint8_t* const g_no_damage = reinterpret_cast<uint8_t*>(0x00509F80);
int32_t* const g_ability = reinterpret_cast<int32_t*>(0x004B361C);

int cheat(Cheat which) {
    if (which == Cheat::kInfiniteNitro) return g_infinite_nitro;
    if (!g_game_loaded) return which == Cheat::kAbility ? -1 : 0;
    return which == Cheat::kNoDamage ? *g_no_damage : *g_ability;
}

void set_cheat(Cheat which, int value) {
    if (!g_game_loaded) return;
    const char* const names[] = {"infinite nitrous", "no damage", "ability"};
    log_line("cheats: %s = %d", names[static_cast<int>(which)], value);
    if (which == Cheat::kInfiniteNitro) g_infinite_nitro = value != 0;
    if (which == Cheat::kNoDamage) *g_no_damage = value != 0;
    if (which == Cheat::kAbility) *g_ability = value, g_ability_chosen = value >= 0;
}

void apply_hle_patches(const Xbe& /*xbe*/) {
    g_game_loaded = true;
    g_step_unit = 1.0f / step_rate();
    for (const Patch& patch : kPatches) {
        auto* code = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(patch.address));
        if (std::memcmp(code, patch.original.data(), patch.original.size()) != 0) {
            log_line("HLE: %s at %08X does not match this XBE, not patched", patch.name, patch.address);
            continue;
        }
        std::memcpy(code, patch.replacement.data(), patch.replacement.size());
        log_line("HLE: %s at %08X replaced", patch.name, patch.address);
    }
    const auto redirect = [](const JumpPatch& patch) {
        auto* code = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(patch.address));
        if (std::memcmp(code, patch.original.data(), patch.original.size()) != 0) {
            log_line("HLE: %s at %08X does not match this XBE, not patched", patch.name, patch.address);
            return;
        }
        code[0] = 0xE9;  // jmp rel32
        const uint32_t relative = address_of(patch.target) - (patch.address + 5);
        std::memcpy(code + 1, &relative, sizeof(relative));
        log_line("HLE: %s at %08X redirected", patch.name, patch.address);
    };
    for (const JumpPatch& patch : kJumpPatches) redirect(patch);
    if (GetEnvironmentVariableA("MC3_TRACE_UNLOCK", nullptr, 0)) {
        redirect({"unlock query (traced)", 0x00292CD0, {0x83, 0xEC, 0x14, 0x8B, 0x54, 0x24, 0x20},
                  reinterpret_cast<const void*>(&unlock_query_traced)});
        redirect({"unlock cache recount (traced)", 0x00292D70, {0x55, 0x8B, 0x6C, 0x24, 0x08},
                  reinterpret_cast<const void*>(&unlock_cache_traced)});
    }
    patch_shape_and_field_of_view();
}

}  // namespace xport::pc
