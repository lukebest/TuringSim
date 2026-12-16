#!/usr/bin/env python3
"""Normalise an AICore->NoC stimulus dump into the form the injector reads.

Input (internal dump, 11 columns):
  cycle,node(chip.die.ring.cs),port(portId.niPort.sub),channel,
  srcid,tgtid,txnid,opcode,addr,size,snpattr

Output (one row per injected request):
  cycle,die,port,channel,sub,srcid,tgtid,txnid,opcode,addr,size_bytes

`size` in the input is log2(bytes) (6 -> 64 B); the output carries bytes so the
injector does not have to know that convention. Channel is normalised to the
fabric's index order (REQ=0, RSP=1, SNP=2, DAT=3).

Stdlib only.
"""

import argparse
import csv
import sys
from pathlib import Path

CHANNELS = {"REQ": 0, "RSP": 1, "SNP": 2, "DAT": 3}
HEADER = "cycle,die,port,channel,sub,srcid,tgtid,txnid,opcode,addr,size_bytes"


def parse_hex(v: str) -> int:
    return int(v.strip(), 16)


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("src", type=Path)
    ap.add_argument("--out", type=Path, required=True)
    args = ap.parse_args(argv)

    rows = []
    bad = 0
    with args.src.open("r", encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            c = [x.strip() for x in line.split(",")]
            if len(c) < 10:
                bad += 1
                continue
            try:
                cycle = int(c[0])
                node = c[1].split(".")          # chip.die.ring.cs
                die = int(node[1])
                port_field = c[2].split(".")     # portId.niPort.sub
                port = parse_hex(port_field[0]) & 0xFFFF
                sub = int(port_field[2]) if len(port_field) > 2 else 0
                ch = CHANNELS[c[3].strip().upper()]
                src = parse_hex(c[4]) & 0xFFFF
                tgt = parse_hex(c[5]) & 0xFFFF
                txn = parse_hex(c[6]) & 0xFFFF
                op = parse_hex(c[7]) & 0xFFFF
                addr = parse_hex(c[8])
                size_log2 = int(c[9], 0)
                size_bytes = 1 << size_log2
            except (ValueError, IndexError):
                bad += 1
                continue
            rows.append([cycle, die, port, ch, sub, src, tgt, txn, op, hex(addr), size_bytes])

    rows.sort(key=lambda r: (r[0], r[1], r[2]))
    args.out.parent.mkdir(parents=True, exist_ok=True)
    with args.out.open("w", encoding="utf-8") as f:
        f.write(HEADER + "\n")
        for r in rows:
            f.write(",".join(str(x) for x in r) + "\n")

    ports = {(r[1], r[2]) for r in rows}
    cycles = [r[0] for r in rows] or [0]
    print(f"[OK] {len(rows)} requests, {len(ports)} ports, cycles {min(cycles)}..{max(cycles)}"
          f"{f', {bad} bad lines' if bad else ''} -> {args.out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
