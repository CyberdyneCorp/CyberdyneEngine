#!/usr/bin/env python3
"""Report per-encoder GPU active time from an exported Metal System Trace table."""

import collections
import re
import statistics
import sys
import xml.etree.ElementTree as ET


NAMES = ("world water refraction", "world water reflection")
LABEL = re.compile(r":(world water (?:refraction|reflection))(?:\s|$)")


def summarize(path):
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
        by_name[name].append((total + end - start) / 1e6)
    if any(not by_name[name] for name in NAMES):
        raise ValueError("no attributable GPU encoder intervals for one or both water passes")
    for name in NAMES:
        values = by_name[name]
        print(f"{name}: {len(values)} encoders, median {statistics.median(values):.3f} ms")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit("usage: metal_trace_water.py <metal-gpu-intervals.xml>")
    try:
        summarize(sys.argv[1])
    except (ValueError, KeyError, IndexError, OSError, ET.ParseError) as error:
        sys.exit(str(error))
