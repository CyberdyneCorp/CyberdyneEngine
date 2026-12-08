#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Cross-compile, package, verify and launch an iOS application bundle. M11.e's risk spike.

    package_ios.py package --target simulator|device [--sample empty|ship] [--out dist/ios]
    package_ios.py verify  --artefact <file> --target simulator|device
    package_ios.py launch  --artefact <file> [--timeout 180]
    package_ios.py summary [--dir dist/ios]

`just package-ios` and `just package-ios-test` are the recipes; .github/workflows/mobile.yml runs
both on a hosted macOS runner. The question they answer is the one docs/ROADMAP.md puts at the head
of M11.e: can a hosted runner produce a mobile artefact at all.

WHAT AN ARTEFACT IS:

    simulator  Cyberdyne<Sample>-<version>-iossimulator-arm64-development.zip   <App>.app at the root
    device     Cyberdyne<Sample>-<version>-ios-arm64-development-unsigned.ipa   Payload/<App>.app

The device archive is an unsigned .ipa: a hosted runner has no Apple identity, so the bundle is what
a distributor re-signs with theirs. Each artefact has a <artefact>.json beside it with the sizes, the
build time and what the executable says about itself.

WHAT IS VERIFIED is the ARCHIVE, unpacked, not the build tree: Info.plist names an existing
executable, the bundle identifier is resolved, and every Mach-O slice of the executable is arm64
built for the platform the target names — the iOS device or the iOS simulator, which share an
architecture and differ only in that load command, so a simulator binary in a device archive is
caught here and nowhere else before an installation fails.
"""

from __future__ import annotations

import argparse
import json
import os
import plistlib
import re
import struct
import subprocess
import sys
import tempfile
import time
import zipfile
from dataclasses import asdict, dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "release"))

import release  # noqa: E402  — tools/release/release.py: the version, the revision and digests

MH_MAGIC_64 = 0xFEEDFACF
FAT_MAGIC = 0xCAFEBABE
LC_BUILD_VERSION = 0x32
CPU_TYPE_ARM64 = 0x0100000C
PLATFORM_NAMES = {1: "macos", 2: "ios", 6: "maccatalyst", 7: "iossimulator"}
MINIMUM_OS = (17, 0)
# A fixed timestamp makes two packagings of the same bundle the same bytes.
ZIP_EPOCH = (1980, 1, 1, 0, 0, 0)


class PackageError(RuntimeError):
    """An iOS artefact cannot be produced or does not hold what it should, and why."""


@dataclass(frozen=True)
class Target:
    name: str
    preset: str
    sdk: str
    platform: int
    label: str
    extension: str


@dataclass(frozen=True)
class Sample:
    name: str
    product: str
    directory: str
    executable: str


TARGETS = {
    "simulator": Target("simulator", "ios-simulator", "iphonesimulator", 7, "iossimulator",
                        ".zip"),
    "device": Target("device", "ios-device", "iphoneos", 2, "ios", ".ipa"),
}

SAMPLES = {
    "empty": Sample("empty", "CyberdyneEmpty", "samples/00-empty/ios", "cy_sample_empty_ios"),
    "ship": Sample("ship", "CyberdyneShip", "samples/11-ship/ios", "cy_sample_ship_ios"),
}


@dataclass(frozen=True)
class Slice:
    """One architecture of a Mach-O file, and the platform its build-version command names."""

    cpu: int
    platform: int
    minos: tuple[int, int, int]
    sdk: tuple[int, int, int]


@dataclass(frozen=True)
class BundleFacts:
    """What a verified bundle says about itself, as the report records it."""

    bundle_identifier: str
    executable: str
    platform: str
    minimum_os: str
    sdk: str
    architectures: list[str]
    bundle_bytes: int
    executable_bytes: int


# --- Mach-O -----------------------------------------------------------------------------------------


def _version(encoded: int) -> tuple[int, int, int]:
    return encoded >> 16, (encoded >> 8) & 0xFF, encoded & 0xFF


def _dotted(version: tuple[int, int, int]) -> str:
    return ".".join(str(part) for part in version)


def _thin_slice(data: bytes, offset: int) -> Slice:
    if len(data) < offset + 32:
        raise PackageError("the executable is truncated before its Mach-O header ends")
    magic, cpu, _sub, _type, count, _size, _flags = struct.unpack_from("<7I", data, offset)
    if magic != MH_MAGIC_64:
        raise PackageError(f"the executable is not a 64-bit Mach-O file (magic {magic:#x})")
    cursor = offset + 32
    for _ in range(count):
        command, size = struct.unpack_from("<2I", data, cursor)
        if command == LC_BUILD_VERSION:
            platform, minos, sdk = struct.unpack_from("<3I", data, cursor + 8)
            return Slice(cpu, platform, _version(minos), _version(sdk))
        if size < 8:
            raise PackageError("the executable has a malformed load command")
        cursor += size
    raise PackageError("the executable has no LC_BUILD_VERSION, so its platform is unknown")


def macho_slices(data: bytes) -> list[Slice]:
    """Every architecture slice of a thin or universal Mach-O file."""
    if len(data) < 8:
        raise PackageError("the executable is empty")
    if struct.unpack_from(">I", data, 0)[0] != FAT_MAGIC:
        return [_thin_slice(data, 0)]
    count = struct.unpack_from(">I", data, 4)[0]
    offsets = [struct.unpack_from(">5I", data, 8 + 20 * index)[2] for index in range(count)]
    return [_thin_slice(data, offset) for offset in offsets]


def _architecture(cpu: int) -> str:
    return "arm64" if cpu == CPU_TYPE_ARM64 else f"cpu-{cpu:#x}"


def slice_problems(slices: list[Slice], target: Target) -> list[str]:
    """Why these slices are not an executable for `target`; empty when they are."""
    problems = []
    for piece in slices:
        if piece.cpu != CPU_TYPE_ARM64:
            problems.append(f"a slice is {_architecture(piece.cpu)}, not arm64")
        if piece.platform != target.platform:
            built = PLATFORM_NAMES.get(piece.platform, str(piece.platform))
            problems.append(f"a slice is built for {built}, not {target.label}")
        if piece.minos[:2] < MINIMUM_OS:
            problems.append(f"a slice targets iOS {_dotted(piece.minos)}, below "
                            f"{MINIMUM_OS[0]}.{MINIMUM_OS[1]}")
    return problems


# --- The bundle -------------------------------------------------------------------------------------


def _plist(app: Path) -> dict[str, object]:
    path = app / "Info.plist"
    if not path.is_file():
        raise PackageError(f"{app.name} has no Info.plist")
    with path.open("rb") as source:
        return plistlib.load(source)


def plist_problems(info: dict[str, object]) -> list[str]:
    """Why an Info.plist does not describe an installable application; empty when it does."""
    problems = []
    if info.get("CFBundlePackageType") != "APPL":
        problems.append("CFBundlePackageType is not APPL")
    for key in ("CFBundleIdentifier", "CFBundleExecutable", "CFBundleShortVersionString"):
        value = info.get(key)
        if not isinstance(value, str) or not value:
            problems.append(f"{key} is missing")
        elif "$(" in value:
            problems.append(f"{key} is the unexpanded build setting {value!r}")
    if info.get("LSRequiresIPhoneOS") is not True:
        problems.append("LSRequiresIPhoneOS is not true")
    return problems


def _tree_bytes(directory: Path) -> int:
    return sum(path.stat().st_size for path in directory.rglob("*") if path.is_file())


def verify_bundle(app: Path, target: Target) -> BundleFacts:
    """The facts of an application bundle for `target`, or every reason it is not one."""
    info = _plist(app)
    problems = plist_problems(info)
    executable = app / str(info.get("CFBundleExecutable", ""))
    if not problems and not executable.is_file():
        problems.append(f"CFBundleExecutable names {executable.name}, which is not in the bundle")
    if problems:
        raise PackageError(f"{app.name}: " + "; ".join(problems))
    slices = macho_slices(executable.read_bytes())
    problems = slice_problems(slices, target)
    if problems:
        raise PackageError(f"{executable.name}: " + "; ".join(problems))
    return BundleFacts(
        bundle_identifier=str(info["CFBundleIdentifier"]),
        executable=executable.name,
        platform=PLATFORM_NAMES[target.platform],
        minimum_os=_dotted(slices[0].minos),
        sdk=_dotted(slices[0].sdk),
        architectures=sorted({_architecture(piece.cpu) for piece in slices}),
        bundle_bytes=_tree_bytes(app),
        executable_bytes=executable.stat().st_size,
    )


# --- The archive ------------------------------------------------------------------------------------


def archive_root(target: Target) -> str:
    """Where the bundle sits inside the archive: Payload/ in an .ipa, the root otherwise."""
    return "Payload/" if target.name == "device" else ""


def write_archive(app: Path, destination: Path, target: Target) -> None:
    """A deterministic zip of `app`, executable bits kept, laid out the way `target` installs."""
    prefix = archive_root(target) + app.name
    destination.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(destination, "w", zipfile.ZIP_DEFLATED) as archive:
        for path in sorted(app.rglob("*")):
            if path.is_dir():
                continue
            entry = zipfile.ZipInfo(f"{prefix}/{path.relative_to(app).as_posix()}", ZIP_EPOCH)
            entry.external_attr = (0o100000 | (path.stat().st_mode & 0o777)) << 16
            entry.compress_type = zipfile.ZIP_DEFLATED
            archive.writestr(entry, path.read_bytes())


def _extract(artefact: Path, into: Path) -> None:
    with zipfile.ZipFile(artefact) as archive:
        for entry in archive.infolist():
            name = Path(entry.filename)
            if name.is_absolute() or ".." in name.parts:
                raise PackageError(f"{artefact.name} holds an unsafe path: {entry.filename}")
            written = Path(archive.extract(entry, into))
            mode = (entry.external_attr >> 16) & 0o777
            if mode:
                os.chmod(written, mode)


def find_app(unpacked: Path, target: Target) -> Path:
    """The one application bundle an unpacked archive holds where `target` expects it."""
    directory = unpacked / archive_root(target)
    apps = sorted(path for path in directory.glob("*.app") if path.is_dir())
    if len(apps) != 1:
        where = archive_root(target) or "the archive root"
        raise PackageError(f"expected one .app under {where}, found {len(apps)}")
    return apps[0]


def verify_archive(artefact: Path, target: Target, into: Path) -> tuple[Path, BundleFacts]:
    _extract(artefact, into)
    app = find_app(into, target)
    return app, verify_bundle(app, target)


def artefact_name(sample: Sample, target: Target, version: str) -> str:
    """Platform, architecture, configuration and version, as `build-system-and-platforms` asks."""
    suffix = "-unsigned" if target.name == "device" else ""
    return (f"{sample.product}-{version}-{target.label}-arm64-development{suffix}"
            f"{target.extension}")


# --- Building ---------------------------------------------------------------------------------------


def _run(command: list[str]) -> None:
    print("==> " + " ".join(command), flush=True)
    subprocess.run(command, cwd=ROOT, check=True)


def build(sample: Sample, target: Target, jobs: int) -> float:
    """Configure and build `sample` for `target`; the seconds the build took."""
    started = time.monotonic()
    _run(["cmake", "--preset", target.preset])
    _run(["cmake", "--build", "--preset", target.preset, "--target", sample.executable,
          "--parallel", str(jobs)])
    return time.monotonic() - started


def built_app(sample: Sample, target: Target) -> Path:
    app = (ROOT / "build" / target.preset / sample.directory / f"Development-{target.sdk}"
           / f"{sample.executable}.app")
    if not app.is_dir():
        raise PackageError(f"the build did not produce {app.relative_to(ROOT)}")
    return app


def toolchain() -> dict[str, str]:
    """The Xcode the presets build with and the SDK it carries, as the report records them."""
    environment = {**os.environ, "DEVELOPER_DIR": "/Applications/Xcode.app/Contents/Developer"}
    xcode = subprocess.run(["xcodebuild", "-version"], capture_output=True, text=True,
                           check=False, env=environment).stdout.split()
    sdk = subprocess.run(["xcrun", "--sdk", "iphoneos", "--show-sdk-version"],
                         capture_output=True, text=True, check=False, env=environment).stdout
    return {"xcode": " ".join(xcode[:2] + xcode[-1:]) or "unknown",
            "ios_sdk": sdk.strip() or "unknown"}


def write_report(path: Path, report: dict[str, object]) -> None:
    path.write_text(json.dumps(report, indent=2, sort_keys=True) + "\n")
    print(json.dumps(report, indent=2, sort_keys=True))


def package(arguments: argparse.Namespace) -> Path:
    sample, target = SAMPLES[arguments.sample], TARGETS[arguments.target]
    seconds = build(sample, target, arguments.jobs)
    version, _editor = release.source_versions()
    artefact = arguments.out / artefact_name(sample, target, version)
    write_archive(built_app(sample, target), artefact, target)
    with tempfile.TemporaryDirectory(prefix="cy-ios-verify-") as scratch:
        _app, facts = verify_archive(artefact, target, Path(scratch))
    write_report(Path(f"{artefact}.json"), {
        "artefact": artefact.name,
        "artefact_bytes": artefact.stat().st_size,
        "sha256": release.sha256(artefact),
        "build_seconds": round(seconds, 1),
        "sample": sample.name,
        "target": target.name,
        "version": version,
        "revision": release.git_value("rev-parse", "HEAD"),
        **toolchain(),
        **asdict(facts),
    })
    return artefact


def verify(arguments: argparse.Namespace) -> None:
    target = TARGETS[arguments.target]
    with tempfile.TemporaryDirectory(prefix="cy-ios-verify-") as scratch:
        _app, facts = verify_archive(arguments.artefact, target, Path(scratch))
    print(json.dumps(asdict(facts), indent=2, sort_keys=True))


# --- Launching on a simulator -----------------------------------------------------------------------

READY = "CY_IOS_EMPTY_READY"
DONE = "CY_IOS_EMPTY_DONE"
ERROR = "CY_IOS_EMPTY_ERROR"
EXPECTED_FRAMES = 120


# A value runs to the next ` key=` or the end of the line, because a sandbox path has spaces in it:
# the user data directory is `Library/Application Support/`.
_FIELD = re.compile(r"(\w+)=(.*?)(?= \w+=|$)")


def _fields(line: str) -> dict[str, str]:
    return dict(_FIELD.findall(line.partition(" ")[2]))


def parse_report(lines: list[str]) -> dict[str, str] | None:
    """The empty sample's READY and DONE fields once both are printed; None until then."""
    ready = next((line for line in lines if line.startswith(READY)), None)
    done = next((line for line in lines if line.startswith(DONE)), None)
    if ready is None or done is None:
        return None
    return {**_fields(ready), **_fields(done)}


