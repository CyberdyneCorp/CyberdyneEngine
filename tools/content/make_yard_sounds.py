#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Synthesise the sounds of samples/17-authored-world/playable: a step, a struck plate, a gate and wind.

    python3 tools/content/make_yard_sounds.py samples/17-authored-world/playable/game/audio/clips

Each is 16-bit mono at 48 kHz, the form a `.cycue` plays, made from a fixed seed with nothing but the
standard library, so two runs write the same bytes. PROVENANCE.md beside the cues has their digests.
"""

from __future__ import annotations

import hashlib
import math
import random
import struct
import sys
from pathlib import Path

RATE = 48000


def smoothed(samples: list[float], cutoff: float, rounds: int = 1) -> list[float]:
    """A one-pole low-pass at `cutoff` hertz. With two rounds it goes twice about the samples and
    keeps the second, so that a loop's end runs into its start."""
    keep = math.exp(-2.0 * math.pi * cutoff / RATE)
    held = 0.0
    out = samples
    for _ in range(rounds):
        out = []
        for sample in samples:
            held = sample + (held - sample) * keep
            out.append(held)
    return out


def noise(seed: int, count: int) -> list[float]:
    source = random.Random(seed)
    return [source.uniform(-1.0, 1.0) for _ in range(count)]


def step() -> list[float]:
    """A boot on dry dirt: a dull thud, then the grit it moves."""
    count = int(0.16 * RATE)
    thud = smoothed(noise(11, count), 180.0)
    grit = smoothed(noise(12, count), 2600.0)
    out = []
    for at in range(count):
        age = at / RATE
        out.append(6.0 * thud[at] * math.exp(-age * 38.0)
                   + 0.35 * grit[at] * math.exp(-abs(age - 0.045) * 60.0))
    return out


def button() -> list[float]:
    """A crate against a steel plate: four partials that do not agree, each dying at its own rate."""
    partials = ((190.0, 1.0, 9.0), (417.0, 0.6, 13.0), (731.0, 0.4, 19.0), (1290.0, 0.25, 30.0))
    count = int(0.6 * RATE)
    hit = noise(21, count)
    return [sum(level * math.sin(2.0 * math.pi * hertz * at / RATE) * math.exp(-decay * at / RATE)
                for hertz, level, decay in partials) + 0.5 * hit[at] * math.exp(-at / RATE * 220.0)
            for at in range(count)]


def gate() -> list[float]:
    """Half a second of a chain hoist, a loop: a rumble, and eight links over a wheel."""
    count = RATE // 2
    rumble = smoothed(noise(31, count), 220.0, rounds=2)
    out = []
    for at in range(count):
        since = (at % (count // 8)) / RATE
        link = math.sin(2.0 * math.pi * 1480.0 * since) * math.exp(-since * 170.0)
        hum = math.sin(2.0 * math.pi * 72.0 * at / RATE)
        out.append(3.0 * rumble[at] + 0.45 * link + 0.35 * hum)
    return out


def wind() -> list[float]:
    """Four seconds of wind, a loop: soft noise under two gusts that come round with it."""
    count = 4 * RATE
    low = smoothed(noise(41, count), 260.0, rounds=2)
    high = smoothed(noise(42, count), 900.0, rounds=2)
    out = []
    for at in range(count):
        turn = 2.0 * math.pi * at / count
        gust = 0.6 + 0.25 * math.sin(turn) + 0.15 * math.sin(3.0 * turn + 1.1)
        out.append(gust * (2.0 * low[at] + 0.5 * high[at] * gust))
    return out


#: The sound, how loud its loudest sample is, and whether it loops.
SOUNDS = {"step": (step, 0.5, False), "button": (button, 0.7, False),
          "gate": (gate, 0.5, True), "wind": (wind, 0.4, True)}


def pcm(samples: list[float], peak: float, loops: bool) -> bytes:
    scale = peak * 32767.0 / max(abs(sample) for sample in samples)
    # What does not loop ends at rest, over its last five milliseconds.
    tail = 0 if loops else RATE // 200
    count = len(samples)
    return b"".join(
        struct.pack("<h", round(sample * scale * (min(1.0, (count - 1 - at) / tail) if tail else 1.0)))
        for at, sample in enumerate(samples))


def wave(data: bytes) -> bytes:
    fmt = struct.pack("<HHIIHH", 1, 1, RATE, RATE * 2, 2, 16)
    return (b"RIFF" + struct.pack("<I", 36 + len(data)) + b"WAVEfmt " + struct.pack("<I", len(fmt))
            + fmt + b"data" + struct.pack("<I", len(data)) + data)


def main() -> int:
    if len(sys.argv) != 2:
        print(__doc__)
        return 2
    out = Path(sys.argv[1])
    out.mkdir(parents=True, exist_ok=True)
    for name, (make, peak, loops) in SOUNDS.items():
        written = wave(pcm(make(), peak, loops))
        (out / f"{name}.wav").write_bytes(written)
        print(f"{name}.wav {len(written)} {hashlib.sha256(written).hexdigest()}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
