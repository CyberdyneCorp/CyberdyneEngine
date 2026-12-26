#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Install the pinned C runtime module maps over the Swift Windows SDK's own, on a hosted runner.

WHY. The windows-2022 image's newest Windows SDK is 10.0.26100, whose `malloc.h` is reached from
clang's `mm_malloc.h`. Swift 6.0.3's `ucrt.modulemap` keeps `malloc.h` inside the `ucrt` module, so
importing the C runtime fails with "cyclic dependency in module 'ucrt': ucrt -> _Builtin_intrinsics
-> ucrt" (`integration.swift_package` on the Windows `test` leg, run 50392159306). swiftlang/swift
fixed the map for that SDK in e94cc8626c ("Windows SDK 26100.3916 module map update") and 4596a04f6a,
before 8bf8281136 made it name `SwiftUCRT.h`, a header only later toolchains ship. gha-setup-swift's
`update-sdk-modules` can only fetch `main` or 8bf8281136, both of which name it, so the runner takes
4596a04f6a's maps from here instead: pinned by commit and by content hash, installed only when every
one agrees. `vcruntime.modulemap` comes from the same commit because 6f9876a565 moved headers
(limits.h, stdarg.h, vadefs.h) from the ucrt map into it; the two are only coherent as a pair.

    python tools/ci/swift_windows_sdk.py [--sdkroot DIR] [--base URL]

`--sdkroot` defaults to $SDKROOT, which gha-setup-swift exports. `--base` replaces the download
location, and the mirror (tests use a file:// directory URL); the hashes are checked whatever the
source.
"""

from __future__ import annotations

import argparse
import hashlib
import os
import pathlib
import sys
import time
import urllib.error
import urllib.request

REVISION = "4596a04f6a00c629749c200681b08610b369e695"
BASE = f"https://raw.githubusercontent.com/swiftlang/swift/{REVISION}/stdlib/public/Platform/"
#: The same files from a host of its own, asked when GitHub is too busy to answer: for hours at a time,
#: some runners get nothing but 503 from it.
MIRROR = f"https://cdn.jsdelivr.net/gh/swiftlang/swift@{REVISION}/stdlib/public/Platform/"
#: Each map this installs, by name, and the SHA-256 of its content at REVISION.
PINNED = {
    "ucrt.modulemap": "d704b35b343b9094829bd5b7ff134033c6cdeaf6188d7437f2955de9f842a200",
    "vcruntime.modulemap": "a985ce3060989791fcf1c7b300e08b030b5fa27507a115948f8db75bb1dbe9b6",
}

#: How long to wait before each further attempt, when the server could not answer.
WAITS = (2.0, 5.0, 15.0, 30.0)


def passing(error: OSError) -> bool:
    """Whether asking again may be answered: a busy or unreachable server, not a refusal."""
    if isinstance(error, urllib.error.HTTPError):
        return error.code == 429 or error.code >= 500
    return not isinstance(getattr(error, "reason", None), FileNotFoundError)


def read(source: str) -> bytes:
    with urllib.request.urlopen(source, timeout=60) as response:  # noqa: S310 - pinned by hash
        return response.read()


def fetch(source: str, waits: tuple[float, ...] = WAITS, mirror: str | None = None) -> bytes:
    """`source`'s content, or `mirror`'s, asked for again after each of `waits` while the failure of
    `source` may pass."""
    for wait in (*waits, None):
        try:
            return read(source)
        except OSError as error:
            if not passing(error):
                raise
            if mirror is not None:
                try:
                    return read(mirror)
                except OSError as other:
                    print(f"swift-windows-sdk: {mirror}: {other}", file=sys.stderr)
            if wait is None:
                raise
            print(f"swift-windows-sdk: {source}: {error}; asking again in {wait:g} s",
                  file=sys.stderr)
        time.sleep(wait)
    raise AssertionError("the last attempt returns or raises")


def install(sdkroot: pathlib.Path, base: str = BASE,
            pinned: dict[str, str] | None = None, mirror: str | None = None) -> str | None:
    """Replace each pinned map under `<sdkroot>/usr/share/`. None, or why nothing was replaced.

    Every map is fetched and checked before any is written, so a refusal leaves the SDK whole.
    """
    pinned = PINNED if pinned is None else pinned
    share = sdkroot / "usr" / "share"
    fetched = {}
    for name, expected in pinned.items():
        if not (share / name).is_file():
            return f"{share / name} does not exist: {sdkroot} is not a Swift Windows SDK"
        source = base + name
        try:
            data = fetch(source, mirror=None if mirror is None else mirror + name)
        except OSError as error:
            return f"{source} could not be fetched: {error}; nothing was installed"
        digest = hashlib.sha256(data).hexdigest()
        if digest != expected:
            return f"{source} has SHA-256 {digest}, expected {expected}; nothing was installed"
        fetched[name] = data
    for name, data in fetched.items():
        (share / name).write_bytes(data)
    return None


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--sdkroot", type=pathlib.Path, default=os.environ.get("SDKROOT"))
    parser.add_argument("--base", default=BASE)
    arguments = parser.parse_args()
    if arguments.sdkroot is None:
        print("swift-windows-sdk: SDKROOT is not set; install Swift first", file=sys.stderr)
        return 2
    problem = install(arguments.sdkroot, arguments.base,
                      mirror=MIRROR if arguments.base == BASE else None)
    if problem:
        print(f"swift-windows-sdk: {problem}", file=sys.stderr)
        return 1
    print(f"swift-windows-sdk: {', '.join(PINNED)} from swiftlang/swift {REVISION[:10]} installed "
          f"in {arguments.sdkroot}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