def report_problems(report: dict[str, str]) -> list[str]:
    """Why a finished run is not the one the sample promises; empty when it is."""
    expected = {"display": "ios-uikit", "platform": "ios", "exit": "0",
                "frames": str(EXPECTED_FRAMES)}
    problems = [f"{key}={report.get(key)!r}, expected {value!r}"
                for key, value in expected.items() if report.get(key) != value]
    if not _positive(report.get("ticks")):
        problems.append(f"ticks={report.get('ticks')!r}: the runtime never stepped")
    # The trace is the first file the engine writes on a real target, in the user data directory
    # the port hands out. An empty or absent one is the defect this check was written against.
    if report.get("trace") in (None, "none") or not _positive(report.get("trace_bytes")):
        problems.append(f"trace={report.get('trace')!r} trace_bytes={report.get('trace_bytes')!r}: "
                        "nothing was written to the user data directory")
    return problems


def _positive(value: str | None) -> bool:
    return value is not None and value.isdigit() and int(value) > 0


def _runtime_version(identifier: str) -> tuple[int, ...]:
    tail = identifier.rsplit(".", 1)[-1]
    if not tail.startswith("iOS-"):
        return ()
    return tuple(int(part) for part in tail[4:].split("-") if part.isdigit())


def choose_simulator(listing: dict[str, object]) -> tuple[str, str, str]:
    """(udid, name, runtime) of an available iPhone on the newest iOS runtime >= the minimum."""
    candidates = []
    for runtime, devices in dict(listing.get("devices", {})).items():
        version = _runtime_version(runtime)
        if version[:2] < MINIMUM_OS:
            continue
        candidates.extend((version, device["name"], device["udid"], runtime) for device in devices
                          if device.get("isAvailable") and device["name"].startswith("iPhone"))
    if not candidates:
        raise PackageError(f"no available iPhone simulator runs iOS {MINIMUM_OS[0]} or newer")
    _version_key, name, udid, runtime = max(candidates)
    return udid, name, runtime


