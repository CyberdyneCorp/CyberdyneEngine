#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Report per-encoder GPU active time from an exported Metal System Trace table."""

import argparse
import collections
import math
import re
import statistics
import sys
import xml.etree.ElementTree as ET


NAMES = ("world water refraction", "world water reflection")
LABEL = re.compile(r":(world water (?:refraction|reflection))(?:\s|$)")


def summarize(path, warmup, min_samples):
    root = ET.parse(path).getroot()
    objects = {element.get("id"): element for element in root.iter() if element.get("id")}

    def value(row, mnemonic, formatted=False):
        element = row[columns[mnemonic]]
        element = objects.get(element.get("ref"), element)
        return (element.get("fmt") if formatted else element.text) or ""

    schema = root.find(".//schema")
    if schema is None or schema.get("name") != "metal-gpu-intervals":
        raise ValueError("expected xctrace metal-gpu-intervals export")
    columns = {col.findtext("mnemonic"): i for i, col in enumerate(schema.findall("col"))}
    passes = collections.defaultdict(list)
    for row in root.iter("row"):
        if value(row, "state", True) != "Active":
            continue
        if value(row, "channel-name", True) not in ("Vertex", "Fragment"):
            continue
        label = value(row, "event-label", True)
        match = LABEL.search(label)
        if not match or "(cy_sample_world (" not in label:
            continue
        start, duration = (int(value(row, key)) for key in ("start", "duration"))
        if duration <= 0:
            continue
        keys = (value(row, "process", True), value(row, "cmdbuffer-id"),
                value(row, "encoder-id"))
        if not all(keys) or "0" in keys:
            continue
        passes[(*keys, match[1])].append((start, start + duration))

    by_name = collections.defaultdict(list)
    for (*_, name), intervals in passes.items():
        # Union active vertex/fragment ranges: do not count overlap twice or include idle gaps.
        ordered = sorted(intervals)
        start, end = ordered[0]
        total = 0
        for begin, finish in ordered[1:]:
            if begin > end:
                total += end - start
                start, end = begin, finish
            else:
                start, end = min(start, begin), max(end, finish)
        by_name[name].append((ordered[0][0], (total + end - start) / 1e6))
    if any(not by_name[name] for name in NAMES):
        raise ValueError("no attributable GPU encoder intervals for one or both water passes")
    results = {}
    for name in NAMES:
        values = sorted(value for _, value in sorted(by_name[name])[warmup:])
        if len(values) < min_samples:
            raise ValueError(f"{name}: need {min_samples} encoders after discarding "
                             f"{warmup}, found {len(values)}")
        p95 = values[math.ceil(len(values) * 0.95) - 1]
        results[name] = len(values), statistics.median(values), p95
    return results


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline")
    parser.add_argument("candidate", nargs="?")
    parser.add_argument("--warmup", type=int, default=5)
    parser.add_argument("--min-samples", type=int, default=30)
    parser.add_argument("--max-regression-pct", type=float,
                        help="fail if either pass's median or p95 regresses by more than this")
    args = parser.parse_args()
    limit = args.max_regression_pct
    if args.warmup < 0 or args.min_samples < 1:
        parser.error("warmup must be nonnegative and min-samples positive")
    if limit is not None and (not args.candidate or not math.isfinite(limit) or limit < 0):
        parser.error("regression gate requires a candidate and a finite nonnegative percentage")
    try:
        baseline = summarize(args.baseline, args.warmup, args.min_samples)
        candidate = (summarize(args.candidate, args.warmup, args.min_samples)
                     if args.candidate else None)
        regressions = []
        for name in NAMES:
            count, median, p95 = baseline[name]
            print(f"{name} baseline: {count} encoders, median {median:.3f} ms, p95 {p95:.3f} ms")
            if candidate is None:
                continue
            count_b, median_b, p95_b = candidate[name]
            if count != count_b:
                raise ValueError(f"{name}: sample counts differ: {count} vs {count_b}")
            median_delta = 100 * (median_b / median - 1)
            p95_delta = 100 * (p95_b / p95 - 1)
            print(f"{name} candidate: {count_b} encoders, median {median_b:.3f} ms "
                  f"({median_delta:+.1f}%), p95 {p95_b:.3f} ms ({p95_delta:+.1f}%)")
            if limit is not None and max(median_delta, p95_delta) > limit:
                regressions.append(name)
        if regressions:
            sys.exit("regression threshold exceeded: " + ", ".join(regressions))
    except (ValueError, KeyError, IndexError, OSError, ET.ParseError) as error:
        sys.exit(str(error))


if __name__ == "__main__":
    main()
