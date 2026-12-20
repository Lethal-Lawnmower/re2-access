#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Makes plain sounds of the mod's own, for builds without the sounds it is tested with:   make_sounds.py [FOLDER]
They go to build/sounds; install_linux.py takes them for every sound that is not in third_party. Any .wav of the same name can replace one."""
import math
import pathlib
import random
import struct
import sys
import wave

RATE = 44100


def tone(hz, seconds, fade, strength=0.6, to=None, rich=0.3):
    """A struck tone that dies away; `to`: the pitch it glides to."""
    out, phase = [], 0.0
    for i in range(int(seconds * RATE)):
        t = i / RATE
        phase += 2 * math.pi * (hz + ((to or hz) - hz) * t / seconds) / RATE
        shape = min(1, t / 0.002, (seconds - t) / 0.005) * math.exp(-t / fade)
        out.append(strength * shape * (math.sin(phase) + rich * math.sin(2 * phase) + rich / 2 * math.sin(3 * phase)) / (1 + 1.5 * rich))
    return out


def rattle(seconds, strength, seed=1):
    noise, low = random.Random(seed), 0.0
    out = []
    for i in range(int(seconds * RATE)):
        low += 0.15 * (noise.uniform(-1, 1) - low)
        out.append(strength * low * math.sin(math.pi * i / (seconds * RATE)) * (0.5 + 0.5 * math.sin(2 * math.pi * 28 * i / RATE)))
    return out


def rest(seconds): return [0.0] * int(seconds * RATE)


SOUNDS = {
    "way": tone(880, 0.08, 0.03),                                                                # beacon: short, it comes often
    "arrived": tone(523, 0.16, 0.08) + tone(659, 0.16, 0.08) + tone(784, 0.35, 0.12),
    "item": tone(1319, 0.10, 0.05, 0.4) + tone(1760, 0.25, 0.08, 0.4),
    "key-object": tone(330, 0.12, 0.05, 0.6, rich=0.6) + rest(0.04) + tone(330, 0.20, 0.06, 0.5, rich=0.6),  # doors and things to use
    "ladder": [s for hz in (392, 440, 494, 523, 587) for s in tone(hz, 0.24, 0.07, 0.5, rich=0.6)],
    "enemy": tone(196, 0.09, 0.05, 0.8, rich=0.9),                                               # while aiming
    "enemy_digimon": [a + b for a, b in zip(tone(110, 0.45, 0.25, 0.6, 82, 0.9), rattle(0.45, 1.5))],      # nearby
}

if __name__ == "__main__":
    folder = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else pathlib.Path(__file__).resolve().parent.parent / "build/sounds"
    folder.mkdir(parents=True, exist_ok=True)
    for name, samples in SOUNDS.items():
        with wave.open(str(folder / f"{name}.wav"), "wb") as file:
            file.setnchannels(1), file.setsampwidth(2), file.setframerate(RATE)
            file.writeframes(b"".join(struct.pack("<h", round(max(-1, min(1, s)) * 32000)) for s in samples))
    print(f"{len(SOUNDS)} sounds in {folder}")
