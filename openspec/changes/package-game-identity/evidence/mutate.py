# SPDX-License-Identifier: MIT
"""Puts each fault this change guards against into the tree, and names the first tests that notice it.

    python3 openspec/changes/package-game-identity/evidence/mutate.py [part of a fault's name]

From the repository root, with `build/dev` configured and the editor built. Every file is put back as it was.
"""

import re
import subprocess
import sys
from pathlib import Path

IDENTITY = "tools/ship/identity.py"
PACKAGE = "tools/ship/package.py"
MANIFEST = "tools/ship/src/manifest.cpp"
LAUNCH = "tools/ship/src/launch.cpp"
HOST = "samples/play/play_host.cpp"
MAIN = "samples/17-authored-world/main.cpp"
EDIT = "editor/crates/cy-editor-json/src/edit.rs"
SERVICE = "editor/crates/cy-editor-services/src/project_identity.rs"
SETTINGS = "editor/crates/cy-editor-services/src/settings.rs"

FAULTS = [
    ("a name is not checked", IDENTITY, '    problems = {"name": name_problem,', '    problems = {"name": lambda _: None,'),
    ("a device's name is taken", IDENTITY, "    if DEVICES.fullmatch(name):", "    if DEVICES.fullmatch(name + '?'):"),
    ("the validated shape is not read", IDENTITY, 'document.get("project", document)', "document"),
    ("an icon of any shape is taken", IDENTITY, "    if width != height or width not in ICON_SIZES:", "    if width == 0:"),
    ("an icon outside the project is taken", IDENTITY, '    if path.is_absolute() or ".." in path.parts or', "    if"),
    ("the menu entry has no icon", IDENTITY, '        lines.insert(5, f"Icon={executable}")', "        pass"),
    ("the archive keeps the engine's version", PACKAGE, "-{game.version or build.version}-", "-{build.version}-"),
    ("the program keeps the sample's name", PACKAGE, "executable=identity.program_name(own.name)", "executable=game.executable"),
    ("the icon is not decoded when packaging", PACKAGE, '    run([cook, "--icon", icon])\n', ""),
    ("the icon is not packaged", PACKAGE, "        if game.icon is not None:\n            stage_icon", "        if game.icon is None:\n            stage_icon"),
    ("the package does not say its folder", PACKAGE, '"--application", game.application, ', ""),
    ("the folder's name is not checked", MANIFEST, 'if (keyword == "application" &&', 'if (keyword == "applications" &&'),
    ("the folder is the sample's", LAUNCH, "        out.application_ = manifest.application;\n", ""),
    ("the window has the sample's title", MAIN, "    options.title = launch.title(options.title);\n", ""),
    ("the window has no icon", MAIN, "    options.icon = icon.image();\n", ""),
    ("the window is not given its icon", HOST, "platform.display.set_window_icon(platform.window, options.icon)", "ok()"),
    ("a refused window icon is not told", HOST, 'taken ? "" : taken.error().message', '""'),
    ("removing a member leaves its comma", EDIT, "(members[before].end, members[index].end)", "(members[index].key_at, members[index].end)"),
    ("a member is added at the top of the validated shape", SERVICE, 'inner @ Json::Object(_) => (inner, &["project"]),', "inner @ Json::Object(_) => (inner, &[]),"),
    ("the editor does not check a name", SERVICE, '        "project.name" => name_problem(value),', '        "project.name" => None,'),
    ("the editor does not write the manifest", SERVICE, "        write(project, member, Some(text))?;\n", ""),
    ("the editor does not read the manifest", SERVICE, "Some(value) if !value.is_empty() => {", "Some(value) if value == \"\\0\" => {"),
    ("any connection may name the project", SETTINGS, "    crate::authoring::within_scope(context, crate::ProjectService::MANIFEST)", "    Ok(())"),
    ("a platform is given a name", SETTINGS, "    if platform.is_some() {\n        return Err(Problem::new(\n            format!(\"change {key} for one", "    if false {\n        return Err(Problem::new(\n            format!(\"change {key} for one"),
]
TARGETS = ["cy_test_integration_ship_manifest", "cy_test_integration_play_host_without_vulkan", "cy_ship_tool", "cy_sample_authored-world"]
#: The quick ones first: a level is packaged and played only for what they did not notice.
CTEST = ["project_identity$|ship_manifest$|play_host_without_vulkan$", "smoke.playable_world$", "smoke.playable_world_faults$"]


def rust() -> tuple[str, list[str]]:
    said = subprocess.run(["cargo", "test", "-j", "3", "--offline", "--lib", "--no-fail-fast", "-p", "cy-editor-json",
                           "-p", "cy-editor-services", "--target-dir", "../build/editor"],
                          cwd="editor", capture_output=True, text=True, check=False)
    text = said.stdout + said.stderr
    return text, sorted(set(re.findall(r"^test (\S+) \.\.\. FAILED", text, re.MULTILINE)))


def packaged() -> tuple[str, list[str]]:
    built = subprocess.run(["cmake", "--build", "build/dev", "-j", "3", "--target", *TARGETS],
                           capture_output=True, text=True, check=False)
    if built.returncode != 0:
        return "error: " + built.stdout, []
    for entries in CTEST:
        said = subprocess.run(["ctest", "--test-dir", "build/dev", "-R", entries, "--output-on-failure"],
                              capture_output=True, text=True, check=False).stdout
        cases = [case.splitlines()[0].strip() for case in said.split("TEST CASE:")[1:] if "ERROR:" in case]
        cases += re.findall(r"^(?:FAIL|ERROR): (\w+)", said, re.MULTILINE)
        cases += [f"smoke: {line[:110]}" for line in re.findall(r"^FAILED  (.+)", said, re.MULTILINE)]
        if cases:
            break
    return said, sorted(set(cases))


def main() -> int:
    missed = 0
    wanted = sys.argv[1] if len(sys.argv) > 1 else ""
    for what, path, old, new in FAULTS:
        if wanted not in what:
            continue
        file = Path(path)
        good = file.read_text(encoding="utf-8")
        if old not in good:
            print(f"STALE     {what}")
            missed += 1
            continue
        file.write_text(good.replace(old, new, 1), encoding="utf-8")
        try:
            text, tests = rust() if path.endswith(".rs") else packaged()
        finally:
            file.write_text(good, encoding="utf-8")
        if not tests:
            missed += 1
            broken = re.search(r"^.*error.*", text, re.MULTILINE)
            print(f"MISSED    {what}{'  (' + broken[0] + ')' if broken else ''}")
        else:
            print(f"noticed   {what}")
            for test in tests:
                print(f"            {test}")
        sys.stdout.flush()
    return 1 if missed else 0


if __name__ == "__main__":
    sys.exit(main())
