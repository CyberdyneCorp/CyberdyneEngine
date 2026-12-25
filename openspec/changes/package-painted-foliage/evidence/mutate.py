#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Mutation driver for packaged painted foliage.

Each mutation replaces one exact snippet, runs the named tests, and restores the file. One that no test
notices is written as SURVIVED and makes the driver exit non-zero. Output: falsification.txt.

Run: python3 openspec/changes/package-painted-foliage/evidence/mutate.py
Needs a built `build/dev` and `just build-editor`.
"""
import pathlib
import re
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[3]
PLANTS = "src/foliage/src/painting_store.cpp"
GROUND = "src/terrain/src/region_store.cpp"
SAMPLE = "samples/17-authored-world/"
EXPORT = "editor/crates/cy-editor-services/src/world_export.rs"

STORED_PLANTS = "cy_test_integration_foliage_painting"
STORED_GROUND = "cy_test_integration_terrain_authoring"
COOKED = "samples/17-authored-world/cy_test_integration_authored_world"
PIPELINES = "samples/play/cy_test_integration_play_pipeline_store"
EXPORTED = ["-p", "cy-editor-services", "--lib", "world_export"]
SCRIPTED = ["-p", "cy-editor-app", "script"]
RELEASED = ("tools/release/test_release.py",)
END_TO_END = ("tools/ship/test_packaged_world.py", "--build-dir", "build/dev", "--profile", "dev")

MUTATIONS = [
    ("a stored plant loses its turn", PLANTS,
     "writer.put_u16(plant.yaw)", "writer.put_u16(0)", STORED_PLANTS),
    ("a species nothing grew of is stored", PLANTS,
     "const bool grew = painted.counts()[index].grown > 0;", "const bool grew = true;",
     STORED_PLANTS),
    ("a plant of no listed species is read", PLANTS,
     "plant.species_slot >= species.size() ||", "false ||", STORED_PLANTS),
    ("bytes after the last cluster are read past", PLANTS,
     "if (!reader.complete()) {", "if (reader.failed()) {", STORED_PLANTS),
    ("stored ground of another version is read", GROUND,
     "reader.take_u32() != kStoredRegionVersion", "reader.take_u32() == 0", STORED_GROUND),
    ("a package's entries are not checked as they are read", SAMPLE + "world_package.cpp",
     "options.verify_on_read = true;", "options.verify_on_read = false;", COOKED),
    ("a file beside the package is not compared with its hash", SAMPLE + "world_package.cpp",
     "bytes.size() != size || assets::content_hash(bytes.data(), bytes.size()) != expected",
     "bytes.size() != size", COOKED),
    ("a graph material is packaged", SAMPLE + "world_cook.cpp",
     'return reference.ends_with(".cygraph")', 'return reference.ends_with(".none")', COOKED),
    ("a plant with no model is packaged", SAMPLE + "world_cook.cpp",
     "known.find(key.c_str()) == nullptr", "false", COOKED),
    ("a reference may leave the project", SAMPLE + "world_cook.cpp",
     "if (!stays_inside(to)) {", "if (to.empty()) {", COOKED),
    ("the cook writes among somebody's files", SAMPLE + "world_cook.cpp",
     "if (failed || !files::is_empty(out, failed)) {", "if (failed) {", COOKED),
    ("the game reads the world under a path of its own", SAMPLE + "world_package.cpp",
     "ser::read_world(source.text, source.path, out)",
     'ser::read_world(source.text, "worlds/packaged.cyworld", out)', COOKED),
    ("the weather map does not meet itself", "src/rendering/sky/src/clouds.cpp",
     "return across > 0.0F ?", "return across > 2.0F ?", "cy_test_unit_render_sky_clouds"),
    ("compiled pipelines are written over the ones kept", "samples/play/pipeline_store.cpp",
     'path + ".writing"', "path", PIPELINES),
    ("the foliage and the ground change places in the export", EXPORT,
     "    writer.bytes(&ground);\n    writer.bytes(&foliage?);",
     "    writer.bytes(&foliage?);\n    writer.bytes(&ground);", EXPORTED),
    ("a world with two terrains exports one of them", EXPORT,
     "[terrain] => Ok(*terrain),", "[terrain, ..] => Ok(*terrain),", EXPORTED),
    ("a script's values stay text", "editor/crates/cy-editor-app/src/script.rs",
     "read = read.with(parameter.name.clone(), value);", "let _ = value;", SCRIPTED),
    ("a released editor has no list of plants", "tools/release/release.py",
     'Path("content") / "vegetation" / "plants.txt",', "*(),", RELEASED),
    ("the game holds a plant the editor did not place", SAMPLE + "main.cpp",
     "loaded.foliage.painted, loaded.foliage.keys.span());\n    std::printf",
     "loaded.foliage.painted, loaded.foliage.keys.span()) + \"fir\\n\";\n    std::printf",
     END_TO_END),
]


def run(command):
    child = subprocess.run(command, cwd=ROOT, capture_output=True, text=True)
    return child.returncode, child.stdout + child.stderr


def noticed(suite):
    if isinstance(suite, tuple):
        code, text = run(["cmake", "--build", "build/dev", "-j", "8", "--target",
                          "cy_sample_authored-world", "cy_world_cook"])
        if code:
            return "BUILD FAILED\n" + text[-800:]
        code, text = run([sys.executable, *suite])
        said = re.findall(r"^(?:FAILED  |AssertionError: )(.*)", text, re.M)
        return (said or ["exit " + str(code)])[:1] if code else []
    if isinstance(suite, str):
        code, text = run(["cmake", "--build", "build/dev", "-j", "8", "--target", suite.rsplit("/", 1)[-1]])
        if code:
            return "BUILD FAILED\n" + text[-800:]
        code, text = run([f"build/dev/{suite}"])
        return sorted(set(re.findall(r"TEST CASE: +(.*)", text))) if code else []
    code, text = run(["cargo", "test", "-j", "8", "--manifest-path", "editor/Cargo.toml", *suite])
    if "could not compile" in text:
        return "BUILD FAILED\n" + text[-800:]
    return re.findall(r"^test (\S+) \.\.\. FAILED", text, re.M) if code else []


def main():
    lines, bad = [], False
    for name, file, before, after, suite in MUTATIONS:
        path = ROOT / file
        original = path.read_text()
        assert original.count(before) == 1, (name, original.count(before))
        try:
            path.write_text(original.replace(before, after))
            found = noticed(suite)
        finally:
            path.write_text(original)
        if isinstance(found, str) or not found:
            bad = True
            lines.append(f"{'SURVIVED' if not found else found}  {name}")
        else:
            lines.append(f"noticed   {name}\n" + "".join(f"            {test}\n" for test in found))
        print(lines[-1], flush=True)
    (HERE / "falsification.txt").write_text("\n".join(lines) + "\n")
    return bad


if __name__ == "__main__":
    sys.exit(main())
