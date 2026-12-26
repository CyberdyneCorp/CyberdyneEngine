#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""The guard of samples/17-authored-world/playable: characters/guard.glb.

    python3 tools/content/make_yard_guard.py            write it
    python3 tools/content/make_yard_guard.py --check    compare it with what is committed

The third-person demo's soldier and the motion library's idle and jog, both CC0 (content/third-person/hero/
PROVENANCE.md), in one model as an editor imports one: the skin, one material of one colour, and the two
motions, moved from the library's skeleton to the soldier's. The two share a rest pose, so a joint turns from
its rest as its counterpart turns from its own; only the hips move. The model's origin is the middle of the
capsule it walks as, not the ground between its feet.

It needs numpy, and a build does not run it.
"""

from __future__ import annotations

import argparse
import json
import struct
import sys
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
HERO = ROOT / "content" / "third-person" / "hero"
OUT = ROOT / "samples" / "17-authored-world" / "playable" / "characters" / "guard.glb"
#: The library's motions, and what the guard's are called.
CLIPS = {"Idle_Loop": "Idle", "Jog_Fwd_Loop": "Jog"}
RATE = 30.0
#: Half the height of the capsule that Guard.swift walks it as, in metres.
MIDDLE = 0.9
FLOAT, TYPES = 5126, {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}
#: The soldier's joints whose counterpart is not `DEF-` and the same name.
COUNTERPARTS = {"spine": "spine.001", "chest": "spine.002"}


class Model:
    def __init__(self, path: Path):
        data = path.read_bytes()
        length = struct.unpack_from("<I", data, 12)[0]
        self.json = json.loads(data[20:20 + length])
        self.binary = data[28 + length:]
        self.nodes = self.json["nodes"]
        self.parent = {child: index for index, node in enumerate(self.nodes)
                       for child in node.get("children", [])}
        self.index = {node["name"]: index for index, node in enumerate(self.nodes)}

    def floats(self, accessor: int) -> np.ndarray:
        about = self.json["accessors"][accessor]
        assert about["componentType"] == FLOAT
        view = self.json["bufferViews"][about["bufferView"]]
        start = view.get("byteOffset", 0) + about.get("byteOffset", 0)
        lanes = TYPES[about["type"]]
        return np.frombuffer(self.binary, "<f4", about["count"] * lanes, start).reshape(-1, lanes)

    def replace(self, accessor: int, values: np.ndarray) -> None:
        about = self.json["accessors"][accessor]
        start = self.json["bufferViews"][about["bufferView"]].get("byteOffset", 0) + about.get("byteOffset", 0)
        data = values.astype("<f4").tobytes()
        self.binary = self.binary[:start] + data + self.binary[start + len(data):]
        if "min" in about:
            about |= {"min": values.min(axis=0).tolist(), "max": values.max(axis=0).tolist()}

    def rest(self) -> dict[int, tuple]:
        return {index: (np.array(node.get("translation", [0, 0, 0]), float),
                        np.array(node.get("rotation", [0, 0, 0, 1]), float))
                for index, node in enumerate(self.nodes)}

    def world(self, local: dict[int, tuple]) -> dict[int, tuple]:
        """Where each node is. Every scale in both models is one."""
        out: dict[int, tuple] = {}

        def place(index: int) -> tuple:
            if index not in out:
                move, turn = local[index]
                if index in self.parent:
                    above_move, above_turn = place(self.parent[index])
                    move, turn = above_move + turned(above_turn, move), product(above_turn, turn)
                out[index] = (move, turn)
            return out[index]

        for index in range(len(self.nodes)):
            place(index)
        return out


def product(a: np.ndarray, b: np.ndarray) -> np.ndarray:
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return np.array([aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
                     aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz])


def inverse(turn: np.ndarray) -> np.ndarray:
    return turn * np.array([-1, -1, -1, 1]) / turn.dot(turn)


def turned(turn: np.ndarray, vector: np.ndarray) -> np.ndarray:
    return product(product(turn, np.append(vector, 0.0)), inverse(turn))[:3]


def sampled(times: np.ndarray, values: np.ndarray, at: float) -> np.ndarray:
    """glTF's linear sampling; a turn takes the short way round."""
    after = int(np.searchsorted(times, at, side="right"))
    if after == 0 or after == len(times):
        return values[min(after, len(times) - 1)].astype(float)
    share = (at - times[after - 1]) / (times[after] - times[after - 1])
    one, two = values[after - 1].astype(float), values[after].astype(float)
    if len(one) == 4 and one.dot(two) < 0:
        two = -two
    mixed = one + (two - one) * share
    return mixed / np.linalg.norm(mixed) if len(one) == 4 else mixed


def counterparts(soldier: Model, motions: Model) -> dict[int, int]:
    names = {soldier.nodes[joint]["name"] for joint in soldier.json["skins"][0]["joints"]}
    pairs = {}
    for name in names:
        other = "DEF-" + COUNTERPARTS.get(name, name)
        if other in motions.index:
            pairs[soldier.index[name]] = motions.index[other]
    return pairs


