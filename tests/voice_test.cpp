// A check of the spoken directions' clips, without the game: `ctest` in the build folder runs it.
// "voice_test play" also says a few of them aloud, as the mod does.
#include "voice.hpp"
#include "x3gps.hpp"

#include <cstdio>
#include <cstdlib>
#include <vector>

void x3gps_log(const char* line) { std::puts(line); }

int main(int count, char**)
{
    int failed = 0;
    for (int voice = 1; voice <= kVoices; ++voice)
        for (int clip = 0; clip < kClipCount; ++clip) {
            const int samples = voice_clip(voice, clip, nullptr);
            std::vector<short> sound(samples > 0 ? samples : 0);
            int loudest = 0;
            if (samples)
                voice_clip(voice, clip, sound.data());
            for (short s : sound)
                loudest = std::abs(s) > loudest ? std::abs(s) : loudest;
            const int end = samples ? std::abs(sound.back()) : 0; // a decoder that lost its way does not come back to silence
            if (samples < 24000 / 4 || samples > 24000 * 4 || loudest < 5000 || loudest > 32000 || end > 600) {
                std::printf("FAILED: voice %d, clip %d: %d samples, loudest %d, last %d\n", voice, clip, samples, loudest, end);
                ++failed;
            }
        }
    if (voice_clip(0, 1, nullptr) || voice_clip(kVoices + 1, 1, nullptr) || voice_clip(1, kClipCount, nullptr) || voice_clip(1, -1, nullptr)) {
        std::puts("FAILED: a clip that does not exist has a sound");
        ++failed;
    }
    if (count > 1)
        for (int voice = 1; voice <= kVoices; ++voice) {
            const ULONGLONG began = GetTickCount64();
            voice_say(voice, 80, clip_lead(1, kActKeepRight), clip_then(kActLeft));
            while (voice_busy())
                Sleep(20);
            std::printf("voice %d: spoke for %llu ms\n", voice, GetTickCount64() - began);
        }
    std::puts(failed ? "voice: failed" : "voice: ok");
    return failed != 0;
}
