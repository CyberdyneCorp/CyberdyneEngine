#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Regression tests for tools/ship/package_ios.py — the iOS artefact checks of M11.e's spike.

Every check here runs on any host: the bundles are fabricated, with a Mach-O header written byte by
byte, so the verifier that decides whether a hosted runner's archive is an installable iOS
application is itself tested on every pull request rather than only on the macOS runner.
"""

from __future__ import annotations

import os
import plistlib
import struct
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import package_ios as ios  # noqa: E402

CPU_X86_64 = 0x01000007
SIMULATOR, DEVICE = ios.TARGETS["simulator"], ios.TARGETS["device"]


def encode(major: int, minor: int, patch: int = 0) -> int:
    return (major << 16) | (minor << 8) | patch


def thin_macho(platform: int, cpu: int = ios.CPU_TYPE_ARM64, minos: int = encode(17, 0),
               with_build_version: bool = True) -> bytes:
    """A 64-bit Mach-O header with one unrelated load command and, optionally, LC_BUILD_VERSION."""
    commands = struct.pack("<2I", 0x2, 24) + bytes(16)  # LC_SYMTAB, skipped by the reader
    count = 1
    if with_build_version:
        commands += struct.pack("<6I", ios.LC_BUILD_VERSION, 24, platform, minos, encode(18, 2),
                                0)
        count += 1
    header = struct.pack("<7I", ios.MH_MAGIC_64, cpu, 0, 2, count, len(commands), 0)
    return header + struct.pack("<I", 0) + commands


def fat_macho(*slices: bytes) -> bytes:
    header = struct.pack(">2I", ios.FAT_MAGIC, len(slices))
    offset = 4096
    table, body = b"", b""
    for piece in slices:
        cpu = struct.unpack_from("<I", piece, 4)[0]
        table += struct.pack(">5I", cpu, 0, offset + len(body), len(piece), 12)
        body += piece
    return (header + table).ljust(offset, b"\0") + body


def make_app(directory: Path, executable: bytes, **overrides: object) -> Path:
    app = directory / "cy_sample_empty_ios.app"
    app.mkdir(parents=True)
    info = {"CFBundlePackageType": "APPL", "CFBundleIdentifier": "com.cyberdyne.engine.empty",
            "CFBundleExecutable": "cy_sample_empty_ios", "CFBundleShortVersionString": "1.0",
            "LSRequiresIPhoneOS": True, **overrides}
    with (app / "Info.plist").open("wb") as sink:
        plistlib.dump(info, sink)
    binary = app / "cy_sample_empty_ios"
    binary.write_bytes(executable)
    binary.chmod(0o755)
    return app


class MachOTests(unittest.TestCase):
    def test_a_simulator_slice_is_a_simulator_executable_and_not_a_device_one(self) -> None:
        slices = ios.macho_slices(thin_macho(7))
        self.assertEqual(ios.slice_problems(slices, SIMULATOR), [])
        self.assertEqual(ios.slice_problems(slices, DEVICE),
                         ["a slice is built for iossimulator, not ios"])

    def test_a_device_slice_is_refused_by_the_simulator_target(self) -> None:
        slices = ios.macho_slices(thin_macho(2))
        self.assertEqual(ios.slice_problems(slices, DEVICE), [])
        self.assertIn("a slice is built for ios, not iossimulator",
                      ios.slice_problems(slices, SIMULATOR))

    def test_an_intel_slice_is_refused(self) -> None:
        slices = ios.macho_slices(thin_macho(7, cpu=CPU_X86_64))
        self.assertIn("a slice is cpu-0x1000007, not arm64", ios.slice_problems(slices, SIMULATOR))

    def test_a_deployment_target_below_the_minimum_is_refused(self) -> None:
        slices = ios.macho_slices(thin_macho(2, minos=encode(16, 4)))
        self.assertEqual(slices[0].minos, (16, 4, 0))
        self.assertEqual(ios.slice_problems(slices, DEVICE),
                         ["a slice targets iOS 16.4.0, below 17.0"])

    def test_every_slice_of_a_universal_file_is_judged(self) -> None:
        slices = ios.macho_slices(fat_macho(thin_macho(7), thin_macho(7, cpu=CPU_X86_64)))
        self.assertEqual(len(slices), 2)
        self.assertEqual(len(ios.slice_problems(slices, SIMULATOR)), 1)

    def test_an_executable_without_a_build_version_has_no_known_platform(self) -> None:
        with self.assertRaisesRegex(ios.PackageError, "no LC_BUILD_VERSION"):
            ios.macho_slices(thin_macho(2, with_build_version=False))

    def test_a_file_that_is_not_mach_o_is_refused(self) -> None:
        with self.assertRaisesRegex(ios.PackageError, "not a 64-bit Mach-O"):
            ios.macho_slices(b"\x7fELF" + bytes(60))


class BundleTests(unittest.TestCase):
    def test_a_complete_bundle_reports_its_facts(self) -> None:
        with tempfile.TemporaryDirectory() as scratch:
            facts = ios.verify_bundle(make_app(Path(scratch), thin_macho(7)), SIMULATOR)
        self.assertEqual(facts.bundle_identifier, "com.cyberdyne.engine.empty")
        self.assertEqual((facts.platform, facts.minimum_os, facts.sdk),
                         ("iossimulator", "17.0.0", "18.2.0"))
        self.assertEqual(facts.architectures, ["arm64"])
        self.assertGreater(facts.bundle_bytes, facts.executable_bytes)

    def test_an_unexpanded_bundle_identifier_is_refused(self) -> None:
        with tempfile.TemporaryDirectory() as scratch:
            app = make_app(Path(scratch), thin_macho(7),
                           CFBundleIdentifier="$(PRODUCT_BUNDLE_IDENTIFIER)")
            with self.assertRaisesRegex(ios.PackageError, "unexpanded build setting"):
                ios.verify_bundle(app, SIMULATOR)

    def test_an_executable_the_plist_names_but_the_bundle_lacks_is_refused(self) -> None:
        with tempfile.TemporaryDirectory() as scratch:
            app = make_app(Path(scratch), thin_macho(7), CFBundleExecutable="elsewhere")
            with self.assertRaisesRegex(ios.PackageError, "not in the bundle"):
                ios.verify_bundle(app, SIMULATOR)

    def test_a_bundle_that_is_not_an_application_is_refused(self) -> None:
        with tempfile.TemporaryDirectory() as scratch:
            app = make_app(Path(scratch), thin_macho(7), CFBundlePackageType="FMWK",
                           LSRequiresIPhoneOS=False)
            with self.assertRaises(ios.PackageError) as raised:
                ios.verify_bundle(app, SIMULATOR)
        self.assertIn("CFBundlePackageType is not APPL", str(raised.exception))
        self.assertIn("LSRequiresIPhoneOS is not true", str(raised.exception))


class ArchiveTests(unittest.TestCase):
    def test_a_device_archive_is_an_ipa_with_the_bundle_under_payload(self) -> None:
        with tempfile.TemporaryDirectory() as scratch:
            root = Path(scratch)
            ipa = root / "out" / "app.ipa"
            ios.write_archive(make_app(root / "build", thin_macho(2)), ipa, DEVICE)
            with zipfile.ZipFile(ipa) as archive:
                names = archive.namelist()
                mode = archive.getinfo("Payload/cy_sample_empty_ios.app/cy_sample_empty_ios")
            app, facts = ios.verify_archive(ipa, DEVICE, root / "unpacked")
            self.assertTrue(all(name.startswith("Payload/cy_sample_empty_ios.app/")
                                for name in names))
            self.assertEqual((mode.external_attr >> 16) & 0o777, 0o755)
            self.assertTrue(app.joinpath("cy_sample_empty_ios").stat().st_mode & 0o100)
            self.assertEqual(facts.platform, "ios")

    def test_packaging_the_same_bundle_twice_gives_the_same_bytes(self) -> None:
        with tempfile.TemporaryDirectory() as scratch:
            root = Path(scratch)
            app = make_app(root / "build", thin_macho(7))
            ios.write_archive(app, root / "first.zip", SIMULATOR)
            for path in app.rglob("*"):
                os.utime(path, (86400 * 365 * 20, 86400 * 365 * 20))
            ios.write_archive(app, root / "second.zip", SIMULATOR)
            self.assertEqual((root / "first.zip").read_bytes(), (root / "second.zip").read_bytes())

    def test_a_simulator_archive_is_not_accepted_as_a_device_ipa(self) -> None:
        with tempfile.TemporaryDirectory() as scratch:
            root = Path(scratch)
            archive = root / "app.zip"
            ios.write_archive(make_app(root / "build", thin_macho(7)), archive, SIMULATOR)
            with self.assertRaisesRegex(ios.PackageError, "expected one .app under Payload/"):
                ios.verify_archive(archive, DEVICE, root / "unpacked")

    def test_an_archive_escaping_its_directory_is_refused(self) -> None:
        with tempfile.TemporaryDirectory() as scratch:
            root = Path(scratch)
            archive = root / "evil.ipa"
            with zipfile.ZipFile(archive, "w") as sink:
                sink.writestr("../escaped", b"x")
            with self.assertRaisesRegex(ios.PackageError, "unsafe path"):
                ios.verify_archive(archive, DEVICE, root / "unpacked")
            self.assertFalse((root / "escaped").exists())

    def test_an_artefact_name_carries_platform_architecture_configuration_and_version(
            self) -> None:
        empty = ios.SAMPLES["empty"]
        self.assertEqual(ios.artefact_name(empty, DEVICE, "0.9.0"),
                         "CyberdyneEmpty-0.9.0-ios-arm64-development-unsigned.ipa")
        self.assertEqual(ios.artefact_name(empty, SIMULATOR, "0.9.0"),
                         "CyberdyneEmpty-0.9.0-iossimulator-arm64-development.zip")


class LaunchTests(unittest.TestCase):
    READY = "CY_IOS_EMPTY_READY display=ios-uikit platform=ios window=1 trace=/x/00-empty.cytrace"

    def test_a_finished_run_is_read_from_its_two_lines(self) -> None:
        report = ios.parse_report(["noise", self.READY,
                                   "CY_IOS_EMPTY_DONE frames=120 ticks=119 trace_bytes=4096 exit=0"])
        self.assertIsNotNone(report)
        self.assertEqual(ios.report_problems(report), [])

    def test_a_trace_path_with_a_space_is_read_whole(self) -> None:
        # The iOS user data directory is Library/Application Support/: splitting on spaces read
        # the path as ".../Library/Application" and the trace check passed on half a path.
        path = "/data/Library/Application Support/00-empty.cytrace"
        report = ios.parse_report([
            f"CY_IOS_EMPTY_READY display=ios-uikit platform=ios window=1 trace={path}",
            "CY_IOS_EMPTY_DONE frames=120 ticks=119 trace_bytes=4096 exit=0"])
        self.assertEqual(report["trace"], path)
        self.assertEqual(report["window"], "1")
        self.assertEqual(ios.report_problems(report), [])

    def test_a_run_that_has_not_finished_is_not_a_report(self) -> None:
        self.assertIsNone(ios.parse_report([self.READY]))

    def test_a_short_run_or_a_runtime_that_never_stepped_is_refused(self) -> None:
        report = ios.parse_report([self.READY, "CY_IOS_EMPTY_DONE frames=12 ticks=0 trace_bytes=4096 exit=0"])
        problems = ios.report_problems(report)
        self.assertIn("frames='12', expected '120'", problems)
        self.assertIn("ticks='0': the runtime never stepped", problems)

    def test_a_run_that_wrote_no_trace_is_refused(self) -> None:
        # Run 48131044897: the iOS port handed out a user data directory that did not exist, so
        # the trace could not be created. A run that starts without one must not pass either.
        untraced = self.READY.replace("trace=/x/00-empty.cytrace", "trace=none")
        for ready, written in ((untraced, "0"), (self.READY, "0"), (untraced, "4096")):
            report = ios.parse_report(
                [ready, f"CY_IOS_EMPTY_DONE frames=120 ticks=9 trace_bytes={written} exit=0"])
            self.assertEqual(len(ios.report_problems(report)), 1, (ready, written))
            self.assertIn("nothing was written", ios.report_problems(report)[0])

    def test_a_run_on_another_display_is_refused(self) -> None:
        ready = self.READY.replace("ios-uikit", "headless")
        report = ios.parse_report([ready, "CY_IOS_EMPTY_DONE frames=120 ticks=9 trace_bytes=4096 exit=0"])
        self.assertEqual(ios.report_problems(report),
                         ["display='headless', expected 'ios-uikit'"])

    def test_the_newest_supported_iphone_is_chosen(self) -> None:
        runtime = "com.apple.CoreSimulator.SimRuntime.iOS-{}"
        listing = {"devices": {
            runtime.format("16-4"): [{"name": "iPhone 14", "udid": "old", "isAvailable": True}],
            runtime.format("17-5"): [{"name": "iPhone 15", "udid": "mid", "isAvailable": True}],
            runtime.format("18-4"): [{"name": "iPad Air", "udid": "tablet", "isAvailable": True}],
            runtime.format("18-2"): [
                {"name": "iPhone 16", "udid": "gone", "isAvailable": False},
                {"name": "iPhone 16 Pro", "udid": "new", "isAvailable": True}],
            "com.apple.CoreSimulator.SimRuntime.watchOS-11-2": [
                {"name": "iPhone-like watch", "udid": "watch", "isAvailable": True}],
        }}
        self.assertEqual(ios.choose_simulator(listing)[:2], ("new", "iPhone 16 Pro"))

    def test_no_supported_iphone_is_an_error_naming_the_minimum(self) -> None:
        listing = {"devices": {"com.apple.CoreSimulator.SimRuntime.iOS-16-4": [
            {"name": "iPhone 14", "udid": "old", "isAvailable": True}]}}
        with self.assertRaisesRegex(ios.PackageError, "iOS 17 or newer"):
            ios.choose_simulator(listing)


class SummaryTests(unittest.TestCase):
    def test_every_report_is_in_the_summary_and_an_empty_directory_says_so(self) -> None:
        with tempfile.TemporaryDirectory() as scratch:
            root = Path(scratch)
            self.assertIn("No report was written", ios.summary_markdown(root))
            (root / "a.ipa.json").write_text('{"artefact_bytes": 1}\n')
            (root / "simulator").mkdir()
            (root / "simulator" / "launch.json").write_text('{"exit": "0"}\n')
            text = ios.summary_markdown(root)
        self.assertIn("#### a.ipa.json", text)
        self.assertIn("#### simulator/launch.json", text)
        self.assertIn('{"exit": "0"}', text)
        self.assertNotIn("No report was written", text)


if __name__ == "__main__":
    unittest.main(verbosity=2)
