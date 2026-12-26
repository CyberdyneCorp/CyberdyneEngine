#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""The forbidden workflow patterns, checked over the recipes and the documentation.

`developer-workflow-and-just` lists eight patterns that SHALL NOT appear "and each SHALL be
checkable". Two are checked where their subject lives: a CI script that duplicates a recipe by
`tools/ci/check_workflows.py`, and a profile that means different things to different toolchains by
`tools/roadmap/row_evidence.py build-system-and-platforms`. This file checks the other six:

  incremental   a recipe that compares file times, which is the build system's job
  destructive   a recipe that removes more than its own scratch without `just _confirm`
  swallowed     a recipe that discards the exit status of the tool whose result it reports
  prose         a document that gives a raw build or test command line, or names no such recipe
  generated     a committed generated file whose generator no check reruns
  shared-edit   a shared workflow file carrying one contributor's path, or an override read by a
                recipe that `just env-overrides` does not report

and one rule from "The workflow is documented by itself":

  description   a recipe whose line in `just --list` is missing, or is the tail of a paragraph

`--selftest` gives every rule an input it must refuse and one it must accept: a rule that stopped
firing looks exactly like a tree with nothing wrong in it. Run through `just ci-check`.
"""

from __future__ import annotations

import argparse
import pathlib
import re
import subprocess
import sys
import tempfile
from dataclasses import dataclass, field

HEADER = re.compile(r"^@?(?P<name>[A-Za-z_][A-Za-z0-9_-]*)(?:\s[^#]*)?:(?:\s+[\w-]+)*\s*$")


@dataclass
class Recipe:
    path: str
    line: int
    name: str
    private: bool
    comments: list[str]
    body: list[tuple[int, str]] = field(default_factory=list)

    @property
    def text(self) -> str:
        return "\n".join(line for _, line in self.body)

    def commands(self) -> list[tuple[int, str]]:
        return [(number, line) for number, line in self.body
                if line.strip() and not line.lstrip().startswith("#")]


def _above(lines: list[str], header: int) -> tuple[list[str], bool]:
    """The comment block over a recipe header, oldest first, and whether it is `[private]`."""
    private = False
    index = header - 1
    while index >= 0 and lines[index].startswith("["):
        private = private or "private" in lines[index]
        index -= 1
    comments = []
    while index >= 0 and lines[index].startswith("#"):
        comments.insert(0, lines[index][1:].strip())
        index -= 1
    return comments, private


def recipes_in(path: str, text: str) -> list[Recipe]:
    lines = text.splitlines()
    found: list[Recipe] = []
    for index, line in enumerate(lines):
        if found and (line.startswith((" ", "\t")) or not line.strip()):
            found[-1].body.append((index + 1, line))
            continue
        header = HEADER.match(line)
        if header:
            comments, private = _above(lines, index)
            name = header["name"]
            found.append(Recipe(path, index + 1, name, private or name.startswith("_"), comments))
    return found


def problem(rule: str, path: str, line: int, message: str) -> str:
    return f"{path}:{line}: [{rule}] {message}"


# --- incremental ----------------------------------------------------------------------------------

FILE_TIMES = re.compile(r"\s-[no]t\s|\s-newer\b|\bstat\s+(?:-c|-f|--format)\S*\s*\S*%[YyZm]")
# A comparison of file times that decides nothing about what to build.
FILE_TIME_EXCEPTIONS = {
    "_ship-stills": "picks the pictures its own run has just written, and builds nothing",
}


def check_incremental(recipes: list[Recipe]) -> list[str]:
    return [problem("incremental", recipe.path, number,
                    f"`{recipe.name}` compares file times; the build system decides what is stale")
            for recipe in recipes if recipe.name not in FILE_TIME_EXCEPTIONS
            for number, line in recipe.commands() if FILE_TIMES.search(line)]


# --- destructive ----------------------------------------------------------------------------------

REMOVES = re.compile(r"\brm\s+(?:-[a-zA-Z]+\s+)*-[a-zA-Z]*[rR][a-zA-Z]*\s+(?P<targets>[^;|&)']*)")
IRREVERSIBLE = re.compile(r"\bgit\s+(?:clean\b|reset\s+--hard|push\b)|\bgh\s+release\s+(?:create|delete)")
VARIABLE = re.compile(r"\$\{(\w+)[^}]*\}|\$(\w+)")
# What makes a removal ask first, or refuse to run where a person would be surprised by it.
CONSENT = ("just _confirm", "((apply))", '"${GITHUB_ACTIONS:-}" != "true"')
# Where a recipe keeps what it made itself: a temporary directory, or a named directory inside a
# build tree. The tree itself is not on the list.
OWN_SCRATCH = re.compile(r"mktemp|\$\{build_dir\}/[\w{]|\$\{RUNNER_TEMP|\$\{lock_dir\}/\.")


def _own_scratch(recipe: Recipe, target: str) -> bool:
    target = target.strip('"')
    if OWN_SCRATCH.search(target):
        return True
    variable = VARIABLE.match(target)
    if not variable:
        return False
    name = variable.group(1) or variable.group(2)
    values = re.findall(rf"^\s*{name}=(.+)$", recipe.text, re.MULTILINE)
    return bool(values) and all(OWN_SCRATCH.search(value) for value in values)


def _removes_without_asking(recipe: Recipe, line: str) -> str:
    """What this line removes beyond the recipe's own scratch, or "" when it removes nothing."""
    removed = REMOVES.search(line)
    targets = removed["targets"].split() if removed else []
    strangers = [target for target in targets
                 if target != "--" and not _own_scratch(recipe, target)]
    if strangers:
        return f"removes {', '.join(strangers)}"
    return "publishes or rewrites something" if IRREVERSIBLE.search(line) else ""


