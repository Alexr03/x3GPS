// The spoken directions' clips, and playing them. Which one to say is talk.inc's business.
#pragma once

#include <windows.h>

// The clips of a voice, in the order scripts/make-voices.py writes them: change both together.
enum VoiceClip : int {
    kClipChime,
    kClipStart,
    kClipWrongWay,
    kClipArrived,
    kClipCall,                      // "In two hundred yards, turn left.": by distance (0 none, 1 to 4 hundreds of yards), then act
    kClipLead = kClipCall + 5 * 5,  // the same with more to come, for the first four acts only
    kClipThen = kClipLead + 5 * 4,  // "then turn right.": by act
    kClipCount = kClipThen + 5,
};
enum VoiceAct : int { kActLeft, kActRight, kActKeepLeft, kActKeepRight, kActUTurn };

constexpr int kVoices = 3; // Calm, Dry, Vice: 1 to 3 in x3gps.ini, 0 being off

constexpr int clip_call(int hundreds, int act) { return kClipCall + hundreds * 5 + act; }
constexpr int clip_lead(int hundreds, int act) { return kClipLead + hundreds * 4 + act; }
constexpr int clip_then(int act) { return kClipThen + act; }

// Says a clip, and a second straight after it (-1: none), in voice 1 to 3 at `volume` percent. Returns
// at once: a thread of its own does it. What was being said is cut off.
void voice_say(int voice, int volume, int clip, int then = -1);
// Whether something is being said, or is about to be.
bool voice_busy();

// A clip's samples, 24 kHz mono: how many, and into `out` unless it is null. 0 when there is no such clip.
int voice_clip(int voice, int clip, short* out);
