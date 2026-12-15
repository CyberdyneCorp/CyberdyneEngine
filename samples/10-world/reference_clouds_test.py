# SPDX-License-Identifier: MIT
"""Compare the shared CloudField capture and the shipping GPU dome on the same take."""

import argparse
import re
import subprocess
import tempfile
from pathlib import Path


def run(sample, root, name, extra):
    frames = root / name
    frames.mkdir()
    return subprocess.run(
        [sample, "--frames", str(frames), "--regions", "4", "--seconds", "2",
         "--fps", "4", "--width", "320", "--height", "180", "--seed", "20260913", *extra],
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, check=False,
    ), frames


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sample", required=True)
    args = parser.parse_args()
    sample = str(Path(args.sample).resolve())
    with tempfile.TemporaryDirectory(prefix="cy-world-clouds-") as tmp:
        root = Path(tmp)
        refused = subprocess.run(
            [sample, "--reference-clouds", "--headless"],
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, check=False,
        )
        if refused.returncode != 2 or "needs --frames" not in refused.stdout:
            raise SystemExit(refused.stdout or "headless incorrectly accepted a render-only flag")
        reference, ref_dir = run(sample, root, "reference", ["--reference-clouds"])
        if reference.returncode == 3 and "no graphics device answered" in reference.stdout:
            print("No device for the cloud A/B capture; not evaluated.")
            return 3
        baseline, base_dir = run(sample, root, "baseline", [])
        for result, path_name in ((reference, "shared-field CPU reference"), (baseline, "GPU dome")):
            if result.returncode != 0 or f"cloud path: {path_name}; agreement:" not in result.stdout:
                raise SystemExit(result.stdout or f"{path_name}: no capture")
        digests = [re.findall(r"authoritative take digest (0x[0-9A-F]+)", r.stdout)
                   for r in (reference, baseline)]
        if not digests[0] or digests[0] != digests[1]:
            raise SystemExit(f"cloud presentation changed the simulation digest: {digests}")
        names = [sorted(p.name for p in d.glob("frame_*.png")) for d in (ref_dir, base_dir)]
        if len(names[0]) != 8 or names[0] != names[1]:
            raise SystemExit("the two paths did not produce all eight corresponding frames")
        if all((ref_dir / f).read_bytes() == (base_dir / f).read_bytes() for f in names[0]):
            raise SystemExit("the reference path did not change any captured frame")
    print("Both cloud paths drew; the reference changed the image, not the simulation.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