def check_destructive(recipes: list[Recipe]) -> list[str]:
    problems = []
    for recipe in recipes:
        # A `ci-` recipe provisions or tears down a hosted runner and is not for interactive use.
        if recipe.name.startswith("ci-") or any(consent in recipe.text for consent in CONSENT):
            continue
        found = [(number, _removes_without_asking(recipe, line))
                 for number, line in recipe.commands()]
        problems += [problem("destructive", recipe.path, number,
                             f"`{recipe.name}` {what} without `just _confirm`")
                     for number, what in found if what]
    return problems


# --- swallowed ------------------------------------------------------------------------------------

RESULT_TOOLS = (r"(?:cmake|ctest|cargo|ninja|just|swift|openspec|clang-tidy|clang-format|"
                r"python3\s+(?:tools|samples|bindings)/\S+)")
DISCARDED = re.compile(rf"(?:^|[;&(]\s*|\s){RESULT_TOOLS}\b[^#]*\|\|\s*(?:true\b|:(?:\s|$)|echo\b)")
STRICT = re.compile(r"^\s*set -euo pipefail\s*$")


def check_swallowed(recipes: list[Recipe]) -> list[str]:
    problems = []
    for recipe in recipes:
        commands = recipe.commands()
        shebang = next((line for _, line in recipe.body if line.strip()), "").strip()
        if shebang.startswith("#!") and shebang.endswith("bash"):
            if not commands or not STRICT.match(commands[0][1]):
                problems.append(problem("swallowed", recipe.path, recipe.line,
                                        f"`{recipe.name}` does not begin `set -euo pipefail`, so it "
                                        "continues past a tool that failed"))
        elif commands and re.match(r"\s+@?-", commands[0][1]):
            problems.append(problem("swallowed", recipe.path, commands[0][0],
                                    f"`{recipe.name}` starts a command with `-`, which tells just "
                                    "to ignore its failure"))
        problems += [problem("swallowed", recipe.path, number,
                             f"`{recipe.name}` discards the exit status of the tool it invokes")
                     for number, line in commands if DISCARDED.search(line)]
    return problems


# --- description ----------------------------------------------------------------------------------