def retarget(soldier: Model, motions: Model, name: str) -> tuple[np.ndarray, dict[int, np.ndarray], np.ndarray]:
    """The clip's times, each joint's turn at them, and where the hips are."""
    clip = next(each for each in motions.json["animations"] if each["name"] == name)
    tracks = [(channel["target"]["node"], channel["target"]["path"],
               motions.floats(clip["samplers"][channel["sampler"]]["input"])[:, 0],
               motions.floats(clip["samplers"][channel["sampler"]]["output"]))
              for channel in clip["channels"] if channel["target"]["path"] != "scale"]
    length = max(track[2][-1] for track in tracks)
    times = np.arange(int(round(length * RATE)) + 1) / RATE
    times[-1] = length
    pairs = counterparts(soldier, motions)
    rest, source_rest = soldier.rest(), motions.rest()
    rest_world, source_world_rest = soldier.world(rest), motions.world(source_rest)
    hips = soldier.index["hips"]
    turns = {joint: np.zeros((len(times), 4)) for joint in pairs}
    places = np.zeros((len(times), 3))
    for frame, at in enumerate(times):
        local = dict(source_rest)
        for node, path, keys, values in tracks:
            move, turn = local[node]
            value = sampled(keys, values, at)
            local[node] = (value, turn) if path == "translation" else (move, value)
        source = motions.world(local)
        aimed = {joint: product(product(source[other][1], inverse(source_world_rest[other][1])),
                                rest_world[joint][1]) for joint, other in pairs.items()}
        made = dict(rest)

        def above(joint: int) -> np.ndarray:
            parent = soldier.parent[joint]
            if parent in aimed:
                return aimed[parent]
            return product(above(parent), made[parent][1]) if parent in soldier.parent \
                else made[parent][1]

        for joint in pairs:
            turn = product(inverse(above(joint)), aimed[joint])
            if frame and turn.dot(turns[joint][frame - 1]) < 0:
                turn = -turn
            turns[joint][frame] = turn / np.linalg.norm(turn)
        moved = source[pairs[hips]][0] - source_world_rest[pairs[hips]][0]
        up = rest_world[soldier.parent[hips]][1]
        places[frame] = rest[hips][0] + turned(inverse(up), moved)
    return times, turns, places


class Writer:
    def __init__(self, model: Model):
        self.json = model.json
        self.binary = bytearray(model.binary[:self.json["buffers"][0]["byteLength"]])

    def view(self, data: bytes) -> int:
        self.binary += b"\0" * (-len(self.binary) % 4)
        self.json["bufferViews"].append(
            {"buffer": 0, "byteOffset": len(self.binary), "byteLength": len(data)})
        self.binary += data
        return len(self.json["bufferViews"]) - 1

    def accessor(self, values: np.ndarray, kind: str) -> int:
        values = values.astype("<f4")
        about = {"bufferView": self.view(values.tobytes()), "componentType": FLOAT,
                 "count": len(values), "type": kind}
        if kind == "SCALAR":
            about |= {"min": [float(values.min())], "max": [float(values.max())]}
        self.json["accessors"].append(about)
        return len(self.json["accessors"]) - 1

    def bytes(self) -> bytes:
        self.binary += b"\0" * (-len(self.binary) % 4)
        self.json["buffers"] = [{"byteLength": len(self.binary)}]
        text = json.dumps(self.json, separators=(",", ":"), sort_keys=True).encode()
        text += b" " * (-len(text) % 4)
        chunks = (struct.pack("<II", len(text), 0x4E4F534A) + text +
                  struct.pack("<II", len(self.binary), 0x004E4942) + bytes(self.binary))
        return struct.pack("<III", 0x46546C67, 2, 12 + len(chunks)) + chunks


def animation(out: Writer, hips: int, name: str, times: np.ndarray, turns: dict[int, np.ndarray],
              places: np.ndarray) -> dict:
    clock = out.accessor(times, "SCALAR")
    samplers, channels = [], []

    def channel(node: int, path: str, values: np.ndarray, kind: str) -> None:
        samplers.append({"input": clock, "output": out.accessor(values, kind),
                         "interpolation": "LINEAR"})
        channels.append({"sampler": len(samplers) - 1, "target": {"node": node, "path": path}})

    channel(hips, "translation", places, "VEC3")
    for joint in sorted(turns):
        channel(joint, "rotation", turns[joint], "VEC4")
    return {"name": name, "samplers": samplers, "channels": channels}


def lower(model: Model, by: float) -> None:
    """The model, its bind pose and its rest, `by` metres lower. The hips carry every other joint."""
    skin, attributes = model.json["skins"][0], model.json["meshes"][0]["primitives"][0]["attributes"]
    positions = model.floats(attributes["POSITION"]).copy()
    positions[:, 1] -= by
    binds = model.floats(skin["inverseBindMatrices"]).copy()
    binds[:, 12:15] += by * binds[:, 4:7]
    model.replace(attributes["POSITION"], positions)
    model.replace(skin["inverseBindMatrices"], binds)
    model.nodes[model.index["hips"]]["translation"][1] -= by


def made() -> bytes:
    soldier, motions = Model(HERO / "soldier.glb"), Model(HERO / "motions.glb")
    lower(soldier, MIDDLE)
    out = Writer(soldier)
    # One colour: the glTF importer carries no images into a material.
    out.json["materials"] = [{"name": "armour", "pbrMetallicRoughness": {
        "baseColorFactor": [0.13, 0.17, 0.24, 1.0], "metallicFactor": 0.25, "roughnessFactor": 0.5}}]
    out.json["meshes"][0]["name"] = "guard"
    out.json["meshes"][0]["primitives"][0]["material"] = 0
    out.json["animations"] = [animation(out, soldier.index["hips"], name,
                                        *retarget(soldier, motions, source))
                              for source, name in CLIPS.items()]
    out.json["asset"] = {"version": "2.0", "generator": "tools/content/make_yard_guard.py"}
    return out.bytes()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--check", action="store_true", help="compare with the committed file")
    arguments = parser.parse_args()
    model = made()
    if arguments.check:
        same = OUT.is_file() and OUT.read_bytes() == model
        print(f"{OUT.relative_to(ROOT)} is {'' if same else 'not '}what this makes")
        return 0 if same else 1
    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_bytes(model)
    print(f"{OUT.relative_to(ROOT)}: {len(model)} bytes")
    return 0


if __name__ == "__main__":
    sys.exit(main())
