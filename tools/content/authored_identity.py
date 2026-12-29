# SPDX-License-Identifier: MIT
"""What the editor calls the things that a `.cyscript` makes: an identity follows from the path of the world
and from how many things were made in it before."""

from __future__ import annotations

import re


def fnv(data: bytes) -> int:
    value = 0x6C62272E07BB014262B821756295C58D
    for byte in data:
        value = ((value ^ byte) * 0x0000000001000000000000000000013B) & ((1 << 128) - 1)
    return value


def identity(world: str, ordinal: int) -> str:
    """What the editor calls the `ordinal`th thing made in `world`."""
    return f"{fnv(fnv(world.encode()).to_bytes(16, 'little') + ordinal.to_bytes(8, 'little')):032x}"


#: Commands that make one thing, a brush's stroke being one too. A duplicate makes many.
MAKES_ONE = re.compile(r"(scene\.create-\w+|foliage\.brush\.apply|navigation\.(world\.create|surface\.add)|"
                       r"terrain\.(create|noise\.add|layer\.add|brush\.apply|road\.add))\b|asset\.import .*\bplace=true\b")
DUPLICATE = re.compile(r"scene\.duplicate-entity entity=(\S+) columns=(\d+) rows=(\d+)")
PARENT = re.compile(r"\bparent=(\S+)")


class Numbering:
    """Which ordinal each thing gets as a script runs, by the identities `named` gives them."""

    def __init__(self) -> None:
        self.next = 1
        self.size: dict[int, int] = {}
        self.above: dict[int, int] = {}

    def make(self, parent: int | None) -> int:
        made, self.next = self.next, self.next + 1
        self.size[made] = 1
        if parent is not None:
            self.above[made] = parent
        while parent is not None:
            self.size[parent] += 1
            parent = self.above.get(parent)
        return made

    def duplicate(self, one: int, many: int) -> None:
        self.next += (many - 1) * self.size[one]


def numbered(line: str, numbering: Numbering, ordinal_of) -> str:
    if line.startswith("#"):
        return line
    if many := DUPLICATE.match(line):
        numbering.duplicate(ordinal_of(many[1]), int(many[2]) * int(many[3]))
    elif MAKES_ONE.match(line):
        parent = PARENT.search(line)
        return f"<{numbering.make(ordinal_of(parent[1]) if parent else None)}>={line}"
    return line


def navigation_worlds(script: str, world: str) -> list[str]:
    """The identities of the navigation worlds that `script` makes in `world`, the first being world 1."""
    numbering = Numbering()
    lines = script.splitlines()
    known = {identity(world, ordinal): ordinal for ordinal in range(1, 100 * len(lines))}
    made = []
    for line in lines:
        before = numbering.next
        numbered(line, numbering, known.__getitem__)
        if line.startswith("navigation.world.create"):
            made.append(identity(world, before))
    return made
