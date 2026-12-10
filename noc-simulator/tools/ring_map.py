#!/usr/bin/env python3
"""Compare the ring each side uses for a target, independent of event pairing.

A canonical CSV already carries (addr, node_role, channel, cycle). This tool
reduces each side to "for target T on die D, which rings carried channel C",
and reports the differences. It answers a different question from event_diff:
not "which cycle diverged" but "did both sides route this target the same way".

Die is recovered from node_role: `d<N>_...` (MoonSim) or `ManyRing_<chip>_<die>_...`
(internal). Usage:

  ring_map.py --ref esl.csv --ext moon.csv [--channel REQ] [--top 20]
"""

import argparse
import collections
import csv
import re
import sys
from pathlib import Path

DIE_MOON = re.compile(r"^d(\d+)_")
DIE_INT = re.compile(r"^ManyRing_\d+_(\d+)_")


def die_of(node_role: str):
    m = DIE_MOON.match(node_role)
    if m:
        return int(m.group(1))
    m = DIE_INT.match(node_role)
    if m:
        return int(m.group(1))
    return None


def ring_of(node_role: str):
    m = re.match(r"^d\d+_r(-?\d+)", node_role)
    if m:
        return int(m.group(1))
    m = re.search(r"ManyRing_\d+_\d+_(-?\d+)", node_role)
    if m:
        return int(m.group(1))
    return None


def load(path: Path, channel: str):
    out = collections.defaultdict(collections.Counter)
    with path.open("r", encoding="utf-8") as f:
        for r in csv.DictReader(f):
            if channel and r.get("channel", "").upper() != channel:
                continue
            node = r.get("node_role", "")
            d, ring = die_of(node), ring_of(node)
            if d is None or ring is None:
                continue
            out[(r.get("addr", ""), d)][ring] += 1
    return out


def fmt(counter):
    return " ".join(f"r{k}:{v}" for k, v in sorted(counter.items()))


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--ref", type=Path, required=True)
    ap.add_argument("--ext", type=Path, required=True)
    ap.add_argument("--channel", default="")
    ap.add_argument("--top", type=int, default=30, help="rows to print (default 30)")
    args = ap.parse_args(argv)

    ref = load(args.ref, args.channel)
    ext = load(args.ext, args.channel)
    keys = sorted(set(ref) | set(ext))
    same = diff = 0
    rows = []
    for k in keys:
        a, b = ref.get(k, collections.Counter()), ext.get(k, collections.Counter())
        ok = set(a) == set(b)
        same += ok
        diff += not ok
        rows.append((k, a, b, ok))

    print(f"targets: {len(keys)}  same-ring {same}  different-ring {diff}")
    print(f"{'addr':>12s} {'die':>3s}  {'ref (internal)':<22s} {'ext (moonsim)':<22s}")
    shown = 0
    for (addr, die), a, b, ok in rows:
        if ok and shown >= args.top:
            continue
        mark = " " if ok else "*"
        print(f"{mark}{addr:>11s} {die:>3d}  {fmt(a):<22s} {fmt(b):<22s}")
        shown += 1
        if shown >= args.top:
            break
    return 0 if diff == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
