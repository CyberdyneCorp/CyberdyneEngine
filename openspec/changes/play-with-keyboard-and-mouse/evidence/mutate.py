# SPDX-License-Identifier: MIT
"""Puts each fault this change guards against into the tree, and names the tests that notice it.

    python3 openspec/changes/play-with-keyboard-and-mouse/evidence/mutate.py [part of a fault's name]

From the repository root, with `build/dev` configured. Every file is put back as it was.
"""

import re
import subprocess
import sys
from pathlib import Path

REMOTE = "src/game_backend/play/src/remote_input.cpp"
SCRIPTS = "samples/05b-editor-window/runtime/script_runtime.cpp"
BRIDGE = "src/runtime/editor_bridge/src/bridge.cpp"
MESSAGE = "editor/crates/cy-editor-protocol/src/message.rs"
GAME = "editor/crates/cy-editor-viewport/src/game_input.rs"
CAPTURE = "editor/crates/cy-editor-shell/src/game_capture.rs"
APP = "editor/crates/cy-editor-shell/src/app.rs"
LINK = "editor/crates/cy-editor-services/src/play_input.rs"

FAULTS = [
    ("the editor's mouse is upside down", GAME, "self.add(MOVE_Y, -down);", "self.add(MOVE_Y, down);"),
    ("the editor sends another schema", GAME, "GAME_INPUT_SCHEMA: u32 = 1", "GAME_INPUT_SCHEMA: u32 = 2"),
    ("a repeat is sent as a press", GAME, "if changed {", "if changed || down {"),
    ("losing the input releases nothing", GAME, "self.letting_go = true;", ""),
    ("input is sent without a click", GAME,
     "        if !self.captured {\n            return;\n        }\n        let changed", "        let changed"),
    ("the message goes out under another tag", MESSAGE, "21", "22"),
    ("the runtime does not know the message", BRIDGE,
     "        case static_cast<u8>(EditorMessage::PlayInput):", "        case 255U:"),
    ("the interface also sees the game's keys", CAPTURE,
     "            self.input.press(control, true);\n        }\n        false",
     "            self.input.press(control, true);\n        }\n        true"),
    ("a key still held after Escape reaches the interface", CAPTURE,
     "return !self.keys.contains(&physical);", "return true;"),
    ("a key still held after Escape types", CAPTURE, "!self.active() && !self.drop_text", "!self.active()"),
    ("Escape is an ordinary key", CAPTURE, "if key == egui::Key::Escape {", "if false {"),
    ("another window does not take the input", CAPTURE, "        if !raw.focused {", "        if false {"),
    ("the cursor is not given back", CAPTURE,
     "        if held == self.cursor_held {", "        if held == self.cursor_held || !held {"),
    ("a palette or a stopped game leaves the input taken", CAPTURE,
     "if blocked || view == GameView::Unavailable {", "if false {"),
    ("a dead runtime keeps the input", APP, "                self.inputs.game.end();", ""),
    ("a refusal is not heard", LINK, "        self.refused = true;", ""),
    ("the window does not filter its events", APP, "        self.inputs.game.filter(raw);", "        let _ = raw;"),
    ("the runtime takes any schema", REMOTE, "if (schema_version != kRemoteInputSchema) {", "if (false) {"),
    ("a refused batch leaves its keys held", REMOTE,
     "        release(now);\n        return decoded;", "        return decoded;"),
    ("letting go releases nothing", REMOTE, "    if (!focused) {", "    if (false) {"),
    ("a key held at Stop is down in the next session", SCRIPTS,
     "        remote_.release(now_);\n        input_.resolve_tick(input_.tick(), now_, 0.0F);\n", ""),
]
TARGETS = ["cy_editor_window_runtime", "cy_test_integration_authored_play",
           "cy_test_integration_editor_window_play_input", "cy_test_unit_editor_bridge"]
CTEST = "integration.authored_play$|editor_window_play_input$|unit.editor_bridge$"
CRATES = ["protocol", "viewport", "services", "shell"]


def rust() -> tuple[str, list[str]]:
    crates = [part for name in CRATES for part in ("-p", f"cy-editor-{name}")]
    said = subprocess.run(["cargo", "test", "-j", "8", "--lib", "--no-fail-fast", *crates],
                          cwd="editor", capture_output=True, text=True, check=False)
    text = said.stdout + said.stderr
    return text, sorted(set(re.findall(r"^test (\S+) \.\.\. FAILED", text, re.MULTILINE)))


def engine() -> tuple[str, list[str]]:
    built = subprocess.run(["cmake", "--build", "build/dev", "-j", "10", "--target", *TARGETS],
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
