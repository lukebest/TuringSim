#!/usr/bin/env python3
"""Convert MoonSim's fabric flit trace into the canonical event CSV.

Reads `flit.csv` written by fabric::FlitTrace (see
noc-simulator/include/fabric/FlitTrace.h) and maps it onto the eight canonical fields so
event_diff.py can compare it against an ESL-side log normalised by esl_shim.py.

Only the fields that exist in the trace are produced. `eject_fail` is emitted as 0 until
the ring trace carries an eject-failure column; a probe that depends on deflection counts
must not use this converter as evidence.

Stdlib only.
"""

import argparse
import csv
import sys
from pathlib import Path
from typing import Any, Dict, List, Optional, Sequence

from event_diff import CANONICAL_FIELDS
from esl_shim import write_canonical

# flit.csv `kind` -> canonical event
DEFAULT_KIND_MAP = {
    "DEV_IN": "INJECT",
    "flit_in": "ARRIVE",
    "flit_ejt": "EJECT",
    "rbrg": "RETRY",
    "rbrg_idx": "RETRY",
}


def _node_role(row: Dict[str, str]) -> str:
    die = row.get("die", "").strip()
    ring = row.get("ring", "").strip()
    bridge = row.get("bridge", "").strip()
    parts = [f"d{die}" if die else "d?", f"r{ring}" if ring else "r?"]
    if bridge:
        parts.append(f"b{bridge}")
    return "_".join(parts)


def _tx_id(row: Dict[str, str]) -> str:
    txn = row.get("txnid", "").strip() or "0"
    flit = row.get("flitid", "").strip()
    return f"t{txn}_f{flit}" if flit else f"t{txn}"


def convert(
    rows: Sequence[Dict[str, str]],
    ghz: Optional[float] = None,
    kind_map: Optional[Dict[str, str]] = None,
    window_ns: Optional[tuple] = None,
    scope: str = "all",
    ha_die: int = 0,
    addr_mode: str = "pa",
    ghz_top: float = 2.5,
    ghz_bottom: float = 1.8,
    bottom_dies: Sequence[int] = (0, 7),
) -> List[Dict[str, Any]]:
    """scope="ha" keeps only the request's arrival at a home agent.

    The internal HHA debug log sees the transaction only at the memory boundary, so the
    comparable MoonSim milestone is the DEV_IN that lands on an HA — not the ring hops.
    The same request is also seen entering a top-die HA-facing bridge, so the arrival is
    narrowed to the memory die (ha_die) to keep one event per request.
    """
    kmap = dict(DEFAULT_KIND_MAP)
    if kind_map:
        kmap.update(kind_map)
    unknown = set()
    addr_by_tx: Dict[str, str] = {}
    out: List[Dict[str, Any]] = []
    for row in rows:
        try:
            t_ns = float(row["time_ns"])
        except (KeyError, ValueError) as exc:
            raise ValueError(f"flit trace row missing time_ns: {row!r}") from exc
        if window_ns and not (window_ns[0] <= t_ns < window_ns[1]):
            continue
        kind = row.get("kind", "").strip()
        event = kmap.get(kind)
        if event is None:
            unknown.add(kind)
            continue

        raw_addr = (row.get("addr", "") or "").strip()
        has_addr = raw_addr not in ("", "0", "0x0")
        txn = row.get("txnid", "").strip()
        if has_addr:
            addr_by_tx[txn] = raw_addr
        # The trace only carries addr on the DEV_IN row; later hops of the same
        # transaction inherit it, otherwise address-keyed pairing cannot see them.
        addr = raw_addr if has_addr else addr_by_tx.get(txn, "0")

        try:
            die = int(row.get("die", "0"))
        except ValueError:
            die = 0
        # Top and bottom dies run at different clocks (2.5 vs 1.8 GHz); converting the
        # whole trace with one constant shifts every cross-die comparison.
        clock = ghz if ghz is not None else (
            ghz_bottom if die in bottom_dies else ghz_top)

        # DEV_IN on a bridge bound to an HA id is the request *arriving at memory*,
        # not being injected at the source. Pair that with the HHA-side RXREQ.
        at_ha = kind == "DEV_IN" and (row.get("ha_id", "") or "").strip()
        if scope == "ha":
            if not at_ha:
                continue
            try:
                if int(row.get("die", "-1")) != ha_die:
                    continue
            except ValueError:
                continue
        if at_ha:
            event = "ARRIVE"

        # addr_mode=tgtid puts the destination node id (die<<16 | port) in the addr
        # column, matching how the internal per-flit log identifies a target. Without
        # this the two sides key on different id domains and can never pair.
        if addr_mode == "tgtid":
            try:
                tt = int(row.get("tgtid", "0"))
                addr = f"0x{tt & 0xFFFF:x}"
            except ValueError:
                addr = "0x0"

        out.append(
            {
                "cycle": int(t_ns * clock + 0.5),
                "tx_id": _tx_id(row),
                "event": event,
                "node_role": _node_role(row),
                "channel": (row.get("channel", "") or "NA").strip().upper(),
                "addr": addr,
                "bytes": int(row.get("size_bytes") or 0),
                "eject_fail": 0,
            }
        )
    if unknown:
        raise ValueError(
            f"unknown flit kind(s): {sorted(unknown)}; extend --kind-map"
        )
    out.sort(key=lambda e: e["cycle"])
    return out