def check_description(recipes: list[Recipe]) -> list[str]:
    """`just --list` prints the LAST comment line over a recipe, whatever it says."""
    problems = []
    for recipe in recipes:
        if recipe.private:
            continue
        shown = recipe.comments[-1] if recipe.comments else ""
        before = recipe.comments[-2] if len(recipe.comments) > 1 else ""
        if not shown:
            problems.append(problem("description", recipe.path, recipe.line,
                                    f"`{recipe.name}` has no description in `just --list`"))
        elif not re.match(r"[A-Z0-9`]", shown) or (before and before[-1] not in ".!?:"):
            problems.append(problem("description", recipe.path, recipe.line,
                                    f"`just --list` describes `{recipe.name}` as {shown!r}, which is "
                                    "the tail of a paragraph; end the comment with one line that "
                                    "stands alone, after a blank `#`"))
    return problems


# --- prose ----------------------------------------------------------------------------------------

RAW_COMMAND = re.compile(r"^\s*(?P<prompt>\$ )?(?:[A-Z_]+=\S+ )*"
                         r"(?P<tool>ctest|cmake|cargo)\s+(?P<rest>\S.*)$")
RAW_ARGUMENTS = {
    "ctest": re.compile(r"-|<"),
    "cmake": re.compile(r"--build|--preset|-S|-B"),
    "cargo": re.compile(r"build|test|run|clippy|fmt"),
}
NAMED_RECIPE = re.compile(r"`just ([a-z][a-z0-9]*(?:-[a-z0-9]+)+)(?![a-z0-9-]*[<*{])")
# Every exception says why, and an exception whose line is gone is reported.
RAW_EXCEPTIONS = {
    ("CONTRIBUTING.md", "cmake --preset dev"):
        "the supported way to build without just, which the same specification requires",
    ("CONTRIBUTING.md", "cmake --build --preset dev"): "the same",
    ("samples/17-authored-world/README.md",
     'ctest -R "authored_world|packaged_world|playable_world"'):
        "to be replaced by `just test-named` with that sample's next change",
}


def _is_transcript(lines: list[str], index: int) -> bool:
    """A `$ ` line followed by its output is the record of a run, not an instruction."""
    following = lines[index + 1] if index + 1 < len(lines) else ""
    return bool(following.strip()) and not following.lstrip().startswith(("```", "$ "))


def _gives_raw_command(path: str, lines: list[str], index: int) -> bool:
    raw = RAW_COMMAND.match(lines[index])
    if not raw or not RAW_ARGUMENTS[raw["tool"]].match(raw["rest"]):
        return False
    if any(document == path and lines[index].strip().startswith(command)
           for document, command in RAW_EXCEPTIONS):
        return False
    return not (raw["prompt"] and _is_transcript(lines, index))


def _check_document(path: str, lines: list[str], recipe_names: set[str]) -> list[str]:
    problems = []
    for index, line in enumerate(lines):
        if _gives_raw_command(path, lines, index):
            problems.append(problem("prose", path, index + 1,
                                    f"gives `{line.strip()[:60]}` instead of naming a recipe"))
        problems += [problem("prose", path, index + 1, f"names `just {name}`, which does not exist")
                     for name in NAMED_RECIPE.findall(line) if name not in recipe_names]
    return problems


def check_prose(documents: dict[str, str], recipe_names: set[str]) -> list[str]:
    return [found for path, text in documents.items()
            for found in _check_document(path, text.splitlines(), recipe_names)]


# --- generated ------------------------------------------------------------------------------------

DO_NOT_EDIT = re.compile(r"(?i)do not (?:hand-)?edit")
GENERATED_BY = re.compile(r"(?is)generated by[\s/#*`]*(?:python3\s+)?"
                          r"(?P<by>just [a-z][a-z-]+|(?:tools|src|samples)/[\w./-]+\.py)")
