#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Make the sounds of samples/12-rts from recordings published under CC0 1.0, and its music.

    python3 tools/content/make_rts_sounds.py --originals DIR [--fetch] [--check]

`--originals` is where the downloads are kept (10 MB); `--fetch` gets the ones missing there. Each is checked
against `originals.json` beside the clips' cues before it is read. A clip is a piece of a recording, or
several over each other, brought to one loudness; the cues say how loud each is in the game. The theme is
the one of `make_audio.py`, and the two short ones for the end of a match are played on its chords here.

Every clip is 16-bit mono at 48 kHz, the form a `.cycue` plays. `--check` compares with the committed files,
sample by sample, and writes nothing. Needs ffmpeg and numpy; a build does not run this.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import subprocess
import sys
import tempfile
import urllib.request
import wave
import zipfile
from dataclasses import dataclass
from pathlib import Path

import numpy as np

from make_audio import MUSIC_RATE, music_samples

ROOT = Path(__file__).resolve().parents[2]
AUDIO = ROOT / "samples" / "12-rts" / "project" / "game" / "audio"
CLIPS, ORIGINALS = AUDIO / "clips", AUDIO / "originals.json"
RATE = 48000
#: The loudest twentieth of a second of every clip, and what no sample goes beyond.
LOUDNESS, CEILING = 0.25, 0.95
#: How far two decoders may differ, in steps of 16 bits.
TOLERANCE = 16
FADE = 0.004


@dataclass(frozen=True)
class Piece:
    """So many seconds of a recording, from `start`; in an archive, of its `member`."""

    original: str
    member: str = ""
    start: float = 0.0
    seconds: float = 1.0
    #: Over how many of the last seconds it dies away, when it lies in the clip and how loud beside the others.
    fade: float = 0.05
    at: float = 0.0
    level: float = 1.0


def clash(number: int, start: float) -> list[Piece]:
    return [Piece("swords.zip", f"sword_clash.{number}.ogg", start, 0.45, 0.25)]


CLIPS_OF = {
    "sword-1": clash(1, 0.14), "sword-2": clash(2, 0.02), "sword-3": clash(5, 0.10), "sword-4": clash(8, 0.12),
    "bow-1": [Piece("swishes.zip", "swishes/swish-11.wav", 0, 0.1, 0.02)],
    "bow-2": [Piece("swishes.zip", "swishes/swish-13.wav", 0, 0.07, 0.02)],
    "arrow-1": [Piece("wood-metal.zip", "wood_hit_09.ogg", 0.01, 0.24)],
    "arrow-2": [Piece("wood-metal.zip", "wood_hit_07.ogg", 0, 0.24)],
    "fall-1": [Piece("grunts.wav", start=6.94, seconds=0.42)],
    "fall-2": [Piece("grunts.wav", start=8.36, seconds=0.66, fade=0.1)],
    "fall-3": [Piece("grunts.wav", start=29.86, seconds=0.44)],
    "fall-4": [Piece("grunts.wav", start=40.41, seconds=0.62, fade=0.1)],
    "dig-1": [Piece("mining.ogg", start=0.12, seconds=0.45, fade=0.2)],
    "dig-2": [Piece("mining.ogg", start=2.10, seconds=0.45, fade=0.2)],
    "dig-3": [Piece("mining.ogg", start=8.11, seconds=0.45, fade=0.2)],
    "chop-1": [Piece("tree.ogg", start=0.03, seconds=0.28, fade=0.1)],
    "chop-2": [Piece("wood-metal.zip", "wood_hit_03.ogg", 0, 0.3, 0.1)],
    "hammer-1": [Piece("wood-metal.zip", "hammer_02.ogg", 0, 0.22)],
    "hammer-2": [Piece("wood-metal.zip", "hammer_03.ogg", 0, 0.22)],
    "hammer-3": [Piece("wood-metal.zip", "wood_hammer_02.ogg", 0, 0.22)],
    "raze": [Piece("wood-metal.zip", "wood_breaking_01.ogg", 0, 0.5),
             Piece("wood-metal.zip", "wood_falling_05.ogg", 0, 0.66, at=0.28),
             Piece("wood-metal.zip", "wood_slam_03.ogg", 0, 0.42, at=0.5),
             Piece("wood-metal.zip", "wood_falling_03.ogg", 0, 0.45, 0.2, at=0.85, level=0.6)],
    "finished": [Piece("jingles.zip", "OGG/jingles_PIZZA/jingles_PIZZA10.ogg", 0, 0.79, 0.1)],
    "trained": [Piece("jingles.zip", "OGG/jingles_PIZZA/jingles_PIZZA04.ogg", 0, 0.55, 0.1)],
    "alarm": [Piece("horn.ogg", start=0, seconds=2.2, fade=0.7)],
    "click": [Piece("interface.zip", "click1.wav", 0, 0.08, 0.02)],
    "order": [Piece("wood-metal.zip", "wood_hit_06.ogg", 0, 0.14, 0.06)],
}


# --- The recordings ----------------------------------------------------------------------------------


def original(name: str, folder: Path, fetch: bool) -> Path:
    pin = json.loads(ORIGINALS.read_text())["files"][name]
    path = folder / name
    if not path.is_file():
        if not fetch:
            raise SystemExit(f"{path} is missing; --fetch downloads it")
        folder.mkdir(parents=True, exist_ok=True)
        request = urllib.request.Request(pin["file"], headers={"User-Agent": "asset-fetch/1.0"})
        with urllib.request.urlopen(request, timeout=120) as answer:
            path.write_bytes(answer.read())
    digest = hashlib.sha256(path.read_bytes()).hexdigest()
    if digest != pin["sha256"]:
        raise SystemExit(f"{path} is not the recorded original: {digest}")
    return path


