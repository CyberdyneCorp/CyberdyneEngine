#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""The Metal backend gives a shader's function constants the types that the shader declares.

Metal refuses a pipeline whose constant is given as another type, signed and unsigned apart, and a
shader may declare one that no `SpecializationConstant` can fill. Only a Metal device shows either,
and this needs none: it reads the committed text.

    python3 tools/shaders/tests/test_msl_function_constants.py
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
#: What `metal_constant_value` of src/backends/rhi-metal/src/mapping.cpp fills.
SUPPORTED = {"int", "uint", "float", "bool"}
DECLARED = re.compile(r"constant\s+(\w+)\s+(\w+)\s*\[\[\s*function_constant\(")
#: A constant set as a type written down in the backend, not as the function's own.
ASSUMED = re.compile(r"setConstantValue:[^;]*?type:\s*MTLDataType\w+")


def unsupported(text: str) -> list[str]:
    return [f"{name} is a {kind}" for kind, name in DECLARED.findall(text) if kind not in SUPPORTED]


def main() -> int:
    failures, seen = [], 0
    if not unsupported("constant short a [[function_constant(0)]];") or not ASSUMED.search(
            "[constants setConstantValue:&constant.value\n type:MTLDataTypeUInt\n atIndex:constant.id];"):
        failures.append("the check cannot tell a wrong type from a right one")
    for path in sorted(ROOT.glob("src/**/*_msl.h")):
        text = path.read_text(encoding="utf-8")
        seen += len(DECLARED.findall(text))
        failures += [f"{path.relative_to(ROOT).as_posix()}: {what}, which the Metal backend cannot set"
                     for what in unsupported(text)]
    device = ROOT / "src/backends/rhi-metal/src/device.mm"
    if ASSUMED.search(device.read_text(encoding="utf-8")):
        failures.append(f"{device.name}: a function constant is set as an assumed type; read it from "
                        "the function's functionConstantsDictionary")
    if seen < 2:
        failures.append(f"only {seen} function constants were found")
    for failure in failures:
        print(f"FAIL {failure}")
    print(f"msl function constants: {seen} declared, {len(failures)} failures")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
