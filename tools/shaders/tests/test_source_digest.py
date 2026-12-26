#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""The digest of what a scene material compiles from: it changes with each of its inputs, and with
nothing else, and the build is told which files it read."""

from __future__ import annotations

import pathlib
import shutil
import sys
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))

import source_digest  # noqa: E402

ROOT = source_digest.ROOT


class SourceDigest(unittest.TestCase):
    def setUp(self) -> None:
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.root = pathlib.Path(scratch.name)
        for path in [ROOT / source_digest.MANIFEST, *source_digest.sources(ROOT)]:
            copy = self.root / path.relative_to(ROOT)
            copy.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(path, copy)
        self.before = source_digest.digest(self.root)

    def changes(self, name: str, old: str, new: str) -> bool:
        path = self.root / name
        text = path.read_text(encoding="utf-8")
        self.assertIn(old, text)
        path.write_text(text.replace(old, new, 1), encoding="utf-8")
        changed = source_digest.digest(self.root) != self.before
        path.write_text(text, encoding="utf-8")
        self.assertEqual(source_digest.digest(self.root), self.before)
        return changed

    def test_two_copies_of_one_tree_agree(self) -> None:
        self.assertEqual(self.before, source_digest.digest(ROOT))

    def test_every_kind_of_input_counts(self) -> None:
        for name, text in (("src/rendering/shaders/cy/frame.slang", "import cy.brdf;"),
                           ("src/rendering/material/src/emit.cpp", "#include"),
                           ("src/graph/material/src/lower_material.cpp", "#include"),
                           ("src/backends/shader/slang/src/slang_compiler.cpp", "#include"),
                           ("samples/05b-editor-window/runtime/material_runtime.cpp",
                            "import cy.frame;"),
                           ("samples/05b-editor-window/runtime/stored_program.h",
                            "kStoredProgramVersion = ")):
            with self.subTest(name):
                self.assertTrue((self.root / name).is_file(), f"{name} is not read")
                self.assertTrue(self.changes(name, text, text + " "))

    def test_the_pinned_compiler_counts_and_no_other_dependency(self) -> None:
        self.assertTrue(self.changes("deps/manifest.toml", 'name = "slang"\nversion = "',
                                     'name = "slang"\nversion = "9'))
        self.assertFalse(self.changes("deps/manifest.toml", 'name = "jolt"\nversion = "',
                                      'name = "jolt"\nversion = "9'))

    def test_a_module_added_or_renamed_counts(self) -> None:
        added = self.root / "src/rendering/shaders/cy/added.slang"
        added.write_text("", encoding="utf-8")
        self.assertNotEqual(source_digest.digest(self.root), self.before)
        first = source_digest.digest(self.root)
        added.rename(added.with_name("renamed.slang"))
        self.assertNotEqual(source_digest.digest(self.root), first)

    def test_a_pattern_that_finds_nothing_is_refused(self) -> None:
        shutil.rmtree(self.root / "src/rendering/material/src")
        with self.assertRaises(SystemExit):
            source_digest.digest(self.root)

    def test_every_module_an_import_can_reach_is_read(self) -> None:
        modules = set((ROOT / "src/rendering/shaders").rglob("*.slang"))
        self.assertTrue(modules)
        self.assertLessEqual(modules, set(source_digest.sources(ROOT)))

    def test_the_build_is_told_every_file_and_directory(self) -> None:
        target, told = source_digest.depfile(pathlib.Path("out.h"), self.root).split(":", 1)
        self.assertEqual(target, "out.h")
        read = set(told.replace("\\\n", " ").split())
        for path in source_digest.sources(self.root):
            self.assertIn(str(path), read)
            self.assertIn(str(path.parent), read)


if __name__ == "__main__":
    unittest.main()
