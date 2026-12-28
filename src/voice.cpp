// Plays the spoken directions: the clips are resources in the DLL (assets/*.voice, made by
// scripts/make-voices.py, which says how a file is laid out), and Windows' own wave output plays them,
// beside the game's sound and not through it.
#include "voice.hpp"
#include "x3gps.hpp"

#include <mmsystem.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <vector>

extern "C" IMAGE_DOS_HEADER __ImageBase;

namespace {

constexpr int kRate = 24000;
constexpr int kResources = 101; // Calm's number in x3gps.rc, the others after it

SRWLOCK g_lock = SRWLOCK_INIT;
struct Order {
    int voice, volume, clip, then;
} g_order{};                    // what to say next, under g_lock
std::uint32_t g_ordered = 0;    // goes up with each order, under g_lock
std::atomic<bool> g_busy{false};
HANDLE g_wake = nullptr;        // set when there is an order
std::atomic<bool> g_failed_said{false};

constexpr int kStep[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143,
    157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552,
    1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487,
    12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
constexpr int kTurnStep[8] = {-1, -1, -1, -1, 2, 4, 6, 8};

// IMA ADPCM, four bits a sample.
void decode(const std::uint8_t* from, int samples, short* out)
{
    int now = 0, index = 0;
    for (int i = 0; i < samples; ++i) {
        const int nibble = i & 1 ? from[i / 2] >> 4 : from[i / 2] & 15, step = kStep[index];
        int moved = step >> 3;
        if (nibble & 4) moved += step;
        if (nibble & 2) moved += step >> 1;
        if (nibble & 1) moved += step >> 2;
        now = std::clamp(nibble & 8 ? now - moved : now + moved, -32768, 32767);
        index = std::clamp(index + kTurnStep[nibble & 7], 0, 88);
        out[i] = static_cast<short>(now);
    }
}

void add(std::vector<short>& sound, const Order& order, int clip)
{
    const int samples = clip < 0 ? 0 : voice_clip(order.voice, clip, nullptr);
    const std::size_t at = sound.size();
    sound.resize(at + samples);
    if (samples)
        voice_clip(order.voice, clip, sound.data() + at);
}

// Plays `sound` to its end, or until another order comes. The device is opened for each, so a change
// of the default output is followed.
void play(std::vector<short>& sound, std::uint32_t number)
{
    WAVEFORMATEX format{WAVE_FORMAT_PCM, 1, kRate, kRate * 2, 2, 16, 0};
    HANDLE done = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    HWAVEOUT out = nullptr;
    MMRESULT result = done ? waveOutOpen(&out, WAVE_MAPPER, &format, reinterpret_cast<DWORD_PTR>(done), 0, CALLBACK_EVENT) : MMSYSERR_NOMEM;
    if (result == MMSYSERR_NOERROR) {
        WAVEHDR block{};
        block.lpData = reinterpret_cast<LPSTR>(sound.data());
        block.dwBufferLength = static_cast<DWORD>(sound.size() * 2);
        result = waveOutPrepareHeader(out, &block, sizeof block);
        if (result == MMSYSERR_NOERROR)
            result = waveOutWrite(out, &block, sizeof block);
        // Not for ever: a device pulled out may never say it is done.
        const std::uint64_t until = GetTickCount64() + sound.size() * 1000 / kRate + 2000;
        while (result == MMSYSERR_NOERROR && !(reinterpret_cast<volatile WAVEHDR&>(block).dwFlags & WHDR_DONE) && GetTickCount64() < until) {
            WaitForSingleObject(done, 30);
            AcquireSRWLockShared(&g_lock);
            const bool another = g_ordered != number;
            ReleaseSRWLockShared(&g_lock);
            if (another)
                break;
        }
        waveOutReset(out); // gives the block back, played or not
        waveOutUnprepareHeader(out, &block, sizeof block);
        waveOutClose(out);
    }
    if (done)
        CloseHandle(done);
    if (result != MMSYSERR_NOERROR && !g_failed_said.exchange(true))
        x3gps_log("voice: Windows would not play the directions");
}

DWORD WINAPI speaker(void*)
{
    for (;;) {
        WaitForSingleObject(g_wake, INFINITE);
        for (std::uint32_t number = 0;;) {
            AcquireSRWLockExclusive(&g_lock);
            const Order order = g_order;
            const bool fresh = g_ordered != number;
            number = g_ordered;
            if (!fresh)
                g_busy = false;
            ReleaseSRWLockExclusive(&g_lock);
            if (!fresh)
                break;
            std::vector<short> sound;
            add(sound, order, order.clip);
            add(sound, order, order.then);
            if (sound.empty())
                continue;
            for (short& s : sound)
                s = static_cast<short>(s * order.volume / 100);
            sound.resize(sound.size() + kRate / 20); // some devices swallow the last few milliseconds
            play(sound, number);
        }
    }
}

} // namespace

int voice_clip(int voice, int clip, short* out)
{
    if (voice < 1 || voice > kVoices || clip < 0 || clip >= kClipCount)
        return 0;
    const auto self = reinterpret_cast<HMODULE>(&__ImageBase);
    const HRSRC found = FindResourceW(self, MAKEINTRESOURCEW(kResources + voice - 1), MAKEINTRESOURCEW(10)); // RT_RCDATA
    const HGLOBAL held = found ? LoadResource(self, found) : nullptr;
    const auto* file = held ? static_cast<const std::uint8_t*>(LockResource(held)) : nullptr;
    const std::size_t size = file ? SizeofResource(self, found) : 0;
    std::uint32_t counts[kClipCount + 1]; // how many clips, then the samples of each
    if (size < 4 + sizeof counts || std::memcmp(file, "X3V1", 4))
        return 0;
    std::memcpy(counts, file + 4, sizeof counts);
    if (counts[0] != kClipCount)
        return 0;
    std::size_t at = 4 + sizeof counts;
    for (int i = 0; i < clip; ++i)
        at += (counts[i + 1] + 1) / 2;
    const std::uint32_t samples = counts[clip + 1];
    if (at > size || (samples + 1) / 2 > size - at)
        return 0;
    if (out)
        decode(file + at, static_cast<int>(samples), out);
    return static_cast<int>(samples);
}

void voice_say(int voice, int volume, int clip, int then)
{
    AcquireSRWLockExclusive(&g_lock);
    if (!g_wake) { // the first order starts the thread, which then stays
        g_wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        HANDLE thread = g_wake ? CreateThread(nullptr, 0, &speaker, nullptr, 0, nullptr) : nullptr;
        if (thread) {
            CloseHandle(thread);
        } else if (g_wake) {
            CloseHandle(g_wake);
            g_wake = nullptr;
        }
    }
    if (g_wake) {
        g_order = {voice, std::clamp(volume, 0, 100), clip, then};
        ++g_ordered;
        g_busy = true;
        SetEvent(g_wake);
    }
    ReleaseSRWLockExclusive(&g_lock);
}

bool voice_busy() { return g_busy; }
