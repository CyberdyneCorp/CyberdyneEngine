#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""The part of `just env-doctor` that is about things found on disk rather than on PATH.

`developer-workflow-and-just`, "Environment diagnosis", names the shader compiler, the graphics
validation layers and the platform software development kits beside the compilers. Each is reported
in the doctor's own line format: present or not, the version found, the version the engine needs,
and how to correct it. All three are ADVISORY, because the engine builds without them: the shader
compiler is built from the pinned source, the layers only add checking to a development run, and a
platform kit is needed only for that platform.

    python3 tools/workflow/doctor.py <linux|macos|windows>

The validation layers are searched where the Vulkan loader searches, in its order, so a layer this
reports is a layer the engine will get.
"""

from __future__ import annotations

import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

REPOSITORY = Path(__file__).resolve().parents[2]
VALIDATION_LAYER = "VK_LAYER_KHRONOS_validation"
# src/backends/rhi/vulkan/src/vulkan_common.h: kInstanceApiVersion. Layers older than the API the
# instance asks for report its core entry points as errors.
VALIDATION_MINIMUM = "1.3"
# just/targets.toml: "Xcode 27 or newer".
IOS_SDK_MINIMUM = "27"

VALIDATION_HINT = {
    "linux": "sudo apt install vulkan-validationlayers",
    "macos": "brew install vulkan-validationlayers",
    "windows": "winget install KhronosGroup.VulkanSDK",
}


def report(state: str, name: str, version: str, detail: str, correction: str = "") -> None:
    print(f"  {state:<9} {name:<13} {version:<12} {detail}")
    if correction:
        print(f"             install it with: {correction}")


def at_least(version: str, minimum: str) -> bool:
    def numbers(text: str) -> list[int]:
        return [int(part) for part in re.findall(r"\d+", text)]

    found, needed = numbers(version), numbers(minimum)
    width = max(len(found), len(needed))
    return found + [0] * (width - len(found)) >= needed + [0] * (width - len(needed))


def output_of(command: list[str]) -> str:
    """What a tool prints, or nothing when it is absent or fails."""
    if shutil.which(command[0]) is None:
        return ""
    finished = subprocess.run(command, capture_output=True, text=True, check=False)
    return (finished.stdout + finished.stderr).strip() if finished.returncode == 0 else ""


# --- The shader compiler --------------------------------------------------------------------------


def pinned_slang() -> str:
    sys.path.insert(0, str(REPOSITORY / "tools" / "deps"))
    from manifest import load  # noqa: E402  (after the path insert, deliberately)

    return next(entry.version for entry in load() if entry.name == "slang")


def check_slang() -> None:
    pin = pinned_slang()
    found = re.search(r"\d+(?:\.\d+)+", output_of(["slangc", "-v"]))
    if not found:
        report("ok", "slangc", pin, "built from the source deps/manifest.toml pins (CY_SHADER_SLANG); "
                                    "nothing to install")
    elif found[0] == pin:
        report("ok", "slangc", pin, f"{shutil.which('slangc')}  (pinned {pin})")
    else:
        report("advisory", "slangc", found[0],
               f"{shutil.which('slangc')}; deps/manifest.toml pins {pin}")
        print("             no recipe uses the one on PATH: `just build-shaders` runs the pinned one,")
        print("             and a shader checked by hand with this one may differ.")


# --- Graphics validation --------------------------------------------------------------------------


def layer_directories(platform: str) -> list[Path]:
    environment = os.environ
    listed = [environment.get(name, "") for name in ("VK_LAYER_PATH", "VK_ADD_LAYER_PATH")]
    directories = [Path(part) for value in listed for part in value.split(os.pathsep) if part]
    sdk = environment.get("VULKAN_SDK", "")
    if platform == "windows":
        return directories + ([Path(sdk) / "Bin"] if sdk else [])
    if sdk:
        directories.append(Path(sdk) / "share" / "vulkan" / "explicit_layer.d")
    data_home = environment.get("XDG_DATA_HOME") or str(Path.home() / ".local" / "share")
    data_dirs = environment.get("XDG_DATA_DIRS") or "/usr/local/share:/usr/share"
    roots = [data_home, "/etc", *data_dirs.split(":")]
    if platform == "macos":
        roots += ["/opt/homebrew/share", "/usr/local/share"]
    return directories + [Path(root) / "vulkan" / "explicit_layer.d" for root in roots if root]


def find_validation_layer(directories: list[Path]) -> tuple[Path, str] | None:
    for directory in directories:
        for path in sorted(directory.glob("*.json")) if directory.is_dir() else []:
            try:
                document = json.loads(path.read_text(encoding="utf-8"))
            except (OSError, ValueError):
                continue
            for layer in document.get("layers", [document.get("layer", {})]):
                if layer.get("name") == VALIDATION_LAYER:
                    return path, layer.get("api_version", "0")
    return None


def check_validation(platform: str) -> None:
    correction = VALIDATION_HINT.get(platform, "the Vulkan SDK, https://vulkan.lunarg.com")
    if platform == "macos":
        report("ok", "validation", "system", "Metal's own, enabled by MTL_DEBUG_LAYER=1")
        return
    found = find_validation_layer(layer_directories(platform))
    if found is None:
        report("advisory", "validation", "-", f"{VALIDATION_LAYER} is not installed", correction)
        print("             without it a development run reports no Vulkan validation errors.")
        return
    path, version = found
    if at_least(version, VALIDATION_MINIMUM):
        report("ok", "validation", version, str(path))
    else:
        report("advisory", "validation", version, f"{path}  (needs {VALIDATION_MINIMUM} or later)",
               correction)


# --- Platform kits --------------------------------------------------------------------------------


def check_macos_kits() -> None:
    desktop = output_of(["xcrun", "--sdk", "macosx", "--show-sdk-version"])
    if desktop:
        report("ok", "macOS SDK", desktop, "what the engine and the editor build against")
    else:
        report("advisory", "macOS SDK", "-", "xcrun finds no macOS SDK", "xcode-select --install")
    mobile = output_of(["xcrun", "--sdk", "iphoneos", "--show-sdk-version"])
    correction = "Xcode, from the App Store; the command line tools alone have no iOS SDK"
    if not mobile:
        report("advisory", "iOS SDK", "-", "needed only for `just build-ios`", correction)
    elif at_least(mobile, IOS_SDK_MINIMUM):
        report("ok", "iOS SDK", mobile, "for `just build-ios`")
    else:
        report("advisory", "iOS SDK", mobile,
               f"for `just build-ios`  (needs {IOS_SDK_MINIMUM} or later)", correction)


def check_windows_kit() -> None:
    version = os.environ.get("WindowsSDKVersion", "").strip("\\")
    if version:
        report("ok", "Windows SDK", version, os.environ.get("WindowsSdkDir", ""))
        return
    report("advisory", "Windows SDK", "-", "this shell is not a Developer Command Prompt",
           "winget install Microsoft.VisualStudio.2022.BuildTools, then open its prompt")


def check_linux_kit() -> None:
    """The one kit a Linux host uses for another platform: the ARM64 cross compiler."""
    compiler = "aarch64-linux-gnu-g++"
    found = re.search(r"\d+(?:\.\d+)+", output_of([compiler, "-dumpfullversion"]))
    if not found:
        report("advisory", "arm64 kit", "-", "needed only for `--platform linux-arm64`",
               "sudo apt install g++-aarch64-linux-gnu")
    elif at_least(found[0], "13"):
        report("ok", "arm64 kit", found[0], f"{shutil.which(compiler)}, for `--platform linux-arm64`")
    else:
        report("advisory", "arm64 kit", found[0], f"{shutil.which(compiler)}  (needs 13 or later)",
               "sudo apt install g++-13-aarch64-linux-gnu")


KITS = {"linux": check_linux_kit, "macos": check_macos_kits, "windows": check_windows_kit}


def main(arguments: list[str]) -> int:
    if len(arguments) != 1:
        print("usage: doctor.py <linux|macos|windows>", file=sys.stderr)
        return 2
    platform = arguments[0]
    print()
    check_slang()
    check_validation(platform)
    KITS.get(platform, lambda: None)()
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
