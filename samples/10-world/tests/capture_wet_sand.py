# SPDX-License-Identifier: MIT
"""Compare two cy_sample_world builds on a Metal host with the same content."""
import argparse
import csv
import math
from pathlib import Path
import re
import shutil
import statistics
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[3]
COMMON = """--water-detail --water-shore-fixture --water-coastal-swash
--water-coastal-spray --water-breaker-variation --water-shore-daylight
--width 1920 --height 1080 --seconds 4 --fps 30 --seed 0x100D5EEDC0DE""".split()


def report(csv_path):
    with csv_path.open() as stream:
        rows = list(csv.DictReader(stream))
    for key in ("gpu_milliseconds", "water_gpu_milliseconds", "stage_build_ms"):
        values = sorted(float(row[key]) for row in rows if row.get(key))
        if len(values) != 120 or not all(math.isfinite(x) and x > 0 for x in values):
            print(key, "unavailable or incomplete")
            continue
        print(key, "median", statistics.median(values), "p95", values[113])


def capture(binary, folder, extra, clip):
    folder.mkdir()
    budget = folder / "frames.csv"
    command = [binary.resolve(), *COMMON, *extra, "--budget", budget,
               "--frames", folder, "--still-frame", "53", "--still", folder / "53.png"]
    if not clip:
        command.append("--no-frame-files")
    result = subprocess.run(command, cwd=ROOT, text=True, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, check=False)
    log = folder / "sample.log"
    log.write_text(result.stdout)
    digest = re.search(r"authoritative take digest (0x[0-9A-F]+)", result.stdout)
    required = ["backend: metal", "Apple M3 Pro", "1920x1080", "RHI validation errors: 0"]
    if (result.returncode or not digest or not (folder / "53.png").is_file()
            or not all(marker in result.stdout for marker in required)):
        raise SystemExit(f"Missing or invalid Metal take. See {log}")
    # A headless take skips Stage::shoot, including the pre-advance warmup.
    with budget.open() as stream:
        frames = list(csv.DictReader(stream))
    if ("active cells after warmup" not in result.stdout or len(frames) != 120
            or any(int(row["triangles"]) <= 0 for row in frames)):
        raise SystemExit(f"Missing render warmup or incomplete draw sequence. See {log}")
    if clip and len(list(folder.glob("frame_*.png"))) != 120:
        raise SystemExit(f"Incomplete sequence in {folder}")
    print(folder.name, digest[1])
    report(budget)
    return digest[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before", type=Path)
    parser.add_argument("after", type=Path)
    parser.add_argument("--clip", action="store_true")
    parser.add_argument("--contour", action="store_true",
                        help="Enable wet sand in both builds to isolate shoreline coverage")
    args = parser.parse_args()
    out = Path(tempfile.mkdtemp(prefix="wet-sand-"))
    print(out, flush=True)
    baseline = ["--water-wet-sand"] if args.contour else []
    before = capture(args.before, out / "before", baseline, args.clip)
    after = capture(args.after, out / "after", ["--water-wet-sand"], args.clip)
    if before != after:
        raise SystemExit("Authoritative digests differ")
    if args.clip and shutil.which("ffmpeg"):
        subprocess.run(["ffmpeg", "-framerate", "30", "-i", "before/frame_%04d.png",
                        "-framerate", "30", "-i", "after/frame_%04d.png",
                        "-filter_complex", "hstack", "-pix_fmt", "yuv420p",
                        "-c:v", "libx264", "-crf", "16", "comparison.mp4"], cwd=out, check=True)


if __name__ == "__main__":
    main()
