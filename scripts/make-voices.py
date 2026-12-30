"""Makes the spoken directions' voices, assets/<name>.voice, which the DLL carries as resources.

    pip install kokoro-onnx numpy
    python scripts/make-voices.py <folder with kokoro-v1.0.onnx and voices-v1.0.bin> [folder for .wav copies [voice ...]]

The two model files are at https://github.com/thewh1teagle/kokoro-onnx/releases/tag/model-files-v1.0
(Kokoro-82M, Apache 2.0). The clips and their order are those of src/voice.hpp: change both together.

A .voice file: "X3V1", the number of clips, each clip's number of samples (all u32), then the clips
one after another, 24 kHz mono IMA ADPCM: 4 bits a sample, the low half of a byte first, each clip
beginning on a byte and with the decoder at 0, 0.
"""
import pathlib
import sys
import wave

import numpy as np

RATE = 24000
FAR = ["one hundred", "two hundred", "three hundred", "four hundred"]
ACTS = 5  # left, right, keep left, keep right, U-turn; "then ..." leads on from the first four


class Calm:
    kokoro = dict(voice="bf_emma", lang="en-gb", speed=1.0)
    acts = ["turn left", "turn right", "keep left", "keep right", "make a U-turn"]
    special = ["Route ready.", "Make a U-turn when you can.", "You have arrived."]
    then = acts

    def call(self, act, far):
        what = self.acts[act]
        return f"In {far} yards, {what}" if far else what[0].upper() + what[1:]


class Dry(Calm):
    kokoro = dict(voice="bm_george", lang="en-gb", speed=0.95)
    acts = ["left", "right", "keep left", "keep right", "U-turn"]
    then = ["straight into a left", "straight into a right", "keep left", "keep right", "a U-turn"]
    special = ["Right then. Off we go.", "That was the turning. U-turn, please.", "We're here. Mostly in one piece."]

    def call(self, act, far):
        what = self.acts[act][0].upper() + self.acts[act][1:]
        if far:
            return f"{what} in {far} yards"
        return f"{what} here" if act in (0, 1, 4) else what

    def lead(self, act, far):  # as he says it when more follows: "Keep right in one hundred, then ..."
        return self.call(act, far).replace(" yards", "")


class Vice(Calm):
    kokoro = dict(voice="am_puck", lang="en-us", speed=1.08)
    acts = ["hang a left", "hang a right", "stay left", "stay right", "flip it around"]
    then = ["swing left", "swing right", "stay left", "stay right", "flip it around"]
    special = ["Route's locked in. Let's cruise!", "Whoa, wrong way! Flip it around.", "And that's your stop. Welcome to paradise!"]

    def call(self, act, far):
        what = self.acts[act]
        return f"{far[0].upper() + far[1:]} yards, {what}" if far else what[0].upper() + what[1:]


