#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Compare cloud profiles under a matched 1080p camera move, without PNG encoding."""

from __future__ import annotations

import argparse
import csv
import math
import re
import statistics
import subprocess
import tempfile
from pathlib import Path

TIERS = ("performance", "balanced", "cinematic")
FRAMES = 48
DIGEST = re.compile(r"authoritative take digest (0x[0-9A-F]+)")


def benchmark(sample: Path, work: Path) -> list[dict[str, object]]:
    measurements: dict[str, list[list[dict[str, str]]]] = {tier: [] for tier in TIERS}
    digests: set[str] = set()
    # Rotate the tiers so warm-up and system activity do not always affect one tier first.
    for index in range(3):
        for tier in TIERS[index:] + TIERS[:index]:
            budget = work / f"{index}-{tier}.csv"
            take = subprocess.run(
                [str(sample), "--frames", str(work), "--no-frame-files", "--regions", "8",
                 "--seconds", "2", "--fps", "24", "--width", "1920", "--height", "1080",
                 "--seed", "20260913", "--gpu-clouds", "--cloud-showcase",
                 "--cloud-quality", tier, "--budget", str(budget)],
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, check=False,
            )
            found = DIGEST.search(take.stdout)
            if (take.returncode != 0 or found is None
                    or "RHI validation errors: 0" not in take.stdout):
                raise RuntimeError(take.stdout or f"{tier}: no valid graphics capture")
            digests.add(found[1])
            with budget.open(newline="", encoding="utf-8") as file:
                rows = list(csv.DictReader(file))
            if len(rows) != FRAMES:
                raise RuntimeError(f"{tier}: expected {FRAMES} timings per run")
            measurements[tier].append(rows)
    if len(digests) != 1:
        raise RuntimeError("changing profile changed the authoritative take")

    reports = []
    for tier in TIERS:
        runs = measurements[tier]
        times = [sorted(float(row["frame_ms"]) for row in run) for run in runs]
        p95 = [run[math.ceil(0.95 * len(run)) - 1] for run in times]
        cpu = [float(row["cloud_prepare_milliseconds"]) for run in runs for row in run]
        gpu = [float(row["cloud_density_gpu_milliseconds"]) for run in runs for row in run
               if row["cloud_density_gpu_milliseconds"]]
        reports.append({
            "tier": tier,
            "frames": FRAMES * len(runs),
            "median_run_p95_ms": round(statistics.median(p95), 2),
            "median_frame_ms": round(statistics.median(map(statistics.median, times)), 2),
            "worst_frame_ms": round(max(map(max, times)), 2),
            "cloud_prepare_median_ms": round(statistics.median(cpu), 4),
            "cloud_density_gpu_median_ms": round(statistics.median(gpu), 4) if gpu else "",
            "simulation_digest": next(iter(digests)),
        })
    return reports


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sample", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="cy-cloud-profiles-") as directory:
        try:
            rows = benchmark(args.sample.resolve(), Path(directory))
        except (OSError, RuntimeError, ValueError, KeyError) as error:
            parser.exit(1, f"{error}\n")
    with args.output.open("w", newline="", encoding="utf-8") as file:
        writer = csv.DictWriter(file, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
