#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""The models of samples/17-authored-world's abbey world, project/models/*.glb, and the image of its stone,
project/textures/stone.png.

    python3 tools/content/make_abbey_kit.py            write them
    python3 tools/content/make_abbey_kit.py --check    compare them with what is committed

The abbey is laid here stone by stone: courses of blocks with their edges worn, a doorway and windows of
pointed arches, and walls that have fallen to a broken line. Its stone is content/terrain's rock, graded to
grey, and project/materials/stone.cygraph colours it. The boulder is one of content/rocks's scans. The lantern
and the wanderer are made here. Metres, +Y up, the front toward +Z, and the ground at y = 0.

A model's surfaces become files of their own, because an object is drawn with one material graph.

It needs numpy and Pillow, and a build does not run it.
"""

from __future__ import annotations

import argparse
import io
import json
import struct
import sys
from dataclasses import dataclass, field
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
PROJECT = ROOT / "samples" / "17-authored-world" / "project"
ROCKS = ROOT / "content" / "rocks"
#: Metres the stone's image covers.
REPEAT = 1.7


#: What the import draws a surface with where the world gives it no graph: linear colour, roughness, metal.
SURFACES = {
    "stone": ((0.5, 0.49, 0.46), 0.92, 0.0),
    "timber": ((0.13, 0.085, 0.055), 0.9, 0.0),
    "iron": ((0.05, 0.048, 0.045), 0.5, 0.6),
    "flame": ((1.0, 0.7, 0.35), 0.6, 0.0),
    "cloak": ((0.055, 0.05, 0.048), 0.95, 0.0),
    "leather": ((0.09, 0.055, 0.035), 0.8, 0.0),
}


def stone_image() -> bytes:
    """The rock with its brown taken out, about one mean, for the graph to colour."""
    rock = np.asarray(Image.open(ROOT / "content/terrain/textures/rock_albedo.png").convert("RGB")
                      .resize((512, 512), Image.LANCZOS), float)
    grey = rock @ [0.3, 0.59, 0.11]
    hue = rock - grey[:, :, None]
    grey = (grey - grey.mean()) / grey.std()
    pixels = 178 + 40 * grey[:, :, None] + 0.8 * (hue - hue.mean(axis=(0, 1)))
    # In steps of four, which nobody sees in a stone and which halves the file.
    pixels = np.clip(pixels, 40, 252).astype(np.uint8) & 0xFC
    out = io.BytesIO()
    Image.fromarray(pixels).save(out, "PNG", optimize=True)
    return out.getvalue()


# --- Shapes ------------------------------------------------------------------------------------------


@dataclass
class Model:
    """Vertices and triangles, sorted by surface."""

    rng: np.random.Generator
    parts: dict[str, list[tuple[np.ndarray, ...]]] = field(default_factory=dict)

    def add(self, surface: str, position, normal, uv, index) -> None:
        self.parts.setdefault(surface, []).append(
            tuple(np.asarray(each, float) for each in (position, normal, uv)) + (np.asarray(index, int),))

    def block(self, middle, size, turn: np.ndarray | None = None, worn: float = 0.035,
              surface: str | None = None, out: tuple[float, float] = (0.0, 0.0)) -> None:
        """A cut stone, its edges worn round. `out` moves its front and its back out of the wall."""
        turn = np.eye(3) if turn is None else turn
        half = np.array(size, float) / 2
        middle = np.array(middle, float)
        worn = min(worn, half.min() * 0.6)
        if surface is None:
            surface = str(self.rng.choice(["stone", "stone", "stone", "pale", "dark"]))
        chips = self.rng.uniform(0.4, 1.9, (2, 2, 2)) * worn
        corner = np.zeros((2, 2, 2, 3, 3))
        for at in np.ndindex(2, 2, 2):
            sign = np.array(at) * 2 - 1
            for axis in range(3):
                inset = np.full(3, chips[at])
                inset[axis] = 0
                corner[at][axis] = sign * (half - inset)
        corner[:, :, 1, :, 2] += out[0]
        corner[:, :, 0, :, 2] -= out[1]
        slide = self.rng.uniform(0, 1, 2)
        position, normal, uv, index = [], [], [], []
        number = {}
        for at in np.ndindex(2, 2, 2):
            for axis in range(3):
                number[(*at, axis)] = len(position)
                place = corner[at][axis]
                face = np.zeros(3)
                face[axis] = at[axis] * 2 - 1
                position.append(middle + turn @ place)
                normal.append(turn @ face)
                u, v = {0: (2, 1), 1: (0, 2), 2: (0, 1)}[axis]
                uv.append(np.array([place[u], -place[v]]) / REPEAT + slide)

        def quad(*ring) -> None:
            a, b, c, d = (number[each] for each in ring)
            way = np.cross(position[b] - position[a], position[c] - position[a])
            if way @ (normal[a] + normal[b] + normal[c]) < 0:
                b, d = d, b
            index.extend([a, b, c, a, c, d])

        for axis in range(3):
            u, v = (axis + 1) % 3, (axis + 2) % 3
            for side in (0, 1):
                ring = []
                for du, dv in ((0, 0), (1, 0), (1, 1), (0, 1)):
                    at = [0, 0, 0]
                    at[axis], at[u], at[v] = side, du, dv
                    ring.append((*at, axis))
                quad(*ring)
            for su, sv in np.ndindex(2, 2):
                ends = []
                for along in (0, 1):
                    at = [0, 0, 0]
                    at[axis], at[u], at[v] = along, su, sv
                    ends.append(tuple(at))
                quad((*ends[0], u), (*ends[1], u), (*ends[1], v), (*ends[0], v))
        for at in np.ndindex(2, 2, 2):
            a, b, c = (number[(*at, axis)] for axis in range(3))
            way = np.cross(position[b] - position[a], position[c] - position[a])
            index.extend([a, b, c] if way @ (normal[a] + normal[b] + normal[c]) > 0 else [a, c, b])
        self.add(surface, position, normal, uv, index)

    def sweep(self, surface: str, rings: np.ndarray, closed: bool = False) -> None:
        """A skin over `rings`, each a loop of as many points, smooth all over. `closed` caps its ends."""
        levels, around, _ = rings.shape
        ring = np.concatenate([rings, rings[:, :1]], axis=1)
        across = np.roll(rings, -1, axis=1) - np.roll(rings, 1, axis=1)
        along = np.gradient(rings, axis=0)
        normal = np.cross(across, along)
        normal /= np.maximum(np.linalg.norm(normal, axis=2, keepdims=True), 1e-9)
        outward = rings - rings.mean(axis=1, keepdims=True)
        if (normal * outward).sum() < 0:
            normal = -normal
        normal = np.concatenate([normal, normal[:, :1]], axis=1)
        u = np.broadcast_to(np.arange(around + 1) / around * 2, (levels, around + 1))
        v = np.broadcast_to(np.arange(levels)[:, None] / max(levels - 1, 1) * 2, (levels, around + 1))
        index = []
        for level in range(levels - 1):
            for k in range(around):
                a, b = level * (around + 1) + k, level * (around + 1) + k + 1
                c, d = a + around + 1, b + around + 1
                index += [a, b, d, a, d, c]
        flat = ring.reshape(-1, 3)
        one = np.cross(flat[index[1]] - flat[index[0]], flat[index[2]] - flat[index[0]])
        if one @ normal.reshape(-1, 3)[index[0]] < 0:
            index = [index[k + s] for k in range(0, len(index), 3) for s in (0, 2, 1)]
        self.add(surface, flat, normal.reshape(-1, 3), np.stack([u, v], axis=2).reshape(-1, 2), index)
        if closed:
            for end, way in ((rings[0], rings[0].mean(0) - rings[1].mean(0)),
                             (rings[-1], rings[-1].mean(0) - rings[-2].mean(0))):
                self.fan(surface, end, way / np.linalg.norm(way))

    def fan(self, surface: str, loop: np.ndarray, way: np.ndarray) -> None:
        middle = loop.mean(axis=0)
        position = np.concatenate([[middle], loop])
        index = []
        for k in range(len(loop)):
            a, b = 1 + k, 1 + (k + 1) % len(loop)
            face = np.cross(position[a] - middle, position[b] - middle) @ way
            index += [0, a, b] if face > 0 else [0, b, a]
        self.add(surface, position, np.tile(way, (len(position), 1)), position[:, [0, 2]], index)

    def rod(self, surface: str, start, stop, radius: float, tip: float | None = None, sides: int = 8) -> None:
        a, b = np.array(start, float), np.array(stop, float)
        way = (b - a) / np.linalg.norm(b - a)
        across = np.cross(way, [0.0, 1.0, 0.0] if abs(way[1]) < 0.9 else [1.0, 0.0, 0.0])
        across /= np.linalg.norm(across)
        other = np.cross(way, across)
        angles = np.arange(sides) * 2 * np.pi / sides
        loop = np.cos(angles)[:, None] * across + np.sin(angles)[:, None] * other
        self.sweep(surface, np.stack([a + loop * radius, b + loop * (radius if tip is None else tip)]), True)


def about_y(degrees: float) -> np.ndarray:
    c, s = np.cos(np.radians(degrees)), np.sin(np.radians(degrees))
    return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])


def tumbled(rng: np.random.Generator, most: float) -> np.ndarray:
    a, b = np.radians(rng.uniform(-most, most, 2))
    x = np.array([[1, 0, 0], [0, np.cos(a), -np.sin(a)], [0, np.sin(a), np.cos(a)]])
    z = np.array([[np.cos(b), -np.sin(b), 0], [np.sin(b), np.cos(b), 0], [0, 0, 1]])
    return about_y(rng.uniform(0, 360)) @ x @ z


# --- The abbey ---------------------------------------------------------------------------------------


@dataclass
class Arch:
    """A pointed opening: straight to `spring`, and from there two arcs that meet over its middle."""

    x: float
    width: float
    sill: float
    spring: float

    def half(self, y: float) -> float:
        """Half its width at `y`; nothing above its point and below its sill."""
        if y < self.sill:
            return 0.0
        if y <= self.spring:
            return self.width / 2
        inside = self.width**2 - (y - self.spring)**2
        return max(np.sqrt(inside) - self.width / 2, 0.0) if inside > 0 else 0.0

    def ring(self, thick: float) -> list[tuple[np.ndarray, float, float]]:
        """Where the stones about it stand, how they lean, and how long each is."""
        stones = []
        tall = max(int(round((self.spring - self.sill) / 0.42)), 1)
        step = (self.spring - self.sill) / tall
        for side in (-1, 1):
            for k in range(tall):
                stones.append((np.array([self.x + side * (self.width / 2 + thick / 2),
                                         self.sill + (k + 0.5) * step]), 0.0, step))
            top = np.arccos(0.5)
            parts = max(int(round(top * self.width / 0.34)), 3)
            for k in range(parts):
                angle = top * (k + 0.5) / parts
                far = self.width + thick / 2
                middle = np.array([self.x - side * self.width / 2, self.spring])
                stones.append((middle + far * np.array([side * np.cos(angle), np.sin(angle)]), side * angle,
                               top / parts * far * 1.02))
        return stones


@dataclass
class Wall:
    """A wall along its own x, `thick` deep about z = 0, up to a broken line given by its corners."""

    line: list[tuple[float, float]]
    arches: list[Arch]
    thick: float = 0.8
    course: float = 0.4

    def top(self, x: float) -> float:
        xs, ys = zip(*self.line)
        return float(np.interp(x, xs, ys))

    def spans(self, y: float) -> list[tuple[float, float]]:
        """What is stone at height `y`, between the openings."""
        # The arch's own stones cover where the courses end.
        cuts = sorted((arch.x - arch.half(y) - 0.15, arch.x + arch.half(y) + 0.15) for arch in self.arches
                      if arch.half(y) > 0.02)
        ends = [self.line[0][0], *(x for cut in cuts for x in cut), self.line[-1][0]]
        return [(a, b) for a, b in zip(ends[::2], ends[1::2]) if b - a > 0.05]


def core(model: Model, wall: Wall, place: np.ndarray, turn: np.ndarray, span: tuple[float, float],
         course: tuple[float, float]) -> None:
    """The rubble inside a course, which keeps light out of the joints: worn corners leave holes through."""
    y, high = course
    inside = [x for x in np.arange(span[0] + 0.15, span[1] - 0.1, 0.1) if wall.top(x) > y + 2 * high]
    if len(inside) > 2:
        model.block(place + turn @ [(inside[0] + inside[-1]) / 2, y + high / 2, 0],
                    (inside[-1] - inside[0], high + 0.06, wall.thick * 0.6), turn, 0.001, "dark")


def lay(model: Model, wall: Wall, place, turn: np.ndarray) -> None:
    rng = model.rng
    place = np.array(place, float)
    y = -0.5
    while y < max(height for _, height in wall.line):
        course = wall.course * rng.uniform(0.85, 1.15)
        for start, stop in wall.spans(y + course / 2):
            core(model, wall, place, turn, (start, stop), (y, course))
            widths = rng.uniform(0.4, 1.05, 64)
            edges = np.concatenate([[0], np.cumsum(widths)])
            edges = edges[:max(int(np.searchsorted(edges, stop - start)), 1) + 1]
            edges = start + edges / edges[-1] * (stop - start)
            for a, b in zip(edges[:-1], edges[1:]):
                middle = (a + b) / 2
                gap = wall.top(middle) - (y + course / 2)
                # Only a course that carries none may miss a block.
                if gap < 0 or (gap < wall.course * 0.75 and rng.random() < 0.3):
                    continue
                worn = 0.05 if gap < wall.course * 1.3 else 0.03
                out = rng.uniform(-0.02, 0.035, 2)
                model.block(place + turn @ [middle, y + course / 2, 0], (b - a, course, wall.thick), turn, worn,
                            None, tuple(out))
        y += course
    for arch in wall.arches:
        for at, lean, long in arch.ring(0.3):
            if wall.top(at[0]) < at[1] - 0.1:
                continue
            c, s = np.cos(lean), np.sin(lean)
            tilt = np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])
            model.block(place + turn @ [at[0], at[1], 0], (0.3, long, wall.thick + 0.16), turn @ tilt, 0.025,
                        "pale" if rng.random() < 0.7 else "stone")


def column(model: Model, x: float, z: float, height: float) -> None:
    rng = model.rng
    model.block((x, 0.0, z), (1.05, 0.6, 1.05), None, 0.05)
    y = 0.3
    while y < height:
        drum = rng.uniform(0.5, 0.75)
        angles = np.arange(14) * 2 * np.pi / 14
        around = 0.34 * (1 + 0.045 * np.cos(angles * 7))
        slip = rng.uniform(-0.015, 0.015, 2)
        rings = [np.stack([x + slip[0] + np.cos(angles) * around * k, np.full(14, y + drum * t),
                           z + slip[1] + np.sin(angles) * around * k], axis=1)
                 for t, k in ((0, 0.94), (0.05, 1), (0.95, 1), (1, 0.94))]
        model.sweep(str(rng.choice(["stone", "pale"])), np.array(rings), True)
        y += drum


def rubble(model: Model, count: int, where, spread: float) -> None:
    rng = model.rng
    for _ in range(count):
        size = rng.uniform((0.35, 0.22, 0.3), (0.95, 0.42, 0.7))
        at = np.array(where) + rng.normal(0, spread, 3) * (1, 0, 0.6)
        at[1] = size[1] * rng.uniform(0.1, 0.45)
        model.block(at, size, tumbled(rng, 22), 0.06)


def abbey() -> Model:
    """The west front of a small church, 12 metres wide, and what is left of its nave behind it."""
    model = Model(np.random.default_rng(11))
    front = Wall([(-6.2, 7.0), (-4.9, 7.0), (0.0, 12.3), (0.35, 11.9), (0.9, 10.2), (1.5, 10.5), (1.9, 8.6),
                  (2.6, 8.3), (2.9, 7.0), (3.3, 7.5), (4.4, 7.2), (4.8, 5.4), (5.2, 5.0), (5.6, 3.4), (6.2, 3.0)],
                 [Arch(0, 2.3, -0.6, 2.7), Arch(-3.7, 1.05, 2.2, 5.0), Arch(3.7, 1.05, 2.2, 5.0),
                  Arch(0, 1.7, 6.3, 7.9)], 0.95)
    lay(model, front, (0, 0, 0), np.eye(3))
    # The gable's left side keeps its coping.
    slope = np.arctan2(12.3 - 7.0, 4.9)
    c, s = np.cos(slope), np.sin(slope)
    for k in range(9):
        along = 0.35 + k * 0.76
        if k == 5:
            continue
        model.block((-4.9 + along * c, 7.0 + along * s, 0), (0.75, 0.34, 1.2),
                    np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]]), 0.04, "pale")
    # The window over the door keeps its stone bars.
    for x in (-0.28, 0.28):
        model.block((x, 7.4, 0), (0.12, 2.3, 0.2), None, 0.02, "pale")
    model.block((0, 7.95, 0), (1.6, 0.12, 0.2), None, 0.02, "pale")
    # The nave: the left wall stands, the right one has mostly fallen.
    left = Wall([(0, 6.4), (2.5, 6.9), (5, 6.6), (6.4, 5.4), (7.6, 6.2), (10, 5.2), (11.5, 3.2), (13, 1.0)],
                [Arch(2.8, 1.1, 2.0, 4.3), Arch(6.2, 1.1, 2.0, 4.3), Arch(9.6, 1.1, 2.0, 4.0)])
    lay(model, left, (-5.75, 0, -0.4), about_y(90))
    right = Wall([(0, 3.2), (1.5, 4.2), (3, 2.4), (4.5, 1.2), (7, 1.5), (8.4, 3.4), (9.6, 3.0), (11, 0.6)],
                 [Arch(2.6, 1.1, 2.0, 4.3)])
    lay(model, right, (5.75, 0, -0.4), about_y(90))
    # Buttresses against the front, stepped.
    for x, tall in ((-5.7, 5.2), (-1.95, 4.4), (1.95, 4.4), (5.7, 2.6)):
        y = -0.5
        while y < tall:
            deep = 1.0 if y < tall * 0.45 else 0.65 if y < tall * 0.8 else 0.35
            course = 0.4 * model.rng.uniform(0.9, 1.1)
            model.block((x, y + course / 2, 0.45 + deep / 2), (0.8, course, deep + 0.1))
            y += course
    for x, z, tall in ((-2.9, -4, 4.6), (2.9, -4, 1.7), (-2.9, -8, 2.7), (2.9, -8, 3.9)):
        column(model, x, z, tall)
    # Two worn steps, the flags that lead to them, and what has come down.
    model.block((0, -0.08, 1.0), (3.4, 0.36, 1.1), None, 0.06, "pale")
    model.block((0, -0.2, 1.75), (4.2, 0.36, 0.9), None, 0.06, "stone")
    rubble(model, 26, (4.6, 0, 2.2), 1.3)
    rubble(model, 16, (-4.4, 0, 2.3), 1.0)
    rubble(model, 20, (3.4, 0, -5), 1.8)
    return model


def flags() -> Model:
    """A path of worn flagstones, 14 metres of it toward +Z, sunk in the ground."""
    model = Model(np.random.default_rng(5))
    rng = model.rng
    z = 0.0
    while z < 14:
        deep = rng.uniform(0.55, 0.85)
        x = -1.15 + rng.uniform(-0.15, 0.1)
        while x < 1.1:
            wide = rng.uniform(0.5, 0.95)
            if rng.random() > 0.05 + z * 0.02:
                model.block((x + wide / 2, -0.06 + rng.uniform(-0.02, 0.015), z + deep / 2),
                            (wide - 0.05, 0.2, deep - 0.05), about_y(rng.uniform(-3, 3)), 0.04, "stone")
            x += wide
        z += deep
    return model


# --- What stands before it ---------------------------------------------------------------------------


def lantern() -> Model:
    """A post of 2.7 metres, an arm toward +X, and an iron lantern that hangs from it at 0.62 metres."""
    model = Model(np.random.default_rng(3))
    model.block((0, 1.2, 0), (0.15, 3.2, 0.15), None, 0.02, "timber")
    model.block((0.32, 2.6, 0), (0.95, 0.1, 0.1), None, 0.015, "timber")
    lean = np.radians(45)
    turn = np.array([[np.cos(lean), -np.sin(lean), 0], [np.sin(lean), np.cos(lean), 0], [0, 0, 1]])
    model.block((0.2, 2.38, 0), (0.55, 0.07, 0.07), turn, 0.01, "timber")
    x, y = 0.62, 2.1
    model.rod("iron", (x, 2.56, 0), (x, y + 0.26, 0), 0.012, sides=5)
    loop = np.array([[np.cos(a), 0, np.sin(a)] for a in np.arange(6) * np.pi / 3])

    def level(radius: float, height: float) -> np.ndarray:
        return loop * radius + [x, height, 0]

    model.sweep("iron", np.array([level(0.02, y + 0.28), level(0.05, y + 0.24), level(0.15, y + 0.15),
                                  level(0.15, y + 0.13)]), True)
    model.sweep("iron", np.array([level(0.13, y - 0.17), level(0.13, y - 0.14)]), True)
    for corner in loop:
        at = corner * 0.12 + [x, 0, 0]
        model.rod("iron", at + [0, y - 0.15, 0], at + [0, y + 0.14, 0], 0.009, sides=4)
    model.sweep("flame", np.array([level(0.09, y - 0.12), level(0.1, y - 0.02), level(0.085, y + 0.11)]), True)
    return model


def wanderer() -> Model:
    """A cloaked figure of 1.8 metres that walks toward -Z, a staff in its right hand."""
    model = Model(np.random.default_rng(9))
    around = 40
    angle = np.arange(around) * 2 * np.pi / around
    #: height, half width, half depth, forward (-z), how deep the folds are
    levels = [(0.03, 0.40, 0.44, -0.10, 0.10), (0.18, 0.375, 0.40, -0.07, 0.10), (0.45, 0.325, 0.33, -0.03, 0.085),
              (0.75, 0.285, 0.265, 0.0, 0.06), (1.0, 0.27, 0.225, 0.02, 0.04), (1.2, 0.268, 0.2, 0.03, 0.025),
              (1.34, 0.25, 0.18, 0.045, 0.015), (1.43, 0.19, 0.155, 0.06, 0.0), (1.49, 0.125, 0.135, 0.075, 0.0),
              (1.55, 0.125, 0.145, 0.085, 0.0), (1.64, 0.14, 0.165, 0.09, 0.0), (1.72, 0.128, 0.155, 0.085, 0.0),
              (1.79, 0.09, 0.115, 0.06, 0.0), (1.83, 0.035, 0.05, 0.03, 0.0)]
    phase = model.rng.uniform(0, 2 * np.pi, 3)
    rings = []
    for height, wide, deep, ahead, fold in levels:
        wave = 1 + fold * (0.6 * np.sin(9 * angle + phase[0] + height) + 0.4 * np.sin(15 * angle + phase[1])
                           + 0.35 * np.sin(4 * angle + phase[2] - height * 2))
        ragged = 0.03 * np.sin(7 * angle + phase[1]) * (height < 0.1)
        rings.append(np.stack([np.cos(angle) * wide * wave, height + ragged,
                               -ahead + np.sin(angle) * deep * wave], axis=1))
    model.sweep("cloak", np.array(rings), True)
    # The hood's peak hangs back, and an arm holds the staff.
    turn = np.arange(12) * 2 * np.pi / 12
    peak = [np.stack([np.cos(turn) * r, y + np.sin(turn) * r * 0.9, np.full(12, z)], axis=1)
            for r, y, z in ((0.12, 1.68, 0.0), (0.09, 1.66, 0.1), (0.045, 1.6, 0.17), (0.01, 1.56, 0.2))]
    model.sweep("cloak", np.array(peak), True)
    model.rod("cloak", (0.2, 1.33, -0.04), (0.33, 1.08, -0.2), 0.085, 0.075, 10)
    model.rod("cloak", (0.33, 1.08, -0.2), (0.40, 1.16, -0.42), 0.075, 0.06, 10)
    model.rod("leather", (0.40, 1.155, -0.41), (0.415, 1.18, -0.49), 0.035, 0.03, 8)
    model.rod("timber", (0.44, 0.0, -0.50), (0.405, 1.78, -0.45), 0.018, 0.022, 7)
    for side, step in ((-1, -0.17), (1, 0.13)):
        model.rod("leather", (side * 0.11, 0.05, step), (side * 0.11, 0.06, step - 0.2), 0.055, 0.045, 8)
    return model


def boulder() -> Model:
    """content/rocks's `crag`, near level, in the abbey's stone."""
    data = (ROCKS / "rocks.rockset").read_bytes()
    if data[:8] != b"CYROCKS1":
        raise ValueError("content/rocks/rocks.rockset is not a rock set")
    (rocks,), at, levels = struct.unpack_from("<I", data, 8), 12, {}
    for _ in range(rocks):
        called, count = struct.unpack_from("<16sI", data, at)
        levels[called.rstrip(b"\0").decode()] = struct.unpack_from("<4I", data, at + 20)
        at += 20 + 16 * count
    vertices, _ = struct.unpack_from("<II", data, at)
    dtype = np.dtype([("p", "<f4", 3), ("uv", "<f4", 2), ("n", "<i2", 3), ("zero", "<i2")])
    vertex = np.frombuffer(data, dtype, vertices, at + 8)
    index = np.frombuffer(data, "<u2", offset=at + 8 + vertices * dtype.itemsize)
    first, count, start, indices = levels["crag"]
    vertex = vertex[first:first + count]
    model = Model(np.random.default_rng(0))
    # Its tile is half the atlas wide, and the scan 2.5 metres.
    model.add("stone", vertex["p"], vertex["n"] / 32767.0, vertex["uv"] * (2 * 2.5 / REPEAT, 2.5 / REPEAT),
              index[start:start + indices])
    return model


# --- Files -------------------------------------------------------------------------------------------


def glb(name: str, parts: dict[str, list[tuple[np.ndarray, ...]]]) -> bytes:
    binary, views, accessors, materials, primitives = bytearray(), [], [], [], []

    def accessor(values: np.ndarray, kind: str, component: int) -> int:
        data = values.tobytes()
        views.append({"buffer": 0, "byteOffset": len(binary), "byteLength": len(data)})
        binary.extend(data + bytes(-len(data) % 4))
        about = {"bufferView": len(views) - 1, "componentType": component, "count": len(values), "type": kind}
        if kind == "VEC3":
            about |= {"min": values.min(axis=0).tolist(), "max": values.max(axis=0).tolist()}
        accessors.append(about)
        return len(accessors) - 1

    for surface, pieces in sorted(parts.items()):
        starts = np.cumsum([0, *(len(piece[0]) for piece in pieces)])
        index = np.concatenate([piece[3] + start for piece, start in zip(pieces, starts)])
        position, normal, uv = (np.concatenate([piece[k] for piece in pieces]).astype("<f4") for k in range(3))
        wide = len(position) > 65535
        colour, roughness, metal = SURFACES[surface]
        materials.append({"name": surface, "pbrMetallicRoughness": {
            "baseColorFactor": [*colour, 1.0], "metallicFactor": metal, "roughnessFactor": roughness}})
        primitives.append({"attributes": {"POSITION": accessor(position, "VEC3", 5126),
                                          "NORMAL": accessor(normal, "VEC3", 5126),
                                          "TEXCOORD_0": accessor(uv, "VEC2", 5126)},
                           "indices": accessor(index.astype("<u4" if wide else "<u2"), "SCALAR",
                                               5125 if wide else 5123),
                           "material": len(materials) - 1})
    text = json.dumps({"asset": {"version": "2.0", "generator": "tools/content/make_abbey_kit.py"}, "scene": 0,
                       "scenes": [{"nodes": [0]}], "nodes": [{"name": name, "mesh": 0}],
                       "meshes": [{"name": name, "primitives": primitives}], "materials": materials,
                       "accessors": accessors, "bufferViews": views, "buffers": [{"byteLength": len(binary)}]},
                      separators=(",", ":")).encode()
    text += b" " * (-len(text) % 4)
    chunks = struct.pack("<II", len(text), 0x4E4F534A) + text
    chunks += struct.pack("<II", len(binary), 0x004E4942) + bytes(binary)
    return struct.pack("<III", 0x46546C67, 2, 12 + len(chunks)) + chunks


def made() -> dict[Path, bytes]:
    """Every file, by where it is kept."""
    files = {PROJECT / "textures" / "stone.png": stone_image()}

    def keep(name: str, parts: dict) -> None:
        files[PROJECT / "models" / f"{name}.glb"] = glb(name, parts)

    # Three stones for the walls, for three tints of the one graph.
    walls = abbey().parts
    for shade, name in (("stone", "abbey"), ("pale", "abbey-pale"), ("dark", "abbey-dark")):
        keep(name, {"stone": walls[shade]})
    keep("flags", flags().parts)
    keep("boulder", boulder().parts)
    keep("wanderer", wanderer().parts)
    lamp = lantern().parts
    keep("post", {"timber": lamp["timber"]})
    keep("lantern", {"iron": lamp["iron"]})
    keep("flame", {"flame": lamp["flame"]})
    return files


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--check", action="store_true", help="compare with the committed files")
    arguments = parser.parse_args()
    stale = []
    for path, data in made().items():
        if not arguments.check:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
            print(f"{path.relative_to(ROOT)}: {len(data)} bytes")
        elif not path.is_file() or path.read_bytes() != data:
            stale.append(path.name)
    if stale:
        print(f"not what this makes: {', '.join(stale)}", file=sys.stderr)
    return 1 if stale else 0


if __name__ == "__main__":
    raise SystemExit(main())
