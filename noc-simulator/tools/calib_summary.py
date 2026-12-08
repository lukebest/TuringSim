#!/usr/bin/env python3
"""Print the few facts a paired-run round needs from a canonical event CSV.

Used by the first internal round so the agent reports numbers instead of pasting logs.
Stdlib only.
"""

import argparse
import collections
import csv
import sys
from pathlib import Path


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("csv", type=Path)
    args = ap.parse_args(argv)

    rows = list(csv.DictReader(args.csv.open("r", encoding="utf-8")))
    if not rows:
        print("rows: 0")
        return 0

    ch = collections.Counter(r.get("channel", "NA") for r in rows)
    ev = collections.Counter(r.get("event", "NA") for r in rows)
    tgt = collections.Counter(r.get("addr", "") for r in rows if r.get("addr"))
    cycles = [int(r["cycle"]) for r in rows if r.get("cycle", "").lstrip("-").isdigit()]

    print(f"rows: {len(rows)}")
    print(f"cycles: {min(cycles)}..{max(cycles)}" if cycles else "cycles: n/a")
    chsum = sum(ch.values())
    print("channels: " + " ".join(f"{k}={v}" for k, v in sorted(ch.items())))
    print(f"check: rows={len(rows)} channel_sum={chsum} "
          + ("OK" if chsum == len(rows) else "MISMATCH"))
    pair = collections.Counter((r.get("channel", "NA"), r.get("event", "NA")) for r in rows)
    print("channels x events: " + " ".join(f"{c}/{e}={n}" for (c, e), n in sorted(pair.items())))
    print("events: " + " ".join(f"{k}={v}" for k, v in sorted(ev.items())))
    top = " ".join(f"{k}({v})" for k, v in tgt.most_common(5))
    print(f"targets(top5): {top or '-'}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
