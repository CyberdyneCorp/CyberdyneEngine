#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""cy_ships(): what a game links decides the notices it carries, and tool-time code fails its build.

`thirdparty-dependencies`, "Attribution" and "Runtime dependency footprint". A project of four small
targets is configured and built with cmake/shipping.cmake itself, once whole and once for each thing
it must refuse; then notices.py and footprint.py are asked directly for what a build cannot show.

    python3 tools/ship/test_shipping.py --cmake <cmake> --generator <g> [--make <program>]
                                        --compiler <c++> --work <dir>
"""

from __future__ import annotations

import argparse
import shutil
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import footprint  # noqa: E402  (the sibling module)
import notices  # noqa: E402

ENGINE = Path(__file__).resolve().parents[2]

PROJECT = """
cmake_minimum_required(VERSION 3.24)
project(shipping VERSION 9.9 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(engine "{engine}")
# What cy__notice_lines reads of the engine: its licence, and the generator beside it.
file(COPY "${{engine}}/LICENSE" DESTINATION "${{CMAKE_SOURCE_DIR}}")
file(COPY "${{engine}}/tools/ship/notices.py" "${{engine}}/tools/ship/footprint.py"
     DESTINATION "${{CMAKE_SOURCE_DIR}}/tools/ship")
include("${{engine}}/cmake/shipping.cmake")

add_library(core_attribution STATIC attribution.cpp)
target_include_directories(core_attribution PUBLIC include)
add_library(cy::core-attribution ALIAS core_attribution)

foreach(id IN ITEMS physics sound encoder)
    file(WRITE "${{CMAKE_BINARY_DIR}}/${{id}}/LICENCE" "The ${{id}} licence. ")
    foreach(line RANGE 30)
        file(APPEND "${{CMAKE_BINARY_DIR}}/${{id}}/LICENCE" "Permission is granted. ")
    endforeach()
    add_library(cy_dep_${{id}} INTERFACE)
    set(${{id}}_SOURCE_DIR "${{CMAKE_BINARY_DIR}}/${{id}}")
    set(CY_DEP_${{id}}_scope runtime)
    set(CY_DEP_${{id}}_licence MIT)
    set(CY_DEP_${{id}}_licence_file LICENCE)
    set(CY_DEP_${{id}}_version 1.0)
    set(CY_DEP_${{id}}_repository "https://example.invalid/${{id}}")
    set(CY_DEP_${{id}}_commit abc)
endforeach()
set(CY_DEP_encoder_scope tool-time)

add_library(bodies STATIC part.cpp)
target_link_libraries(bodies PRIVATE cy_dep_physics)
add_library(texture_cook STATIC part.cpp)
target_link_libraries(texture_cook PRIVATE cy_dep_encoder)
add_library(importers STATIC part.cpp)
cy_tool_time(importers)

add_executable(climber main.cpp)
target_link_libraries(climber PRIVATE bodies)
cy_ships(climber)
add_executable(puzzle main.cpp)
target_link_libraries(puzzle PRIVATE cy_dep_sound)
cy_ships(puzzle)
{more}
"""

SOURCES = {
    "part.cpp": "int part() { return 0; }\n",
    "main.cpp": """#include <cy/core/attribution/notices.h>
#include <cstdio>
int main() {
    for (std::size_t at = 0; at < g_count; ++at) {
        std::printf("%.*s\\n", static_cast<int>(g_notices[at].name.size()), g_notices[at].name.data());
    }
}
""",
    "attribution.cpp": """#include <cy/core/attribution/notices.h>
const cy::attribution::Notice* g_notices = nullptr;
std::size_t g_count = 0;
void cy::attribution::install(List list) noexcept { g_notices = list.first; g_count = list.count; }
""",
    # Stands for the engine's header with what the generated source uses of it, so that the fixture
    # builds no engine library.
    "include/cy/core/attribution/notices.h": """#pragma once
#include <cstddef>
#include <string_view>
namespace cy::attribution {
struct Notice { std::string_view name, version, licence, url, text; };
struct List { const Notice* first; std::size_t count; };
void install(List list) noexcept;
}
extern const cy::attribution::Notice* g_notices;
extern std::size_t g_count;
""",
    # Defines what xatlas defines, in a game's own source.
    "unwrap.cpp": "namespace xatlas { int Generate() { return 1; } }\nint part() { return xatlas::Generate(); }\n",
}


class Fixture:
    def __init__(self, arguments: argparse.Namespace, name: str, more: str = ""):
        self.arguments = arguments
        self.source = arguments.work / name
        self.build = self.source / "build"
        shutil.rmtree(self.source, ignore_errors=True)
        for path, text in {**SOURCES, "CMakeLists.txt": PROJECT.format(
                engine=ENGINE.as_posix(), more=more)}.items():
            (self.source / path).parent.mkdir(parents=True, exist_ok=True)
            (self.source / path).write_text(text, encoding="utf-8")

    def _run(self, command: list[str]) -> tuple[int, str]:
        result = subprocess.run(command, capture_output=True, text=True, errors="replace",
                                check=False)
        # CMake wraps its messages at the terminal's width.
        return result.returncode, " ".join((result.stdout + result.stderr).split())

    def configure(self) -> tuple[int, str]:
        command = [self.arguments.cmake, "-S", str(self.source), "-B", str(self.build),
                   "-G", self.arguments.generator, "-DCMAKE_BUILD_TYPE=Debug",
                   f"-DCMAKE_CXX_COMPILER={self.arguments.compiler}",
                   f"-DPython3_EXECUTABLE={sys.executable}"]
        if self.arguments.make:
            command.append(f"-DCMAKE_MAKE_PROGRAM={self.arguments.make}")
        return self._run(command)

    def make(self, target: str) -> tuple[int, str]:
        return self._run([self.arguments.cmake, "--build", str(self.build), "--target", target])

    def notices(self, target: str) -> list[str]:
        """The names the built program itself prints."""
        program = next(path for path in self.build.rglob(f"{target}*")
                       if path.is_file() and path.suffix in ("", ".exe"))
        return subprocess.run([str(program)], capture_output=True, text=True,
                              check=True).stdout.split()


PROBLEMS: list[str] = []


def expect(condition: bool, message: str) -> None:
    if not condition:
        PROBLEMS.append(message)
        print(f"FAIL {message}", file=sys.stderr)


def two_programs(arguments: argparse.Namespace) -> None:
    """Each program carries the notices of what it links, and of nothing else."""
    fixture = Fixture(arguments, "whole")
    code, output = fixture.configure()
    expect(code == 0, f"the whole project does not configure: {output}")
    for target, expected in (("climber", ["CyberdyneEngine", "physics"]),
                             ("puzzle", ["CyberdyneEngine", "sound"])):
        code, output = fixture.make(target)
        expect(code == 0, f"{target} does not build: {output}")
        if code != 0:
            continue
        carried = fixture.notices(target)
        expect(carried == expected, f"{target} carries {carried}, not {expected}")
        text = (fixture.build / f"{target}.licences.txt").read_text(encoding="utf-8")
        for name in ("physics", "sound"):
            expect((f"The {name} licence." in text) == (name in expected),
                   f"{target}.licences.txt and {name}'s licence disagree")


def refused_links(arguments: argparse.Namespace) -> None:
    """A tool-time dependency and a tool-time target each stop the configure, by their route."""
    for library, expected in (
            ("texture_cook", "cy_dep_encoder <- texture_cook <- editor_game"),
            ("importers", "importers <- editor_game")):
        fixture = Fixture(arguments, f"links-{library}", f"""
add_executable(editor_game main.cpp)
target_link_libraries(editor_game PRIVATE {library})
cy_ships(editor_game)""")
        code, output = fixture.configure()
        expect(code != 0, f"a game that links {library} configures")
        expect(expected in output, f"the refusal of {library} does not say {expected!r}: {output}")


def refused_symbols(arguments: argparse.Namespace) -> None:
    """Tool-time code compiled into the game directly stops its build."""
    if sys.platform == "win32":
        print("shipping: SKIPPING the symbol check: no nm on Windows")
        return
    fixture = Fixture(arguments, "symbols", """
add_executable(unwrapping main.cpp unwrap.cpp)
cy_ships(unwrapping)""")
    code, output = fixture.configure()
    expect(code == 0, f"the symbol fixture does not configure: {output}")
    code, output = fixture.make("unwrapping")
    expect(code != 0 and "xatlas's UV unwrapping" in output,
           f"a game with xatlas compiled in builds: {output}")


def symbol_names() -> None:
    """Every kind of tool-time code is known by its symbols, and a game's own names are not."""
    for name in ("slang::IGlobalSession::release()", "spCreateSession", "spirv_cross::Compiler::~Compiler()",
                 "spvc_context_create", "glslang::TShader::parse()",
                 "cy::import::encode_mip_chain(cy::Span<unsigned char const>)", "ufbx_load_file",
                 "cy::import::GltfImporter::import()", "xatlas::Generate(xatlas::Atlas*)",
                 "cy::import::TextureImporter::import()", "rcBuildPolyMesh(rcContext*)",
                 "cy::navigation::build_tile_recast(int)"):
        expect(len(footprint.tool_time_code([name])) >= 1, f"{name} is not known for a tool's")
    for name in ("cy::import::decode_mip_chain(int)", "main", "rcu_read_lock", "special_move",
                 "game::SlangWords::say()", "cy::navigation::NavWorld::path()"):
        expect(not footprint.tool_time_code([name]), f"{name} is taken for a tool's")


def licence_texts(work: Path) -> None:
    """A licence that is missing, or only names another file, is an error."""
    short = work / "short.txt"
    short.write_text("See FTL.TXT.\n", encoding="utf-8")
    for line, what in ((f"a|1|MIT|u|{work / 'absent'}", "a missing file"),
                       (f"a|1|MIT|u|{short}", "a file that names another"),
                       ("a|1||u|", "a notice without a licence")):
        try:
            notices.read_notice(line)
            expect(False, f"{what} is taken for a licence")
        except notices.NoticeError:
            pass
    system, _ = notices.read_notice("zlib|1|Zlib|https://example.invalid|")
    expect("the system" in system.text, "the system's copy of a library is not said to be one")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    for option in ("--cmake", "--generator", "--compiler"):
        parser.add_argument(option, required=True)
    parser.add_argument("--make", default="")
    parser.add_argument("--work", type=Path, required=True)
    arguments = parser.parse_args()
    arguments.work.mkdir(parents=True, exist_ok=True)
    two_programs(arguments)
    refused_links(arguments)
    refused_symbols(arguments)
    symbol_names()
    licence_texts(arguments.work)
    print("shipping: PASS" if not PROBLEMS else f"shipping: {len(PROBLEMS)} problem(s)")
    return 1 if PROBLEMS else 0


if __name__ == "__main__":
    sys.exit(main())