# Generator -> the file and the text of the check that reruns it.
REPRODUCED_BY = {
    "tools/deps/attribution.py": ("just/maintenance.just", "tools/deps/attribution.py --check"),
    "tools/gen/reflect_gen.py": ("just/generate.just", "tools/gen/reflect_gen.py"),
    "tools/gen/rust/sdk_gen.py": ("just/generate.just", "sdk_gen.py"),
    "tools/detmath/gen_coefficients.py": ("just/generate.just", "just generate-detmath --check"),
    "tools/detmath/gen_oracle.py": ("just/generate.just", "just generate-detmath --check"),
    "tools/detmath/gen_vectors.py": ("just/generate.just", "just generate-detmath --check"),
    "tools/shaders/embed_compute.py": ("just/quality.just", "tools/shaders/embedded_headers.py"),
    "src/ui/text/tools/make_builtin_font.py":
        ("just/generate.just", "make_builtin_font.py --check"),
    "just roadmap-debts": ("tools/roadmap/roadmap.py", "debts"),
    "just roadmap-one-zero": ("tools/roadmap/one_zero.py", "record"),
    "just roadmap-falsify": ("just/roadmap.just", "falsify.py"),
}


def check_generated(headers: dict[str, str], read) -> list[str]:
    problems = []
    for path, text in headers.items():
        generated = GENERATED_BY.search(text)
        if not generated or not DO_NOT_EDIT.search(text):
            continue
        generator = generated["by"]
        # Every embedded shader header is regenerated by one check, which itself fails on a header
        # that no group of its table names.
        if path.endswith(("_spirv.h", "_msl.h", "_dxil.h")):
            generator = "tools/shaders/embed_compute.py"
        where, needle = REPRODUCED_BY.get(generator, ("", ""))
        if not where:
            problems.append(problem("generated", path, 1,
                                    f"is generated by `{generator}`, and no check regenerates it"))
        elif needle not in read(where):
            problems.append(problem("generated", path, 1,
                                    f"is generated by `{generator}`, whose check is gone from {where}"))
    return problems


# --- shared-edit ----------------------------------------------------------------------------------

HOME_PATH = re.compile(r"(?<![\w$}])(?:/home/(?!runner\b)[a-z][\w.-]*/|/Users/(?!runner\b)[A-Za-z]\w*/|"
                       r"[A-Z]:\\+Users\\+\w+)")


def check_shared_edit(shared: dict[str, str], documented: list[str], reported: list[str],
                      settings: list[str]) -> list[str]:
    problems = [problem("shared-edit", path, number,
                        "carries a path under one contributor's home; it belongs in .just.local")
                for path, text in shared.items()
                for number, line in enumerate(text.splitlines(), 1) if HOME_PATH.search(line)]
    known = set(documented)
    for name in sorted((known | set(settings)) - set(reported)):
        problems.append(f"justfile: [shared-edit] {name} can be set in .just.local and "
                        "`_overrides` does not report it when it is in effect")
    for name in sorted(set(reported) - known):
        problems.append(f"just/env.just: [shared-edit] `env-overrides` does not document {name}")
    return problems


def _override_tables(recipes: list[Recipe]) -> tuple[list[str], list[str], list[str]]:
    """What `env-overrides` documents, `_overrides` reports, and `.just.local`'s template offers."""
    bodies = {recipe.name: recipe.text for recipe in recipes}
    documented = re.findall(r"^\s+(CY_\w+)\s+'", bodies.get("env-overrides", ""), re.MULTILINE)
    loop = re.search(r"for name in (.*?);", bodies.get("_overrides", ""), re.DOTALL)
    reported = re.findall(r"CY_\w+", loop.group(1)) if loop else []
    settings = re.findall(r"^\s*# (CY_\w+)=", bodies.get("env-bootstrap", ""), re.MULTILINE)
    return documented, reported, settings


# --- The tree -------------------------------------------------------------------------------------

EVIDENCE = re.compile(r"^(?:openspec/|\.claude/|\.codex/|docs/roadmap/)")


def tracked(root: pathlib.Path) -> list[str]:
    """The tracked files, or every file in a copy of the tree with no repository around it, which is
    what `tools/roadmap/falsify.py` runs a criterion in."""
    listed = subprocess.run(["git", "ls-files"], cwd=root, capture_output=True, text=True,
                            check=False)
    if listed.returncode != 0:
        return sorted(path.relative_to(root).as_posix() for path in root.rglob("*")
                      if path.is_file())
    return [name for name in listed.stdout.splitlines() if (root / name).is_file()]


