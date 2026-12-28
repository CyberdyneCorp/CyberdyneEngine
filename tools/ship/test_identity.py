#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""integration.project_identity — what a project may call its game, and what a package makes of it.

The names and versions are identity_cases.json's, which the editor's tests read too: the editor and the
packager refuse the same ones. smoke.playable_world checks a real package made from a project that
declares all three.
"""

from __future__ import annotations

import json
import struct
import sys
import tempfile
import unittest
from dataclasses import replace
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import identity  # noqa: E402
import package  # noqa: E402

CASES = json.loads((Path(__file__).resolve().parent / "identity_cases.json").read_text("utf-8"))
WORLD = package.GAMES["world"]


def png_header(width: int, height: int) -> bytes:
    return identity.PNG_SIGNATURE + struct.pack(">I4sII", 13, b"IHDR", width, height)


class Project(unittest.TestCase):
    def setUp(self) -> None:
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.root = Path(scratch.name)

    def declare(self, document: object) -> Path:
        (self.root / "project.json").write_text(json.dumps(document), encoding="utf-8")
        return self.root

    def refusal(self, document: object) -> str:
        with self.assertRaises(identity.IdentityError) as refused:
            identity.read(self.declare(document))
        return str(refused.exception)


class Names(unittest.TestCase):
    def test_every_name_that_can_be_a_file_name_is_taken(self) -> None:
        for name in CASES["names"]["taken"]:
            self.assertIsNone(identity.name_problem(name), name)

    def test_every_other_name_is_refused_with_a_reason(self) -> None:
        for name in CASES["names"]["refused"]:
            self.assertTrue(identity.name_problem(name), name)

    def test_half_of_a_character_is_refused_with_a_reason(self) -> None:
        # Not among the shared cases: the editor's JSON reader takes no such text.
        self.assertIn("half of a character", self.refused_name("\\ud800"))

    def refused_name(self, escaped: str) -> str:
        return identity.name_problem(json.loads(f'"{escaped}"')) or ""

    def test_versions(self) -> None:
        for version in CASES["versions"]["taken"]:
            self.assertIsNone(identity.version_problem(version), version)
        for version in CASES["versions"]["refused"]:
            self.assertTrue(identity.version_problem(version), version)

    def test_the_program_is_named_as_a_person_types_it(self) -> None:
        for name, program in CASES["programs"].items():
            self.assertEqual(identity.program_name(name), program)


class Declarations(Project):
    def test_both_shapes_of_the_manifest_are_read(self) -> None:
        facts = {"name": "Yard", "version": "1.2.0"}
        for document in (facts, {"schema_version": 1, "project": facts, "modules": []}):
            self.assertEqual(identity.read(self.declare(document)),
                             identity.Identity("Yard", "1.2.0", None))

    def test_nothing_declared_is_nothing_refused(self) -> None:
        self.assertEqual(identity.read(self.root), identity.Identity())
        self.assertEqual(identity.read(self.declare({"name": ""})), identity.Identity())

    def test_a_refusal_names_the_file_the_member_and_the_reason(self) -> None:
        told = self.refusal({"name": "Half: Life"})
        for part in ("project.json", "name", "Half: Life", "':'"):
            self.assertIn(part, told)
        self.assertIn("version", self.refusal({"name": "Yard", "version": "one"}))
        self.assertIn("not text", self.refusal({"name": 7}))
        self.assertIn("does not describe a project", self.refusal(["Yard"]))

    def test_the_fast_cores_are_used_unless_the_project_says_not(self) -> None:
        for facts, kept in (({}, True), ({"fast_cores": True}, True), ({"fast_cores": False}, False)):
            for document in (facts, {"project": facts}):
                game = package.carrying(WORLD, self.declare(document))
                self.assertEqual(game.fast_cores, kept, document)
        self.assertIn("fast_cores is not true or false", self.refusal({"fast_cores": "off"}))

    def test_a_manifest_that_is_not_json_is_refused(self) -> None:
        (self.root / "project.json").write_text("{", encoding="utf-8")
        with self.assertRaisesRegex(identity.IdentityError, "not valid JSON"):
            identity.read(self.root)

    def test_an_icon_has_to_be_a_square_png_of_the_project(self) -> None:
        (self.root / "good.png").write_bytes(png_header(256, 256))
        (self.root / "wide.png").write_bytes(png_header(256, 128))
        (self.root / "odd.png").write_bytes(png_header(100, 100))
        (self.root / "photo.png").write_bytes(b"\xff\xd8\xff\xe0 a JPEG by another name")
        self.assertEqual(identity.read(self.declare({"icon": "good.png"})).icon,
                         self.root / "good.png")
        for icon, why in (("wide.png", "256x128"), ("odd.png", "100x100"),
                          ("photo.png", "not a PNG"), ("gone.png", "no such file"),
                          ("../good.png", "file of the project"),
                          (str(self.root / "good.png"), "file of the project")):
            self.assertIn(why, self.refusal({"icon": icon}), icon)


class Carried(Project):
    def test_a_declared_name_names_everything(self) -> None:
        game = package.carrying(WORLD, self.declare({"name": "My Game", "version": "1.2.0"}))
        self.assertEqual((game.title, game.application, game.executable, game.version),
                         ("My Game", "My Game", "my-game", "1.2.0"))
        self.assertEqual(package.artefact_name(game, self.build(), "linux"),
                         f"My-Game-1.2.0-linux-{package.architecture()}")

    def test_nothing_declared_leaves_the_world_as_it_was(self) -> None:
        game = package.carrying(WORLD, self.declare({"worlds": "worlds"}))
        self.assertEqual(game, replace(WORLD))
        self.assertEqual(package.artefact_name(game, self.build(), "linux"),
                         f"CyberdyneWorld-9.8.7-linux-{package.architecture()}")

    def build(self) -> package.Build:
        return package.Build(self.root, "dev", "9.8.7", "revision")

    def test_the_desktop_is_told_of_it(self) -> None:
        icon = self.root / "icon.png"
        icon.write_bytes(png_header(128, 128))
        identity.stage_desktop(self.root / "game", "My Game", "my-game", "A world.", icon)
        share = self.root / "game" / "share"
        entry = (share / "applications" / "my-game.desktop").read_text("utf-8").splitlines()
        for line in ("Name=My Game", "Exec=my-game", "Icon=my-game", "StartupWMClass=my-game"):
            self.assertIn(line, entry)
        self.assertEqual((share / "icons/hicolor/128x128/apps/my-game.png").read_bytes(),
                         icon.read_bytes())
        self.assertNotIn("Icon", identity.desktop_entry("My Game", "my-game", "A world.", None))


if __name__ == "__main__":
    unittest.main()