def _simctl(*arguments: str, capture: bool = False) -> str:
    result = subprocess.run(["xcrun", "simctl", *arguments], check=True, text=True,
                            capture_output=capture)
    return result.stdout if capture else ""


def _read_lines(*paths: Path) -> list[str]:
    lines: list[str] = []
    for path in paths:
        if path.is_file():
            lines.extend(path.read_text(encoding="utf-8", errors="replace").splitlines())
    return lines


def wait_for_report(stdout: Path, stderr: Path, timeout: float) -> dict[str, str]:
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        lines = _read_lines(stdout, stderr)
        failure = next((line for line in lines if line.startswith(ERROR)), None)
        if failure is not None:
            raise PackageError(f"the application reported a failure: {failure}")
        report = parse_report(lines)
        if report is not None:
            return report
        time.sleep(1)
    raise PackageError(f"no {DONE} line within {timeout:.0f} s; the application printed:\n"
                       + "\n".join(_read_lines(stdout, stderr)[-40:]))


def launch(arguments: argparse.Namespace) -> None:
    target = TARGETS["simulator"]
    logs = arguments.logs.resolve()
    logs.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="cy-ios-launch-") as scratch:
        app, facts = verify_archive(arguments.artefact, target, Path(scratch))
        listing = json.loads(_simctl("list", "devices", "available", "--json", capture=True))
        udid, name, runtime = choose_simulator(listing)
        print(f"==> simulator   {name} ({runtime}) {udid}", flush=True)
        started = time.monotonic()
        _simctl("bootstatus", udid, "-b")
        booted = time.monotonic() - started
        _simctl("install", udid, str(app))
        stdout, stderr = logs / "empty-ios.stdout.log", logs / "empty-ios.stderr.log"
        launched = time.monotonic()
        _simctl("launch", "--terminate-running-process", f"--stdout={stdout}",
                f"--stderr={stderr}", udid, facts.bundle_identifier)
        report = wait_for_report(stdout, stderr, arguments.timeout)
        ran = time.monotonic() - launched
    problems = report_problems(report)
    if problems:
        raise PackageError("the simulator run is not the one the sample promises: "
                           + "; ".join(problems))
    write_report(logs / "launch.json", {
        "artefact": arguments.artefact.name, "simulator": name, "runtime": runtime,
        "boot_seconds": round(booted, 1), "run_seconds": round(ran, 1), **report})
    print(f"iOS simulator PASS: {facts.bundle_identifier} ran {report['frames']} frames, "
          f"{report['ticks']} ticks, exit {report['exit']}")