def _head(path: pathlib.Path) -> str:
    """The first lines of a text file, or nothing for a binary one."""
    with path.open("rb") as stream:
        return stream.read(900).decode("utf-8", errors="ignore")


def check_tree(root: pathlib.Path) -> list[str]:
    files = tracked(root)

    def read(name: str) -> str:
        path = root / name
        return path.read_text(encoding="utf-8") if path.is_file() else ""

    just_files = ["justfile", *(name for name in files if re.fullmatch(r"just/\w+\.just", name))]
    recipes = [recipe for name in just_files for recipe in recipes_in(name, read(name))]
    documents = {name: read(name) for name in files
                 if name.endswith(".md") and not EVIDENCE.match(name)}
    sources = {name: _head(root / name) for name in files
               if not EVIDENCE.match(name) and name.endswith((".h", ".cpp", ".rs", ".swift", ".txt",
                                                              ".md", ".toml"))
               and not name.endswith("CMakeLists.txt")}
    shared = {name: read(name) for name in files
              if name in just_files or name == "CMakePresets.json"
              or name.startswith((".github/workflows/", "cmake/"))}
    return (check_incremental(recipes) + check_destructive(recipes) + check_swallowed(recipes)
            + check_description(recipes)
            + check_prose(documents, {recipe.name for recipe in recipes})
            + check_generated(sources, read)
            + check_shared_edit(shared, *_override_tables(recipes)))


# --- Selftest -------------------------------------------------------------------------------------

BASH = "    #!/usr/bin/env bash\n    set -euo pipefail\n"

# (rule, name, recipe text, refused)
RECIPE_CASES = [
    (check_incremental, "a recipe that rebuilds when a source is newer",
     f"cook:\n{BASH}    if [ a.src -nt a.out ]; then cook a.src; fi\n", True),
    (check_incremental, "a recipe that uses find -newer",
     f"cook:\n{BASH}    find . -newer stamp | xargs cook\n", True),
    (check_incremental, "a comment about file times", f"cook:\n{BASH}    # not -nt \n    cook\n", False),
    (check_destructive, "a clean that asks nobody", f"wipe:\n{BASH}    rm -rf build\n", True),
    (check_destructive, "a build tree removed through a variable",
     f'wipe:\n{BASH}    tree="${{CY_BUILD_DIR:-build/dev}}"\n    rm -rf "${{tree}}"\n', True),
    (check_destructive, "a forced reset", f"wipe:\n{BASH}    git reset --hard\n", True),
    (check_destructive, "a clean that confirms",
     f'wipe:\n{BASH}    just _confirm "remove build"\n    rm -rf build\n', False),
    (check_destructive, "a clean in a recipe with a parameter",
     f'wipe target="all":\n{BASH}    rm -rf build\n', True),
    (check_destructive, "a recipe that removes its own temporary directory",
     f'cook:\n{BASH}    work="$(mktemp -d)"\n    rm -rf "${{work}}"\n', False),
    (check_swallowed, "a test run whose failure is ignored", f"t:\n{BASH}    ctest -R x || true\n", True),
    (check_swallowed, "a script without strict mode",
     "t:\n    #!/usr/bin/env bash\n    cmake --build .\n    echo done\n", True),
    (check_swallowed, "just's own ignore-failure prefix", "t:\n    -cmake --build .\n", True),
    (check_swallowed, "a cleanup that may find nothing", f"t:\n{BASH}    kill 1 2>/dev/null || true\n", False),
    (check_description, "a recipe with no comment", "build:\n    @cmake\n", True),
    (check_description, "a recipe described by the tail of a paragraph",
     "# Build everything, which is\n# not something every build wants.\nbuild:\n    @cmake\n", True),
    (check_description, "a recipe with its own line",
     "# Why this exists.\n#\n# Build everything.\nbuild:\n    @cmake\n", False),
    (check_description, "a private recipe", "[private]\n_build:\n    @cmake\n", False),
]

