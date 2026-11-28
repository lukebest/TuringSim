#!/usr/bin/env python3
"""Compare two ESL-format route dumps.

Ports are normalized with ``& 0xfff`` so a die-qualified ESL id matches a bare
port id. Routes are keyed by ``(src, dst)``. A route matches when ``select``
and the ordered path list are identical. Exit status is 0 only when nothing
is missing, extra, or different.
"""

import argparse
import re
import sys

LINE = re.compile(
    r"src:\s*0x([0-9a-fA-F]+),\s*dst:\s*0x([0-9a-fA-F]+),\s*router:\s*(<reachable=1,select=\d+,path=\[.*\]>)"
)
PORT_MASK = 0xFFF


def load(path):
    routes = {}
    with open(path, "r", encoding="utf-8", errors="replace") as f:
        for lineno, line in enumerate(f, 1):
            line = line.strip()
            if not line:
                continue
            m = LINE.search(line)
            if not m:
                raise SystemExit(f"{path}:{lineno}: unrecognized route line")
            key = (int(m.group(1), 16) & PORT_MASK, int(m.group(2), 16) & PORT_MASK)
            routes[key] = m.group(3)
    return routes


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("ours", help="dump produced by ring_route_dump")
    p.add_argument("esl", help="ESL {module}_router_<channel>.txt")
    p.add_argument("--show", type=int, default=8, help="mismatches to print")
    args = p.parse_args()

    ours = load(args.ours)
    esl = load(args.esl)
    missing = sorted(set(esl) - set(ours))
    extra = sorted(set(ours) - set(esl))
    mismatch = sorted(k for k in set(ours) & set(esl) if ours[k] != esl[k])

    print(
        f"ours={len(ours)} esl={len(esl)} missing={len(missing)} "
        f"extra={len(extra)} mismatch={len(mismatch)}"
    )
    for label, keys, table in (
        ("missing", missing, esl),
        ("extra", extra, ours),
    ):
        for src, dst in keys[: args.show]:
            print(f"  {label} src=0x{src:x} dst=0x{dst:x} {table[(src, dst)][:180]}")
    for src, dst in mismatch[: args.show]:
        print(f"  mismatch src=0x{src:x} dst=0x{dst:x}")
        print(f"    ours: {ours[(src, dst)][:220]}")
        print(f"    esl:  {esl[(src, dst)][:220]}")
    return 1 if missing or extra or mismatch else 0


if __name__ == "__main__":
    sys.exit(main())
