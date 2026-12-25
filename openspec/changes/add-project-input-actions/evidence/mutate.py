# SPDX-License-Identifier: MIT
"""Puts each fault this change guards against into the tree, and names the tests that notice it.

    python3 openspec/changes/add-project-input-actions/evidence/mutate.py [part of a fault's name]

From the repository root, with `build/dev` configured. Every file is put back as it was.
"""

import re
import subprocess
import sys
from pathlib import Path

NAMES = "src/servers/input/src/types.cpp"
KEYS = "src/servers/input/include/cy/servers/input/types.h"
COOK = "tools/import/src/input_map.cpp"
READER = "tools/import/src/project_input.cpp"
GAMEPLAY = "src/game_backend/play/src/gameplay_input.cpp"
SCRIPTS = "samples/05b-editor-window/runtime/script_runtime.cpp"
PACKAGE = "samples/17-authored-world/world_cook.cpp"
START = "editor/crates/cy-editor-services/src/input_map/default.cyinput"
MAP = "editor/crates/cy-editor-services/src/input_map.rs"
COMMANDS = "editor/crates/cy-editor-services/src/input_commands.rs"
EDITOR = "editor/crates/cy-editor-services/src/editor.rs"
BUILTIN = "editor/crates/cy-editor-services/src/builtin.rs"
CAPTURE = "editor/crates/cy-editor-shell/src/game_capture.rs"
BIND = "editor/crates/cy-editor-shell/src/key_bind.rs"
PANEL = "editor/crates/cy-editor-shell/src/panels/input_actions.rs"
APP = "editor/crates/cy-editor-shell/src/app.rs"

FAULTS = [
    ("a function key has no name", NAMES, '    {"f7", static_cast<u16>(Key::F7)},\n', ""),
    ("the digits are renumbered", KEYS, "Num0 = 40", "Num0 = 45"),
    ("an infinite number is taken", COOK, " && std::isfinite(out)", ""),
    ("an unbound binding is refused at the end", COOK, "state.binding_lines[unbound]",
     "static_cast<u32>(lines.size())"),
    ("a manifest elsewhere is read", READER, "if (!is_file_name(*name)) {", "if (!is_file_name(*name) && project.empty()) {"),
    ("a refused file does not say its line", READER, "        detail = at_line(kProjectInput, line);\n        return cooked;",
     "        return cooked;"),
    ("tables that cannot be read become the seven", GAMEPLAY, "    own_ = !cooked.empty();",
     "    own_ = cooked.size() > 8;"),
    ("Play does not read the project's file", SCRIPTS, "    Status ready = import::cook_project_input(project_, cooked, detail);",
     "    Status ready = ok();"),
    ("Play falls back when the file is bad", SCRIPTS,
     "    ready = ready ? game_backend::start_gameplay_input(input_, *allocator_, cooked.span()) : ready;",
     "    ready = game_backend::start_gameplay_input(input_, *allocator_, cooked.span());"),
    ("Play does not say which file", SCRIPTS, "        input_refused_ += ready.error().message;",
     "        input_refused_.clear();"),
    ("the package leaves the input out", PACKAGE, "    beside.emplace_back(kInputName);",
     "    static_cast<void>(beside);"),
    ("the package takes a bad file", PACKAGE, "        !read || cooked.empty()) {\n        return read;",
     "        !read || cooked.empty()) {\n        return cy::ok();"),
    ("the starting map has another key", START, "control keyboard/space", "control keyboard/enter"),
    ("the editor takes a leading plus", MAP, "    if text.starts_with('+') {", "    if false {"),
    ("the editor splits words on other blanks", MAP, ".split([' ', '\\t', '\\r'])", ".split(char::is_whitespace)"),
    ("a new action reuses a number", MAP, "        self.next += 1;\n", ""),
    ("a removed action's number is forgotten", MAP, 'if entry.removed { "removed" }', 'if entry.removed { "#" }'),
    ("a rename leaves the bindings behind", MAP,
     "        named.extend(self.bindings_of(from).map(|(_, binding)| binding.line));\n", ""),
    ("the host's controls can be bound", MAP,
     "    reserved(control).map_or(Ok(()), |why| Err(Problem::new(what, why)))", "    Ok(())"),
    ("clicking a stick reads as pushing it", MAP, "{device} {words} click", "{device} {words}"),
    ("a control does not say its device", MAP, '        _ => capital(&format!("{device} {words}")),', "        _ => capital(&words),"),
    ("a shared control is not shown", MAP, "} else if actions.len() > 1 {", "} else if actions.len() > 2 {"),
    ("a rebound button keeps its scheme", MAP, "        if scheme != was {\n", "        if false {\n"),
    ("only the map is saved", COMMANDS, "        (files.manifest_path, Some(files.manifest)),\n", ""),
    ("undo does not restore the files", BUILTIN, "vfx_documents.into_iter().chain(input_files)",
     "vfx_documents.into_iter().chain(input_files.into_iter().take(0))"),
    ("undo restores one file", EDITOR,
     "            for ((reference, after), (_, before)) in files.iter().zip(&prior) {",
     "            for ((reference, after), (_, before)) in files.iter().zip(&prior).take(1) {"),
    ("the window sends no digits", CAPTURE, '        Key::Num4 => "keyboard/4",\n', ""),
    ("the interface also sees the bound key", BIND, "                !taken\n", "                true\n"),
    ("the bound key's repeats reach the interface", BIND,
     "        if repeat && self.held.contains(&key) {", "        if false {"),
    ("Escape does not cancel", BIND, "        if key == egui::Key::Escape {", "        if false {"),
    ("a hidden panel goes on waiting", BIND, "if blocked || !std::mem::take(&mut self.drawn) {", "if blocked {"),
    ("one key is bound twice", BIND, "Some(control) if self.pressed.contains(&control) => {",
     "Some(control) if self.pressed.len() > 9 && self.pressed.contains(&control) => {"),
    ("the window does not listen for the key", APP, "        self.inputs.input_actions.keys.filter(raw);\n", ""),
    ("the panel hides what two actions share", PANEL, "    diagnostics_area(ui, panels.shell, &said);\n    waiting(",
     "    waiting("),
    ("the panel drops the pressed key", PANEL, "            finish_keys(panels);\n", ""),
    ("the panel asks for keys in another order", PANEL, '(_, 0) => "left",', '(_, 0) => "right",'),
    ("the panel does not name the bad line", PANEL, '"{}. Play and packaging refuse it too.", problem.because',
     '"{}. Play and packaging refuse it too.", problem.what'),
]
TARGETS = ["cy_test_unit_input_actions", "cy_test_integration_import_input",
           "cy_test_integration_authored_play", "cy_test_integration_authored_world",
           "cy_test_integration_editor_window_play_input"]