# (name, document, refused)
PROSE_CASES = [
    ("a raw test command", "```\nctest --test-dir build/dev -R x\n```\n", True),
    ("a raw build command", "    cmake --build build/dev\n", True),
    ("a raw cargo command", "```\ncargo test -p x\n```\n", True),
    ("a prompt with no output, which is an instruction", "```\n$ ctest -R x\n```\n", True),
    ("a recipe nobody wrote", "Run `just test-nothing`.\n", True),
    ("the recipe", "```\njust test-unit\n```\nRun `just test-unit -R x`.\n", False),
    ("the transcript of a run", "```\n$ ctest -R x\nx ...***Failed\n```\n", False),
    ("a sentence about the tool", "ctest runs one test at a time.\n", False),
]


def _selftest_generated() -> list[tuple[str, bool]]:
    header = "// Generated by {}. Do not edit.\n"
    known = {"just/generate.just": "just generate-detmath --check"}
    return [
        ("a generated file no check reruns is refused",
         bool(check_generated({"a.h": header.format("tools/x/make.py")}, lambda _: ""))),
        ("a generated file whose check was deleted is refused",
         bool(check_generated({"a.h": header.format("tools/detmath/gen_vectors.py")}, lambda _: ""))),
        ("a generated file with its check is accepted",
         not check_generated({"a.h": header.format("tools/detmath/gen_vectors.py")},
                             lambda name: known.get(name, ""))),
    ]


def _selftest_shared() -> list[tuple[str, bool]]:
    names = ["CY_JOBS"]
    return [
        ("a contributor's home in a recipe is refused",
         bool(check_shared_edit({"just/a.just": "    cd /home/ada/engine\n"}, names, names, []))),
        ("a hosted runner's home is accepted",
         not check_shared_edit({"a.yml": "path: /home/runner/work\n"}, names, names, [])),
        ("an override nothing reports is refused",
         bool(check_shared_edit({}, [*names, "CY_CACHE"], names, []))),
        ("an override nothing documents is refused",
         bool(check_shared_edit({}, names, [*names, "CY_CACHE"], []))),
    ]


def _selftest_tree() -> list[tuple[str, bool]]:
    """One bad recipe through the path the gate itself takes, in a copy and in a repository."""
    with tempfile.TemporaryDirectory() as directory:
        root = pathlib.Path(directory)
        (root / "justfile").write_text(f"# Wipe it.\nwipe:\n{BASH}    rm -rf build\n",
                                       encoding="utf-8")
        copied = check_tree(root)
        for command in (["git", "init", "-q"], ["git", "add", "-A"]):
            subprocess.run(command, cwd=root, check=True, capture_output=True)
        found = check_tree(root)
    return [("a bad recipe in a copy is found", any("[destructive]" in line for line in copied)),
            ("a bad recipe in a tree is found", any("[destructive]" in line for line in found))]


def _verdict(name: str, refused: bool, problems: list[str]) -> tuple[str, bool]:
    return f"{name} is {'refused' if refused else 'accepted'}", bool(problems) == refused


def selftest() -> int:
    results = [_verdict(name, refused, rule(recipes_in("just/x.just", text)))
               for rule, name, text, refused in RECIPE_CASES]
    results += [_verdict(name, refused, check_prose({"x.md": text}, {"test-unit"}))
                for name, text, refused in PROSE_CASES]
    results += _selftest_generated() + _selftest_shared() + _selftest_tree()
    failed = [name for name, passed in results if not passed]
    for name in failed:
        print(f"fail {name}", file=sys.stderr)
    print(f"workflow patterns selftest: {len(results) - len(failed)}/{len(results)} passed")
    return 1 if failed else 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--root", type=pathlib.Path,
                        default=pathlib.Path(__file__).resolve().parents[2])
    parser.add_argument("--selftest", action="store_true")
    arguments = parser.parse_args()
    if arguments.selftest:
        return selftest()
    problems = check_tree(arguments.root)
    for found in problems:
        print(found, file=sys.stderr)
    print(f"workflow patterns: {len(problems)} problem(s)" if problems else "workflow patterns: clean")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
