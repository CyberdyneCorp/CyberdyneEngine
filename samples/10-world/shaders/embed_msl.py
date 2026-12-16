#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Embed checked-in MSL source modules for the world sample.

The MSL sources are emitted as adjacent C++ raw-string literals that concatenate at compile
time. MSVC's logical-source-line limit chokes on a single raw string that spans more than a
few thousand lines; the world shaders are over a thousand each — so we split at blank lines
about every SPLIT_LINES lines. GCC/Clang treat the concatenated form identically to one
literal. Oversized modules use separate strings and a fixed array so no compiler must
process a single overlong literal or complete an oversized constant evaluation.
"""

import pathlib
import sys

SPLIT_LINES = 300
MAX_LITERAL_BYTES = 65_536


def chunks(source: str) -> list[str]:
    lines = source.splitlines(keepends=True)
    out: list[str] = []
    start = 0
    while start < len(lines):
        end = min(start + SPLIT_LINES, len(lines))
        cut = end
        for candidate in range(end, min(end + SPLIT_LINES, len(lines))):
            if candidate < len(lines) and lines[candidate].strip() == "":
                cut = candidate + 1
                break
        out.append("".join(lines[start:cut]))
        start = cut
    return out


def limit_bytes(part: str) -> list[str]:
    data = part.encode("utf-8")
    if len(data) <= MAX_LITERAL_BYTES:
        return [part]
    output = []
    while len(data) > MAX_LITERAL_BYTES:
        cut = data.rfind(b"\n", 0, MAX_LITERAL_BYTES) + 1
        if not cut:
            cut = MAX_LITERAL_BYTES
            while data[cut] & 0xC0 == 0x80:
                cut -= 1
        output.append(data[:cut].decode("utf-8"))
        data = data[cut:]
    if data:
        output.append(data.decode("utf-8"))
    return output


JOIN_HELPER = """#ifndef CY_SAMPLE_WORLD_JOIN_MSL
#define CY_SAMPLE_WORLD_JOIN_MSL
template <usize... Sizes>
constexpr auto join_msl(const char (&... parts)[Sizes]) {
    std::array<char, (Sizes + ...) - sizeof...(Sizes) + 1> output{};
    usize at = 0;
    const auto append = [&]<usize Size>(const char (&part)[Size]) {
        for (usize i = 0; i + 1 < Size; ++i) {
            output[at++] = part[i];
        }
    };
    (append(parts), ...);
    return output;
}
#endif

"""


def emit_literal(name: str, source: str) -> str:
    parts = [bounded for part in chunks(source) for bounded in limit_bytes(part)]
    literals = [f'R"cy_msl({part})cy_msl"' for part in parts]
    if len(source.encode("utf-8")) > MAX_LITERAL_BYTES:
        # The C++ translation limit also applies after adjacent strings are concatenated.
        # Pass them separately and allow folding but do not require a large constexpr evaluation.
        body = ",\n    ".join(literals)
        return f"inline const auto {name} = join_msl(\n    {body});\n\n"
    body = "\n    ".join(literals)
    return f"inline constexpr char {name}[] =\n    {body};\n\n"


def main() -> int:
    if len(sys.argv) < 3:
        print(f"usage: {sys.argv[0]} <output.h> <name>=<module.metal> ...", file=sys.stderr)
        return 2
    output = pathlib.Path(sys.argv[1])
    lines = [
        "#pragma once\n",
        "// SPDX-License-Identifier: MIT\n",
        "// Compiled MSL for samples/10-world. GENERATED — do not edit by hand.\n\n",
        "#include <cy/core/base/types.h>\n\n",
    ]
    modules = []
    for item in sys.argv[2:]:
        name, raw_path = item.split("=", 1)
        path = pathlib.Path(raw_path)
        modules.append((name, path, path.read_text(encoding="utf-8")))
    split_modules = any(len(source.encode("utf-8")) > MAX_LITERAL_BYTES for _, _, source in modules)
    if split_modules:
        lines.append("#include <array>\n\n")
    lines.append("namespace cy::sample::world {\n\n")
    if split_modules:
        lines.append(JOIN_HELPER)
    for name, path, source in modules:
        if ")cy_msl\"" in source:
            raise ValueError(f"{path}: source contains the raw-string delimiter")
        lines.append(f"/// {path.name}, {len(source.encode('utf-8'))} bytes.\n")
        lines.append(emit_literal(name, source))
    lines.append("}  // namespace cy::sample::world\n")
    output.write_text("".join(lines), encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