# --- The run's summary -----------------------------------------------------------------------------


def summary_markdown(directory: Path) -> str:
    """Every report under `directory`, as the Markdown a workflow run's summary shows."""
    reports = sorted(directory.glob("*.json")) + sorted(directory.glob("*/launch.json"))
    lines = ["### iOS artefacts", ""]
    for path in reports:
        lines += [f"#### {path.relative_to(directory)}", "", "```json",
                  path.read_text().rstrip(), "```", ""]
    if not reports:
        lines.append(f"No report was written under {directory}.")
    return "\n".join(lines) + "\n"


def summary(arguments: argparse.Namespace) -> None:
    text = summary_markdown(arguments.dir)
    destination = os.environ.get("GITHUB_STEP_SUMMARY")
    if destination:
        with open(destination, "a", encoding="utf-8") as sink:
            sink.write(text)
    print(text)


# --- Command line -----------------------------------------------------------------------------------


def parser() -> argparse.ArgumentParser:
    root = argparse.ArgumentParser(description=__doc__.split("\n\n", 1)[0])
    commands = root.add_subparsers(dest="command", required=True)

    packaging = commands.add_parser("package", help="build, package and verify an iOS artefact")
    packaging.add_argument("--target", choices=sorted(TARGETS), default="simulator")
    packaging.add_argument("--sample", choices=sorted(SAMPLES), default="empty")
    packaging.add_argument("--out", type=Path, default=ROOT / "dist" / "ios")
    packaging.add_argument("--jobs", type=int, default=max(1, (os.cpu_count() or 4) - 2))
    packaging.set_defaults(handler=package)

    verifying = commands.add_parser("verify", help="verify a packaged iOS artefact")
    verifying.add_argument("--artefact", type=Path, required=True)
    verifying.add_argument("--target", choices=sorted(TARGETS), required=True)
    verifying.set_defaults(handler=verify)

    launching = commands.add_parser("launch", help="launch the empty sample on a simulator")
    launching.add_argument("--artefact", type=Path, required=True)
    launching.add_argument("--logs", type=Path, default=ROOT / "dist" / "ios" / "simulator")
    launching.add_argument("--timeout", type=float, default=180.0)
    launching.set_defaults(handler=launch)

    summarising = commands.add_parser("summary", help="print every report as Markdown")
    summarising.add_argument("--dir", type=Path, default=ROOT / "dist" / "ios")
    summarising.set_defaults(handler=summary)
    return root


def main(argv: list[str] | None = None) -> int:
    arguments = parser().parse_args(argv)
    try:
        arguments.handler(arguments)
    except (PackageError, subprocess.CalledProcessError) as error:
        print(f"package-ios: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
