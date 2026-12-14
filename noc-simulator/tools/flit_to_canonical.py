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
from typing import Any, Dict, Iterable, List, Optional, Sequence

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
    rows: Iterable[Dict[str, str]],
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


def convert_ring_hops(
    hp: Path,
    ghz: Optional[float] = None,
    window_ns: Optional[tuple] = None,
    only_tgt: Optional[str] = None,
    ghz_top: float = 2.5,
    ghz_bottom: float = 1.8,
    bottom_dies: Sequence[int] = (0, 7),
) -> List[Dict[str, Any]]:
    """Stream hop.csv into ring ARRIVE events, pre-filtering to window_ns before buffering."""
    bottoms = tuple(bottom_dies) if bottom_dies else (0, 7)
    lo = window_ns[0] if window_ns is not None else None
    hi = window_ns[1] if window_ns is not None else None
    tail_hi = (hi + 2000.0) if hi is not None else None
    only_tgt_low = only_tgt.lower() if only_tgt is not None else None

    kept = []
    last_die: Dict[str, tuple] = {}
    with hp.open("r", encoding="utf-8", newline="") as f:
        hdr_line = f.readline()
        if not hdr_line:
            return []
        hdr = [c.strip() for c in next(csv.reader([hdr_line]))]
        col = {name: i for i, name in enumerate(hdr)}
        i_t = col.get("time_ns", 0)
        i_di = col.get("die", 1)
        i_rg = col.get("ring", 2)
        i_cs = col.get("cs", 3)
        i_ch = col.get("channel", 5)
        i_tx = col.get("txnid", 6)
        i_fi = col.get("flitid", 7)
        i_tg = col.get("tgtid", 9)

        def _process_row(r: Sequence[str], t_ns: Optional[float] = None) -> None:
            if not r or len(r) <= max(i_t, i_di, i_cs):
                return
            if t_ns is None:
                try:
                    t_ns = float(r[i_t])
                except ValueError:
                    return
                if lo is not None and (t_ns < lo or t_ns > tail_hi):
                    return
            try:
                die = int(r[i_di] or "0")
            except ValueError:
                die = 0
            fid = r[i_fi] if i_fi < len(r) else ""
            if hi is None or t_ns < hi:
                try:
                    tgt = int(r[i_tg] or "0") & 0xFFFF if i_tg < len(r) else 0
                except ValueError:
                    tgt = 0
                ring_s = r[i_rg] if i_rg < len(r) else "0"
                cs_s = r[i_cs] if i_cs < len(r) else "0"
                ch_u = (r[i_ch] if i_ch < len(r) and r[i_ch] else "NA").upper()
                tx_s = r[i_tx] if i_tx < len(r) and r[i_tx] else "0"
                kept.append((t_ns, die, ring_s, cs_s, ch_u, tx_s, fid, tgt))
                if fid not in last_die or t_ns >= last_die[fid][0]:
                    last_die[fid] = (t_ns, die)
            elif fid in last_die and t_ns >= last_die[fid][0]:
                last_die[fid] = (t_ns, die)

        if lo is not None and i_t == 0:
            for raw in f:
                raw_s = raw.strip()
                if not raw_s:
                    continue
                t_tok, sep, _ = raw_s.partition(",")
                if not sep:
                    continue
                try:
                    t_ns = float(t_tok)
                except ValueError:
                    continue
                if t_ns < lo or t_ns > tail_hi:
                    continue
                _process_row(raw_s.split(","), t_ns)
        else:
            for r in csv.reader(f):
                _process_row(r)

    evs: List[Dict[str, Any]] = []
    for t_ns, die, ring_s, cs_s, ch_u, tx_s, fid, tgt in kept:
        dest_die = last_die.get(fid, (0.0, die))[1]
        full_tgt = (dest_die << 16) | (tgt & 0xFFFF)
        addr_hex = f"0x{full_tgt:x}"
        if only_tgt_low is not None and addr_hex != only_tgt_low:
            continue
        clock = ghz if ghz is not None else (ghz_bottom if die in bottoms else ghz_top)
        evs.append({
            "cycle": round(t_ns * clock),
            "tx_id": tx_s,
            "event": "ARRIVE",
            "node_role": f"d{die}_r{ring_s}_cs{cs_s}",
            "channel": ch_u,
            "addr": addr_hex,
            "bytes": 0,
            "eject_fail": 0,
        })
    evs.sort(key=lambda e: e["cycle"])
    return evs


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

    window = None
    if args.window_ns:
        lo, hi = args.window_ns.split(":")
        window = (float(lo), float(hi))
    bottoms = tuple(args.bottom_die) if args.bottom_die else (0, 7)

    if args.scope == "ring":
        # Ring-hop-only canonical: one ARRIVE per cross-station movement, which is the
        # vocabulary the internal per-flit log emits. Bridge ingress/eject are dropped so
        # the two sides record the same events.
        hp = args.trace_dir / "hop.csv"
        if not hp.exists():
            print(f"[ERR] {hp} missing; re-run the case with hop tracing", file=sys.stderr)
            return 2
        evs = convert_ring_hops(
            hp, args.ghz, window, args.only_tgt, args.ghz_top, args.ghz_bottom, bottoms
        )
        write_canonical(evs, args.out)
        print(f"[OK] {len(evs)} ring hops -> {args.out}")
        return 0

    path = args.trace_dir / args.file
    with path.open("r", encoding="utf-8", newline="") as f:
        events = convert(csv.DictReader(f), args.ghz, None, window, args.scope, args.ha_die, args.addr_mode,
                         args.ghz_top, args.ghz_bottom, bottoms)
    write_canonical(events, args.out)
    print(f"[OK] {len(events)} events from {path} -> {args.out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