def main(argv: Optional[Sequence[str]] = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--trace-dir", type=Path, required=True, help="directory holding flit.csv")
    ap.add_argument("--file", default="flit.csv")
    ap.add_argument("--ghz", type=float, default=None,
                    help="uniform cycles/ns; overrides the per-die clocks")
    ap.add_argument("--ghz-top", type=float, default=2.5, help="top-die clock (default 2.5)")
    ap.add_argument("--ghz-bottom", type=float, default=1.8, help="bottom-die clock (default 1.8)")
    ap.add_argument("--bottom-die", type=int, action="append", default=None,
                    help="die index running at the bottom clock (repeatable; default 0 and 7)")
    ap.add_argument("--window-ns", default=None, help="t0:t1 half-open window in ns")
    ap.add_argument("--only-tgt", default=None,
                    help="ring scope: keep only this destination id (bounds the comparison)")
    ap.add_argument("--addr-mode", choices=("pa", "tgtid"), default="pa",
                    help="what the addr column carries: physical address or target node id")
    ap.add_argument("--scope", choices=("all", "ha", "ring"), default="all",
                    help="'ha' keeps only the request's arrival at a home agent")
    ap.add_argument("--ha-die", type=int, default=0,
                    help="die index that hosts the memory-side HAs (default 0)")
    ap.add_argument("--out", type=Path, required=True)
    args = ap.parse_args(argv)

    if args.scope == "ring":
        # Ring-hop-only canonical: one ARRIVE per cross-station movement, which is the
        # vocabulary the internal per-flit log emits. Bridge ingress/eject are dropped so
        # the two sides record the same events.
        import csv as _csv
        hp = args.trace_dir / "hop.csv"
        if not hp.exists():
            print(f"[ERR] {hp} missing; re-run the case with hop tracing", file=sys.stderr)
            return 2
        rows = list(_csv.DictReader(hp.open("r", encoding="utf-8")))
        # Destination die = die of the last hop of each flit: a request ends on the
        # ring of the die that hosts its target. Keeping it in addr stops two dies
        # that share a local port id from being merged into one target.
        last_die = {}
        for r in rows:
            try:
                fid, d = r.get("flitid", ""), int(r.get("die", "0"))
                t = float(r.get("time_ns", "0"))
            except ValueError:
                continue
            if fid not in last_die or t >= last_die[fid][0]:
                last_die[fid] = (t, d)
        evs = []
        for r in rows:
            try:
                tgt = int(r.get("tgtid", "0")) & 0xFFFF
            except ValueError:
                tgt = 0
            try:
                die = int(r.get("die", "0"))
            except ValueError:
                die = 0
            bottoms = tuple(args.bottom_die) if args.bottom_die else (0, 7)
            clock = args.ghz if args.ghz else (
                args.ghz_bottom if die in bottoms else args.ghz_top)
            dest_die = last_die.get(r.get("flitid", ""), (0.0, die))[1]
            full_tgt = (dest_die << 16) | (tgt & 0xFFFF)
            if args.only_tgt is not None and f"0x{full_tgt:x}" != args.only_tgt.lower():
                continue
            evs.append({
                "cycle": round(float(r["time_ns"]) * clock),
                "tx_id": r.get("flitid", "0"),
                "event": "ARRIVE",
                "node_role": f"d{r.get('die','0')}_r{r.get('ring','0')}_cs{r.get('cs','0')}",
                "channel": (r.get("channel") or "NA").upper(),
                "addr": f"0x{full_tgt:x}",
                "bytes": 0,
                "eject_fail": 0,
            })
        evs.sort(key=lambda e: e["cycle"])
        write_canonical(evs, args.out)
        print(f"[OK] {len(evs)} ring hops -> {args.out}")
        return 0

    path = args.trace_dir / args.file
    with path.open("r", encoding="utf-8") as f:
        rows = list(csv.DictReader(f))
    window = None
    if args.window_ns:
        lo, hi = args.window_ns.split(":")
        window = (float(lo), float(hi))
    events = convert(rows, args.ghz, None, window, args.scope, args.ha_die, args.addr_mode,
                     args.ghz_top, args.ghz_bottom,
                     tuple(args.bottom_die) if args.bottom_die else (0, 7))
    write_canonical(events, args.out)
    print(f"[OK] {len(events)} events from {path} -> {args.out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
