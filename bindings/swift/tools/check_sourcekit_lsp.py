#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""A game source's use of a CyberdyneKit type resolves, through SourceKit-LSP, to CyberdyneKit.

    check_sourcekit_lsp.py --package <game package> --kit <bindings/swift> [--seconds N]

`swift-scripting`, "CyberdyneKit package": the package SHALL work with standard tooling, Xcode and
VS Code with SourceKit-LSP among them. VS Code's Swift extension is a SourceKit-LSP client, so the
check is the request it makes when a developer jumps to a definition: `textDocument/definition` on
the `Behaviour` a game's behaviour class inherits from, which must land in
CyberdyneKit/Behaviour.swift. A language server that answered nothing, or answered with a generated
interface instead of the package's source, would leave a game author without navigation.

The package is the reload fixture's, which the build has already compiled with SwiftPM, in the
engine's configuration and with `--enable-index-store` (an index store beside it in either): a real game package that depends on CyberdyneKit by path, as every game does. The
target its manifest currently names is the one opened.

Fails, rather than skipping, when no `sourcekit-lsp` is found: it is registered only where a Swift
toolchain exists, and every Swift toolchain ships one.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path


def server() -> list[str]:
    """`sourcekit-lsp` on PATH, else beside the `swift` the build used, else through xcrun.

    Beside `swift` because a toolchain an image installs may put only its driver on PATH (the
    linux-arm64 runner's links /usr/bin/swift into a toolchain whose bin/ holds the server)."""
    found = shutil.which("sourcekit-lsp")
    if found:
        return [found]
    driver = shutil.which("swift")
    if driver:
        beside = Path(driver).resolve().parent / "sourcekit-lsp"
        if beside.is_file():
            return [str(beside)]
    if shutil.which("xcrun"):
        located = subprocess.run(["xcrun", "--find", "sourcekit-lsp"], capture_output=True,
                                 text=True, check=False)
        if located.returncode == 0 and located.stdout.strip():
            return [located.stdout.strip()]
    raise SystemExit("check_sourcekit_lsp: no sourcekit-lsp on PATH or through xcrun")


class Client:
    """Just enough of the Language Server Protocol's framing for requests and their answers."""

    def __init__(self, command: list[str], root: Path):
        self.process = subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                        stderr=subprocess.DEVNULL, cwd=root)
        self.next_id = 1

    def send(self, message: dict) -> None:
        body = json.dumps(message).encode()
        self.process.stdin.write(b"Content-Length: %d\r\n\r\n" % len(body) + body)
        self.process.stdin.flush()

    def receive(self) -> dict:
        header = b""
        while not header.endswith(b"\r\n\r\n"):
            byte = self.process.stdout.read(1)
            if not byte:
                raise SystemExit("check_sourcekit_lsp: the server exited")
            header += byte
        length = int(re.search(rb"Content-Length:\s*(\d+)", header, re.IGNORECASE).group(1))
        return json.loads(self.process.stdout.read(length))

    def request(self, method: str, params: dict) -> dict:
        identifier = self.next_id
        self.next_id += 1
        self.send({"jsonrpc": "2.0", "id": identifier, "method": method, "params": params})
        while True:
            message = self.receive()
            if message.get("id") == identifier and "method" not in message:
                return message

    def notify(self, method: str, params: dict) -> None:
        self.send({"jsonrpc": "2.0", "method": method, "params": params})

    def close(self) -> None:
        self.process.kill()
        self.process.wait()


def game_source(package: Path) -> Path:
    manifest = (package / "Package.swift").read_text()
    target = re.search(r'\.target\(name: "([^"]+)"', manifest)
    if target is None:
        raise SystemExit(f"check_sourcekit_lsp: no target in {package / 'Package.swift'}")
    sources = sorted((package / "Sources" / target.group(1)).glob("*.swift"))
    if not sources:
        raise SystemExit(f"check_sourcekit_lsp: target {target.group(1)} has no Swift source")
    return sources[0]


def position_of(text: str, symbol: str) -> tuple[int, int]:
    """Where a class inherits `symbol`: the first `: <symbol>` in the source."""
    for number, line in enumerate(text.splitlines()):
        column = line.find(f": {symbol}")
        if column >= 0:
            return number, column + 2
    raise SystemExit(f"check_sourcekit_lsp: the game source never inherits {symbol}")


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--package", type=Path, required=True)
    parser.add_argument("--kit", type=Path, required=True)
    parser.add_argument("--symbol", default="Behaviour")
    parser.add_argument("--declared-in", default="Sources/CyberdyneKit/Behaviour.swift")
    parser.add_argument("--seconds", type=float, default=240.0)
    parser.add_argument("--configuration", default="debug", choices=["debug", "release"],
                        help="the configuration the package was built in, whose index is read")
    arguments = parser.parse_args(argv)
    package = arguments.package.resolve()
    expected = (arguments.kit / arguments.declared_in).resolve()
    source = game_source(package)
    text = source.read_text()
    line, column = position_of(text, arguments.symbol)

    client = Client([*server(), "--configuration", arguments.configuration], package)
    try:
        client.request("initialize", {"processId": os.getpid(), "rootUri": package.as_uri(),
                                      "capabilities": {}})
        client.notify("initialized", {})
        client.notify("textDocument/didOpen", {"textDocument": {
            "uri": source.as_uri(), "languageId": "swift", "version": 1, "text": text}})
        # The server may still be loading the package graph or its index when the file opens, and
        # answers an empty list until it has; it is asked again until the budget runs out.
        deadline = time.monotonic() + arguments.seconds
        answer: list | dict | None = None
        while time.monotonic() < deadline:
            answer = client.request("textDocument/definition", {
                "textDocument": {"uri": source.as_uri()},
                "position": {"line": line, "character": column}}).get("result")
            if answer:
                break
            time.sleep(2)
    finally:
        client.close()

    locations = answer if isinstance(answer, list) else [answer] if answer else []
    paths = [Path(location["uri"].removeprefix("file://")) for location in locations
             if str(location.get("uri", "")).startswith("file://")]
    where = f"{source.name}:{line + 1}:{column + 1}"
    if not any(path.resolve() == expected for path in paths):
        print(f"check_sourcekit_lsp: `{arguments.symbol}` at {where} resolved to {paths or 'nothing'}"
              f", not {expected}", file=sys.stderr)
        return 1
    print(f"check_sourcekit_lsp: `{arguments.symbol}` at {where} resolves to {expected}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
