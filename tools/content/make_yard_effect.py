#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""The effect of samples/17-authored-world/playable: effects/embers.cyvfxdoc.

    python3 tools/content/make_yard_effect.py            write it
    python3 tools/content/make_yard_effect.py --check    compare it with what is committed

The beauty shot's embers (samples/12-beauty/embers.cpp) as the document the editor's VFX graph opens:
motes that rise from a fire, drift and cool. The editor edits a graph through its running engine, so a
document that is authored by a script is written here. A build runs none of this.
"""

from __future__ import annotations

import argparse
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "samples" / "17-authored-world" / "playable" / "effects" / "embers.cyvfxdoc"
VERSION = 4
SPAWN, INITIALISE, UPDATE = 0, 1, 2
CPU_REQUIRED = 1
#: What a mote gives off when it is new.
BORN = 90000.0


class Stage:
    """A stage's canvas, node by node, as `cyvfxcanvas 1` text."""

    def __init__(self) -> None:
        self.lines = ["cyvfxcanvas 1", "emitter motes"]
        self.count = 0

    def node(self, kind: str, prop: str = "", setting: str = "", /, **inputs: int) -> int:
        self.count += 1
        key = self.count
        column, row = divmod(key - 1, 6)
        self.lines.append(f"node {key} vfx.{kind}")
        self.lines.append(f"# layout {key} {12 + column * 200} {34 + row * 70}")
        if prop:
            self.lines.append(f"prop {key} {prop} {setting}")
        self.lines += [f"link {source} out {key} {pin}" for pin, source in inputs.items()]
        return key

    def number(self, *values: float) -> int:
        return self.node("constant", "value", " ".join(f"{value:g}" for value in values))

    def between(self, low: float, high: float) -> int:
        """A draw of its own: each `vfx.random` is another stream."""
        return self.node("lerp", a=self.number(low), b=self.number(high), t=self.node("random"))

    def read(self, name: str) -> int:
        return self.node("attribute", "attribute", name)

    def write(self, name: str, value: int) -> None:
        self.node("set_attribute", "attribute", name, value=value)

    def text(self) -> str:
        return "\n".join(self.lines) + "\n"


def spawn() -> Stage:
    stage = Stage()
    stage.node("spawn_count", value=stage.node("parameter", "parameter", "density"))
    return stage


def initialise() -> Stage:
    stage = Stage()
    stage.write("position", stage.node("make_float3", x=stage.between(-0.22, 0.22),
                                       y=stage.between(0.0, 0.1), z=stage.between(-0.22, 0.22)))
    stage.write("velocity", stage.node("make_float3", x=stage.between(-0.3, 0.3),
                                       y=stage.between(0.5, 1.3), z=stage.between(-0.3, 0.3)))
    stage.write("age", stage.number(0.0))
    stage.write("lifetime", stage.between(1.2, 2.6))
    stage.write("size", stage.between(0.025, 0.06))
    stage.write("color", stage.number(1.0, 0.42, 0.1, 0.9))
    stage.write("emission", stage.number(BORN))
    return stage


def update() -> Stage:
    stage = Stage()
    step = stage.node("input", "input", "dt")
    velocity = stage.read("velocity")
    stage.write("position", stage.node("add", a=stage.read("position"),
                                       b=stage.node("mul", a=velocity, b=step)))
    age = stage.node("add", a=stage.read("age"), b=step)
    stage.write("age", age)
    share = stage.node("saturate", x=stage.node("div", a=age, b=stage.read("lifetime")))
    stage.write("emission", stage.node("lerp", a=stage.number(BORN), b=stage.number(BORN / 5),
                                       t=share))
    # It fades out as it goes, so that it does not end as a dark speck.
    stage.write("color", stage.node("make_float4", x=stage.number(1.0), y=stage.number(0.42),
                                    z=stage.number(0.1),
                                    w=stage.node("lerp", a=stage.number(0.9), b=stage.number(0.0),
                                                 t=share)))
    stage.node("kill_if", value=stage.node("greater", a=age, b=stage.read("lifetime")))
    return stage


def word(value: int) -> bytes:
    return struct.pack("<I", value)


def text(value: str) -> bytes:
    return word(len(value.encode())) + value.encode()


ATTRIBUTES = [("position", "vec3", -64, 64), ("velocity", "vec3", -8, 8), ("age", "float", 0, 16),
              ("lifetime", "float", 0, 16), ("size", "float", 0, 1), ("color", "vec4", 0, 1),
              ("emission", "float", 0, 100000)]


def made() -> str:
    stages = [(SPAWN, spawn()), (INITIALISE, initialise()), (UPDATE, update())]
    out = word(VERSION) + text("Embers") + word(1)
    out += text("motes") + bytes([CPU_REQUIRED]) + text("Sprite")
    out += word(len(stages)) + b"".join(bytes([kind]) + text(stage.text()) for kind, stage in stages)
    out += word(0) + word(0) + word(256)
    out += word(len(ATTRIBUTES))
    for name, kind, least, most in ATTRIBUTES:
        out += text(name) + text(kind) + struct.pack("<3f", least, most, 0) + text("Auto")
    out += word(1) + text("density") + text("float") + struct.pack("<4f", 2, 0, 0, 0) + b"\1"
    out += word(0) + word(0) + word(0)
    return "cyvfxdoc 1\n" + out.hex()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--check", action="store_true", help="compare with the committed file")
    arguments = parser.parse_args()
    document = made()
    if arguments.check:
        same = OUT.is_file() and OUT.read_text() == document
        print(f"{OUT.relative_to(ROOT)} is {'' if same else 'not '}what this makes")
        return 0 if same else 1
    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_text(document)
    print(f"{OUT.relative_to(ROOT)}: {len(document)} bytes")
    return 0


if __name__ == "__main__":
    sys.exit(main())