CTEST = "unit.input_actions$|import_input$|authored_play$|authored_world$|editor_window_play_input$"
CRATES = ["services", "shell"]


def rust() -> tuple[str, list[str]]:
    crates = [part for name in CRATES for part in ("-p", f"cy-editor-{name}")]
    said = subprocess.run(["cargo", "test", "-j", "4", "--lib", "--test", "new_panels_are_accessible", "--no-fail-fast", *crates],
                          cwd="editor", capture_output=True, text=True, check=False)
    text = said.stdout + said.stderr
    return text, sorted(set(re.findall(r"^test (\S+) \.\.\. FAILED", text, re.MULTILINE)))


def engine() -> tuple[str, list[str]]:
    built = subprocess.run(["cmake", "--build", "build/dev", "-j", "4", "--target", *TARGETS],
                           capture_output=True, text=True, check=False)
    if built.returncode != 0:
        return "error: " + built.stdout, []
    said = subprocess.run(["ctest", "--test-dir", "build/dev", "-E", "smoke", "-R", CTEST,
                           "--output-on-failure"], capture_output=True, text=True, check=False)
    # The cases with an error under them: one that only prints a message has a header too.
    cases = said.stdout.split("TEST CASE:")[1:]
    return said.stdout, sorted({case.splitlines()[0].strip() for case in cases if "ERROR:" in case})


def main() -> int:
    missed = 0
    wanted = sys.argv[1] if len(sys.argv) > 1 else ""
    for what, path, old, new in FAULTS:
        if wanted not in what:
            continue
        file = Path(path)
        good = file.read_text()
        if old not in good:
            print(f"STALE     {what}")
            missed += 1
            continue
        file.write_text(good.replace(old, new, 1))
        try:
            text, tests = rust() if path.endswith(".rs") else engine()
        finally:
            file.write_text(good)
        if not tests:
            missed += 1
            broken = re.search(r"^error.*", text, re.MULTILINE)
            print(f"MISSED    {what}{'  (' + broken[0] + ')' if broken else ''}")
        else:
            print(f"noticed   {what}")
            for test in tests:
                print(f"            {test}")
        sys.stdout.flush()
    return 1 if missed else 0


if __name__ == "__main__":
    sys.exit(main())
