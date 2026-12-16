#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Name the apt source files under a directory that point only at third-party hosts.

`just ci-apt-update` moves these aside before `apt-get update`. Every package a workflow installs
comes from the Ubuntu archives, and the hosted image's own third-party sources are not ours to keep
working: run 49593903674 failed in `apt-get update` because packages.microsoft.com answered 403
for the source the image ships, which apt then reported as "no longer signed".

A file is named only when every URI it lists is a network host outside ubuntu.com. A file with any
Ubuntu URI, or with a URI that names no host (the image's `mirror+file:` list of archive mirrors),
is left alone, so the archives are never dropped and a real failure of theirs still fails the step.

Usage: apt_sources.py [DIRECTORY]   (default /etc/apt/sources.list.d; prints one path per line)
"""

from __future__ import annotations

import pathlib
import re
import sys

NETWORK_URI = re.compile(r"^(?:[a-z0-9]+\+)*(?:https?|ftp)://(?P<host>[^/:\s]+)", re.IGNORECASE)


def uris(path: pathlib.Path) -> list[str]:
    """The repository URIs a one-line `.list` or a deb822 `.sources` file declares."""
    found: list[str] = []
    for raw in path.read_text(encoding="utf-8", errors="replace").splitlines():
        line = raw.split("#", 1)[0].strip()
        if path.suffix == ".sources":
            if line.lower().startswith("uris:"):
                found += line.split(":", 1)[1].split()
            continue
        words = re.sub(r"\[[^\]]*\]", " ", line).split()
        if len(words) >= 2 and words[0] in ("deb", "deb-src"):
            found.append(words[1])
    return found


def is_third_party(uri: str) -> bool:
    match = NETWORK_URI.match(uri)
    if not match:
        return False
    host = match.group("host").lower()
    return host != "ubuntu.com" and not host.endswith(".ubuntu.com")


def third_party_files(directory: pathlib.Path) -> list[pathlib.Path]:
    if not directory.is_dir():
        return []
    named = []
    for path in sorted(directory.iterdir()):
        if path.suffix not in (".list", ".sources") or not path.is_file():
            continue
        declared = uris(path)
        if declared and all(is_third_party(uri) for uri in declared):
            named.append(path)
    return named


def main(arguments: list[str]) -> int:
    directory = pathlib.Path(arguments[0] if arguments else "/etc/apt/sources.list.d")
    for path in third_party_files(directory):
        print(path)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