def decoded(path: Path, member: str) -> np.ndarray:
    """The recording in mono at RATE."""
    with tempfile.TemporaryDirectory(prefix="cy-rts-sounds-") as scratch:
        if member:
            with zipfile.ZipFile(path) as archive:
                data = archive.read(member)
            path = Path(scratch) / f"original{Path(member).suffix}"
            path.write_bytes(data)
        made = subprocess.run(["ffmpeg", "-v", "error", "-i", str(path), "-ac", "1", "-ar", str(RATE), "-f", "f32le",
                               "-"], stdout=subprocess.PIPE, check=True)
    return np.frombuffer(made.stdout, "<f4").astype(np.float64)


def faded(samples: np.ndarray, out: float) -> np.ndarray:
    """In within a click's length, and out over `out` seconds."""
    shape = np.ones(len(samples))
    head, tail = int(FADE * RATE), min(int(out * RATE), len(samples))
    shape[:head] = np.linspace(0, 1, head)
    shape[-tail:] *= np.linspace(1, 0, tail)
    return samples * shape


def levelled(samples: np.ndarray, loudness: float = LOUDNESS) -> np.ndarray:
    """Its loudest twentieth of a second at `loudness`, and its peaks rounded off below CEILING."""
    window = min(RATE // 20, len(samples))
    loudest = np.sqrt(np.max(np.convolve(samples ** 2, np.ones(window) / window, "valid")))
    return CEILING * np.tanh(samples * loudness / loudest / CEILING)


def assembled(pieces: list[Piece], folder: Path, fetch: bool) -> np.ndarray:
    parts = []
    for piece in pieces:
        whole = decoded(original(piece.original, folder, fetch), piece.member)
        start = int(piece.start * RATE)
        part = faded(whole[start:start + int(piece.seconds * RATE)].copy(), piece.fade)
        parts.append((int(piece.at * RATE), piece.level * part / np.max(np.abs(part))))
    out = np.zeros(max(at + len(part) for at, part in parts))
    for at, part in parts:
        out[at:at + len(part)] += part
    return levelled(out)


# --- The music ---------------------------------------------------------------------------------------


def horns(notes: list[tuple[float, float, tuple[int, ...]]], seconds: float) -> np.ndarray:
    """A few horns: each of `notes` begins at a second, lasts so many and has these pitches."""
    out = np.zeros(int(seconds * RATE))
    for start, lasts, pitches in notes:
        time = np.arange(int(lasts * RATE)) / RATE
        shape = np.minimum(time / 0.05, 1) * np.exp(-1.1 * time) * np.minimum((lasts - time) / 0.12, 1)
        for pitch in pitches:
            hertz = 440.0 * 2.0 ** ((pitch - 69) / 12.0)
            tone = sum(np.sin(2 * np.pi * hertz * partial * time) * np.exp(-0.35 * partial - 1.2 * partial * time)
                       for partial in range(1, 8))
            at = int(start * RATE)
            out[at:at + len(tone)] += tone * shape
    return out


def victory() -> np.ndarray:
    """Up the theme's third chord, C, and to its home."""
    return horns([(0.0, 0.4, (55, 60)), (0.3, 0.4, (60, 64)), (0.6, 0.5, (64, 67)),
                  (1.0, 2.0, (48, 60, 64, 67, 72))], 3.0)


def defeat() -> np.ndarray:
    """Down its first one, A minor, and it stays there."""
    return horns([(0.0, 0.7, (64, 69)), (0.55, 0.7, (60, 64)), (1.1, 0.7, (57, 60)),
                  (1.65, 1.6, (45, 52, 57))], 3.25)


def theme() -> np.ndarray:
    """content/audio/music's, both of its sides in one."""
    assert MUSIC_RATE == RATE
    sides = np.array(music_samples(), dtype=np.float64).reshape(-1, 2) / 32767.0
    return sides.mean(axis=1)


# --- Out ---------------------------------------------------------------------------------------------


def same(path: Path, samples: np.ndarray) -> bool:
    if not path.is_file():
        return False
    with wave.open(str(path)) as kept:
        there = np.frombuffer(kept.readframes(kept.getnframes()), "<i2").astype(int)
        form = (kept.getnchannels(), kept.getsampwidth(), kept.getframerate())
    return (form == (1, 2, RATE) and len(there) == len(samples)
            and int(np.max(np.abs(there - samples))) <= TOLERANCE)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--originals", type=Path, required=True)
    parser.add_argument("--fetch", action="store_true")
    parser.add_argument("--check", action="store_true")
    asked = parser.parse_args()
    clips = {name: assembled(pieces, asked.originals, asked.fetch) for name, pieces in CLIPS_OF.items()}
    clips |= {"victory": levelled(victory()), "defeat": levelled(defeat()), "theme": theme()}
    different = []
    CLIPS.mkdir(parents=True, exist_ok=True)
    for name, samples in clips.items():
        path, whole = CLIPS / f"{name}.wav", np.round(samples * 32767).astype("<i2")
        if asked.check:
            different += [] if same(path, whole.astype(int)) else [path.name]
            continue
        with wave.open(str(path), "wb") as out:
            out.setnchannels(1)
            out.setsampwidth(2)
            out.setframerate(RATE)
            out.writeframes(whole.tobytes())
        print(f"| `clips/{path.name}` | {path.stat().st_size:,} | `{hashlib.sha256(path.read_bytes()).hexdigest()}` |")
    if different:
        print(f"not what this makes: {', '.join(different)}", file=sys.stderr)
    return 1 if different else 0


if __name__ == "__main__":
    sys.exit(main())
