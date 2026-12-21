# SPDX-License-Identifier: MIT
"""Compare both shared CloudField captures and the default GPU dome on the same take."""

import argparse
import re
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from horizon_capture_test import measure_horizon  # noqa: E402


def run(sample, root, name, extra):
    frames = root / name
    frames.mkdir()
    return subprocess.run(
        [sample, "--frames", str(frames), "--regions", "4", "--seconds", "2",
         "--fps", "4", "--width", "320", "--height", "180", "--seed", "20260913", *extra],
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, check=False,
    ), frames


def ocean_horizon(sample, root, name, extra):
    """The documented 1280x720 authored-ocean still (frame 15), measured at the horizon."""
    frames = root / name
    frames.mkdir()
    still = root / f"{name}.png"
    result = subprocess.run(
        [sample, "--ocean-world", "samples/10-world/ocean.cyworld", "--seconds", "2",
         "--fps", "30", "--width", "1280", "--height", "720", "--frames", str(frames),
         "--no-frame-files", "--still-frame", "15", "--still", str(still), *extra],
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, check=False,
    )
    if result.returncode != 0 or "RHI validation errors: 0" not in result.stdout:
        raise SystemExit(result.stdout or f"{name}: the ocean still did not capture")
    return measure_horizon(still)


def check_ocean_under_clouds(sample, root):
    """The marched dome is background like the plain one: the sea reaches the same horizon.

    A cloud dome left at its own depth hid the sea beyond its radius, which moved the horizon's
    dark reflected row down and brightened the row where it used to be by about 13 levels.
    """
    _, plain_sea, plain_rim = ocean_horizon(sample, root, "ocean-dome", [])
    _, cloud_sea, cloud_rim = ocean_horizon(sample, root, "ocean-clouds", ["--gpu-clouds"])
    if abs(cloud_rim - plain_rim) > 4 or abs(cloud_sea - plain_sea) > 4:
        raise SystemExit(f"the cloud dome moved the ocean horizon: rim {plain_rim:.1f} -> "
                         f"{cloud_rim:.1f}, distant water {plain_sea:.1f} -> {cloud_sea:.1f}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sample", required=True)
    args = parser.parse_args()
    sample = str(Path(args.sample).resolve())
    with tempfile.TemporaryDirectory(prefix="cy-world-clouds-") as tmp:
        root = Path(tmp)
        for flag in ("--reference-clouds", "--gpu-clouds"):
            refused = subprocess.run(
                [sample, flag, "--headless"],
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, check=False,
            )
            if refused.returncode != 2 or "needs --frames" not in refused.stdout:
                raise SystemExit(refused.stdout or f"headless incorrectly accepted {flag}")

        refused, _ = run(sample, root, "invalid-filter", ["--filter-horizon"])
        if refused.returncode != 2 or "--filter-horizon needs --gpu-clouds" not in refused.stdout:
            raise SystemExit(refused.stdout or "horizon filter accepted the legacy dome")

        reference, ref_dir = run(sample, root, "reference", ["--reference-clouds"])
        if reference.returncode == 3 and "no graphics device answered" in reference.stdout:
            print("No device for the cloud A/B capture; not evaluated.")
            return 3
        baseline, base_dir = run(sample, root, "baseline", [])
        gpu, gpu_dir = run(sample, root, "gpu", ["--gpu-clouds"])
        takes = (
            (baseline, base_dir, "GPU dome; agreement:"),
            (reference, ref_dir, "shared-field CPU reference; agreement:"),
            (gpu, gpu_dir, "shared-field GPU per-pixel march"),
        )
        base_frames = sorted(p.name for p in base_dir.glob("frame_*.png"))
        if len(base_frames) != 8:
            raise SystemExit(baseline.stdout or "the baseline did not produce eight frames")
        digests = []
        for result, directory, path_name in takes:
            if (result.returncode != 0 or f"cloud path: {path_name}" not in result.stdout
                    or "RHI validation errors: 0" not in result.stdout):
                raise SystemExit(result.stdout or f"{path_name}: no valid capture")
            digests.append(re.findall(r"authoritative take digest (0x[0-9A-F]+)", result.stdout))
            frames = sorted(p.name for p in directory.glob("frame_*.png"))
            if frames != base_frames:
                raise SystemExit(f"{path_name}: did not produce all eight corresponding frames")
            if directory != base_dir and all(
                (directory / f).read_bytes() == (base_dir / f).read_bytes() for f in frames
            ):
                raise SystemExit(f"{path_name}: did not change any captured frame")
        density = re.search(r"cloud density: GPU compute; CPU-oracle max error [0-9.]+,"
                            r" ([1-9][0-9]*) occupied probes", gpu.stdout)
        if density is None:
            raise SystemExit(gpu.stdout or "the GPU density pass did not verify occupied voxels")
        if not digests[0] or any(digest != digests[0] for digest in digests):
            raise SystemExit(f"cloud presentation changed the simulation digest: {digests}")
        showcase, showcase_dir = run(sample, root, "showcase", ["--gpu-clouds", "--cloud-showcase"])
        moving_frames = sorted(showcase_dir.glob("frame_*.png"))
        if (showcase.returncode != 0 or "real-time cumulus camera move" not in showcase.stdout
                or "RHI validation errors: 0" not in showcase.stdout or len(moving_frames) != 8
                or moving_frames[0].read_bytes() == moving_frames[-1].read_bytes()):
            raise SystemExit(showcase.stdout or "the cloud showcase did not produce a moving take")
        economical, econ_dir = run(sample, root, "performance",
                                   ["--gpu-clouds", "--cloud-showcase",
                                    "--cloud-quality", "performance"])
        if (economical.returncode != 0 or "376360 voxels, 48 view steps" not in economical.stdout
                or "RHI validation errors: 0" not in economical.stdout
                or len(list(econ_dir.glob("frame_*.png"))) != 8):
            raise SystemExit(economical.stdout or "performance profile did not capture")
        scenario_digest = r"authoritative take digest (0x[0-9A-F]+)"
        if re.findall(scenario_digest, showcase.stdout) != re.findall(scenario_digest, economical.stdout):
            raise SystemExit("changing the cloud quality profile changed the simulation")
        clear, clear_dir = run(sample, root, "clear", ["--gpu-clouds", "--cloud-cover", "clear"])
        covered, covered_dir = run(sample, root, "overcast",
                                   ["--gpu-clouds", "--cloud-cover", "overcast"])
        if (clear.returncode != 0 or covered.returncode != 0
                or "cloud density dispatch: 1 workgroups" not in clear.stdout
                or "ground shadow: off" not in clear.stdout
                or "cloud look: overcast" not in covered.stdout):
            raise SystemExit(clear.stdout + covered.stdout)
        if (len(list(clear_dir.glob("frame_*.png"))) != 8
                or len(list(covered_dir.glob("frame_*.png"))) != 8
                or (clear_dir / "frame_0002.png").read_bytes()
                   == (covered_dir / "frame_0002.png").read_bytes()):
            raise SystemExit("clear and overcast did not produce distinguishable captures")
        filtered, filtered_dir = run(sample, root, "filtered",
                                     ["--gpu-clouds", "--cloud-cover", "clear", "--filter-horizon"])
        if (filtered.returncode != 0 or "RHI validation errors: 0" not in filtered.stdout
                or len(list(filtered_dir.glob("frame_*.png"))) != 8
                or re.findall(scenario_digest, filtered.stdout) != re.findall(scenario_digest, clear.stdout)):
            raise SystemExit(filtered.stdout or "horizon filtering changed the simulation")
        if all((filtered_dir / name).read_bytes() == (clear_dir / name).read_bytes()
               for name in base_frames):
            raise SystemExit("horizon filtering did not change the clear dome")
        invalid = subprocess.run(
            [sample, "--gpu-clouds", "--cloud-coverage", "1.1"],
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, check=False,
        )
        if invalid.returncode != 2 or "--cloud-coverage" not in invalid.stdout:
            raise SystemExit("invalid coverage was accepted")
        check_ocean_under_clouds(sample, root)
    print("Cloud quality, moving showcase, clear-sky fast path, overcast capture and the ocean "
          "horizon under clouds passed.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