def level(x):  # how loud the talking in it is
    frames = x[: len(x) // 480 * 480].reshape(-1, 480)
    power = (frames**2).mean(axis=1)
    return np.sqrt(power[power > power.max() * 0.01].mean())


def trim(x, before=0.02, after=0.06):
    loud = np.flatnonzero(np.abs(x) > 0.01 * np.abs(x).max())
    x = x[max(0, loud[0] - int(before * RATE)) : loud[-1] + int(after * RATE)].copy()
    n = int(0.008 * RATE)
    x[:n] *= np.linspace(0, 1, n)
    x[-n:] *= np.linspace(1, 0, n)
    return x


def at_comma(x, about):
    """Where to cut a sentence at the pause before its "then": the middle of the longest quiet stretch
    near `about` seconds in, which is how long its first part takes when said alone."""
    n = int(0.01 * RATE)
    loud = np.sqrt((x[: len(x) // n * n].reshape(-1, n) ** 2).mean(axis=1))
    lo, hi = int(about * 100) - 35, int(about * 100)  # said alone it is drawn out, and "then" has a gap of its own
    best, limit = (0, 0), 0.02 * loud.max()
    while best[0] < 4:  # 40 ms: a weaker pause has more noise in it
        begin = None
        for i in range(max(0, lo), min(hi, len(loud)) + 1):
            quiet = i < min(hi, len(loud)) and loud[i] < limit
            if quiet and begin is None:
                begin = i
            elif not quiet and begin is not None:
                best, begin = max(best, (i - begin, begin)), None
        limit *= 1.3
    return (best[1] + best[0] // 2) * n


def chime():
    t = np.arange(int(RATE * 0.55)) / RATE

    def note(f, d):
        x, n = np.zeros(len(t)), int(d * RATE)
        s = t[: len(t) - n]
        x[n:] = (np.sin(2 * np.pi * f * s) + 0.25 * np.sin(4 * np.pi * f * s)) * np.exp(-s * 9) * np.minimum(1, s * 200)
        return x

    return 0.22 * (note(659.3, 0) + note(987.8, 0.13))


STEP = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143,
        157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552,
        1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487,
        12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767]
TURN = [-1, -1, -1, -1, 2, 4, 6, 8]


def adpcm(x):
    """The clip's bytes, and what the decoder will make of them."""
    now = index = 0
    nibbles, out = [], []
    for want in np.round(np.clip(x, -1, 1) * 32767).astype(int).tolist():
        step, off = STEP[index], want - now
        nibble = 8 if off < 0 else 0
        off, moved = abs(off), step >> 3
        for bit, part in ((4, step), (2, step >> 1), (1, step >> 2)):
            if off >= part:
                nibble |= bit
                off -= part
                moved += part
        now = max(-32768, min(32767, now - moved if nibble & 8 else now + moved))
        index = max(0, min(88, index + TURN[nibble & 7]))
        nibbles.append(nibble)
        out.append(now)
    nibbles += [0] * (len(nibbles) % 2)
    return bytes(a | b << 4 for a, b in zip(nibbles[::2], nibbles[1::2])), np.array(out) / 32767


def clips(kokoro, voice):
    """(what it says, its sound) in voice.hpp's order, the chime apart."""
    def say(text):
        return kokoro.create(text, **voice.kokoro)[0]

    lead = getattr(voice, "lead", voice.call)
    out = [(text, trim(say(text))) for text in voice.special]
    for far in [None] + FAR:
        out += [(text, trim(say(text))) for text in (voice.call(act, far) + "." for act in range(ACTS))]
    # One sentence said whole and cut at its comma, so that "..., then turn left" keeps its melody.
    thens = {}
    for i, far in enumerate([None] + FAR):
        for act in range(4):
            follow = (i + act) % ACTS
            first, then = lead(act, far) + ",", f"then {voice.then[follow]}."
            whole = say(f"{first} {then}")
            cut = at_comma(whole, np.flatnonzero(np.abs(whole) > 0.01)[0] / RATE + len(trim(say(first))) / RATE)
            out.append((first, trim(whole[:cut], after=0.02)))
            thens.setdefault(follow, []).append((then, trim(whole[cut:])))
    out += [sorted(thens[act], key=lambda c: len(c[1]))[len(thens[act]) // 2] for act in range(ACTS)]
    return out


def main():
    from kokoro_onnx import Kokoro

    model = pathlib.Path(sys.argv[1])
    copies = pathlib.Path(sys.argv[2]) if len(sys.argv) > 2 else None
    kokoro = Kokoro(str(model / "kokoro-v1.0.onnx"), str(model / "voices-v1.0.bin"))
    assets = pathlib.Path(__file__).resolve().parent.parent / "assets"
    only = sys.argv[3:]  # names, to make just those
    for voice in (Calm(), Dry(), Vice()):
        if only and type(voice).__name__.lower() not in only:
            continue
        name = type(voice).__name__.lower()
        said = clips(kokoro, voice)
        # Every clip as loud as the next, and every voice as the others; none clipped.
        said = [(text, x * min(0.13 / level(x), 0.9 / np.abs(x).max())) for text, x in said]
        said.insert(0, ("(chime)", chime()))
        packed = [adpcm(x) for _, x in said]
        header = np.array([len(said)] + [len(x) for _, x in said], "<u4").tobytes()
        (assets / f"{name}.voice").write_bytes(b"X3V1" + header + b"".join(data for data, _ in packed))
        for i, ((text, x), (_, back)) in enumerate(zip(said, packed)):
            noise = 10 * np.log10((x**2).sum() / ((x - back) ** 2).sum())
            print(f"{name} {i:2} {len(x) / RATE:5.2f} s {level(x):.3f} {noise:3.0f} dB  {text}")
            if copies:
                copies.mkdir(parents=True, exist_ok=True)
                with wave.open(str(copies / f"{name}-{i:02}.wav"), "wb") as f:
                    f.setparams((1, 2, RATE, 0, "NONE", ""))
                    f.writeframes((back * 32767).astype("<i2").tobytes())


if __name__ == "__main__":
    main()
