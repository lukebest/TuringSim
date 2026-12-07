#!/usr/bin/env python3
"""Compress an internal ESL log directory into one small, sanitized JSON snapshot.

Replaces the question-by-question round trips: one run inside, one file out, and every
open question that can be derived from the logs is answered at once.

Extracted sections
------------------
  ha_files      HHA debug file name -> target ids it saw (file numbering vs port)
  addr_to_tgt   physical address -> target id(s)  (address -> HA mapping, measured)
  tgt_channels  target id -> per-channel record counts (REQ/SNP choice, measured)
  paths         full hop list for the flit nearest a requested time
  l2            set / tag / way / hit bits seen for an address
  ddr           DDR command records (time, address, burst, dmc)
  counts        file and record totals

Nothing here is source code: only numbers, ids and times.

Stdlib only (Python 3.8+).
"""

import argparse
import collections
import json
import re
import sys
from pathlib import Path
from typing import Dict, List, Optional, Sequence

SIGNATURES = (
    "recvChiFlit", "sendFlit", "pushFlitToIn", "aiTagDirLookUp", "DDR_INTF",
    "pipeInput", "split req", "TOP RX", "TOP TX", "ManyRing_", "req complete",
)

RECORD = re.compile(r"\[\d+(?:\.\d+)?\s*ns\]\s*\[DEBUG\s*\]")
TIME = re.compile(r"\bTime\s*:\s*(\d+)")
FLIT_ID = re.compile(r"flitID\"?\s*:\s*\"?(\d+)")
TGTID = re.compile(r"tgtid\"?\s*:\s*\"?(0x[0-9a-fA-F]+)")
CHANNEL = re.compile(r"\"channel\"\s*:\s*\"(\w+)\"")
CHANNEL_ALT = re.compile(r"<(REQ|RSP|SNP|DAT),", re.IGNORECASE)
NS_STAMP = re.compile(r"\[(\d+(?:\.\d+)?)\s*ns\]")
SRCID = re.compile(r"srcid\"?\s*:\s*\"?(0x[0-9a-fA-F]+)")
ADDR_COLON = re.compile(r"\baddr\s*:\s*(0x[0-9a-fA-F]+)")
ADDR_EQ = re.compile(r"\baddr\s*=\s*(0x[0-9a-fA-F]+)")
MODULE = re.compile(r"ManyRing_(\d+)_(\d+)_(\d+)_(\d+)([A-Za-z]+)_sub(\d+)CS(\d+)")
SET = re.compile(r"\bset\s*=\s*(0x[0-9a-fA-F]+)")
WAY = re.compile(r"\bway\s*=\s*(0x[0-9a-fA-F]+)")
TAG = re.compile(r"\btag\s*=\s*(0x[0-9a-fA-F]+)")
HIT_TAG = re.compile(r"hit ai TAG\s*=\s*(\d)")
HIT_DIR = re.compile(r"hit ai DIR\s*=\s*(\d)")
DDR = re.compile(r"DDR_INTF.*?\[(?:addr=)?(0x[0-9a-fA-F]+).*?burst=(\d+).*?(?:dmc[ =](\d+))?")


def records(path: Path) -> List[str]:
    return [r for r in RECORD.split(path.read_text(encoding="utf-8", errors="replace"))
            if r.strip()]


def records_ts(path: Path) -> List[tuple]:
    """(ns, text) pairs: the timestamp lives in the separator, which split discards."""
    text = path.read_text(encoding="utf-8", errors="replace")
    out = []
    marks = list(RECORD.finditer(text))
    for i, m in enumerate(marks):
        end = marks[i + 1].start() if i + 1 < len(marks) else len(text)
        body = text[m.end():end]
        if body.strip():
            prefix = text[m.start():m.end()]
            ns = NS_STAMP.search(prefix)
            out.append((float(ns.group(1)) if ns else None, body))
    return out


def main(argv: Optional[Sequence[str]] = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--log", type=Path, action="append", required=True,
                    help="log directory; repeat for several (scanned recursively)")
    ap.add_argument("--out", type=Path, required=True)
    ap.add_argument("--ha-glob", default=None, help="optional name filter for HHA logs")
    ap.add_argument("--flit-glob", default=None, help="optional name filter for flit logs")
    ap.add_argument("--target-tgt", default=None, help="target id whose path to dump, e.g. 0x23f")
    ap.add_argument("--target-time", type=int, default=None,
                    help="cycle at which that target is reached (picks the nearest flit)")
    ap.add_argument("--cap", type=int, default=200, help="max entries per list (default 200)")
    ap.add_argument("--trace-addr", action="append", default=None,
                    help="dump every record mentioning this address (who talks to whom)")
    args = ap.parse_args(argv)

    def classify(path: Path) -> str:
        """Name patterns differ per run, so decide by content instead."""
        try:
            head = path.open("r", encoding="utf-8", errors="replace").read(8192)
        except OSError:
            return ""
        if "ManyRing_" in head and ("sendFlit" in head or "pushFlitToIn" in head):
            return "flit"
        if "recvChiFlit" in head or "task=" in head or "receiveFromDevice" in head:
            return "hha"
        return ""

    ha_files, flit_files = [], []
    roots = args.log if isinstance(args.log, list) else [args.log]
    all_paths = sorted({p for root in roots for p in root.rglob("*")})
    for path in all_paths:
        if not path.is_file():
            continue
        if args.ha_glob and path.match(args.ha_glob):
            ha_files.append(path); continue
        if args.flit_glob and path.match(args.flit_glob):
            flit_files.append(path); continue
        kind = classify(path)
        (ha_files if kind == "hha" else flit_files if kind == "flit" else []).append(path)
    if not ha_files and not flit_files:
        print(f"[ERR] no logs under {args.log}", file=sys.stderr)
        return 2

    out: Dict[str, object] = {
        "trace_addr": [],
        "discovery": {"files": [], "kinds": {"hha": 0, "flit": 0, "other": 0}},
        "record_types": {},
        "ha_files": {},
        "addr_to_tgt": {},
        "tgt_channels": {},
        "src_channels": {},
        "paths": {},
        "l2": [],
        "ddr": [],
        "counts": {"ha_files": len(ha_files), "flit_files": len(flit_files),
                   "ha_records": 0, "flit_records": 0},
    }
    sig_counts: collections.Counter = collections.Counter()
    for path in all_paths:
        if not path.is_file():
            continue
        kind = "hha" if path in ha_files else "flit" if path in flit_files else "other"
        out["discovery"]["kinds"][kind] += 1
        if len(out["discovery"]["files"]) < args.cap:
            out["discovery"]["files"].append(
                {"name": path.name, "bytes": path.stat().st_size, "kind": kind})

    addr_to_tgt: Dict[str, collections.Counter] = collections.defaultdict(collections.Counter)
    tgt_channels: Dict[str, collections.Counter] = collections.defaultdict(collections.Counter)
    src_channels: Dict[str, collections.Counter] = collections.defaultdict(collections.Counter)
    ha_map: Dict[str, collections.Counter] = {}
    hops: Dict[str, List[dict]] = collections.defaultdict(list)
    l2_seen = set()
    ddr_seen = set()

    for path in ha_files:
        ha_records = [t for _, t in records_ts(path)]
        out["counts"]["ha_records"] += len(ha_records)
        for ns, rec in records_ts(path):
            if args.trace_addr and any(a.lower() in rec.lower() for a in args.trace_addr) and len(out["trace_addr"]) < args.cap:
                out["trace_addr"].append({"file": path.name, "kind": "hha",
                                          "t": int(TIME.search(rec).group(1)) if TIME.search(rec) else None,
                                          "ns": ns,
                                          "ch": (CHANNEL.search(rec).group(1) if CHANNEL.search(rec)
                                                 else (CHANNEL_ALT.search(rec).group(1).upper() if CHANNEL_ALT.search(rec) else None)),
                                          "src": (SRCID.search(rec).group(1) if SRCID.search(rec) else None),
                                          "tgt": (TGTID.search(rec).group(1) if TGTID.search(rec) else None)})
            for sig in SIGNATURES:
                if sig in rec:
                    sig_counts[sig] += 1
        seen = collections.Counter()
        for rec in ha_records:
            for tg in set(TGTID.findall(rec)):
                seen[tg] += 1
            tg = TGTID.search(rec)
            ad = ADDR_COLON.search(rec)
            if tg and ad:
                addr_to_tgt[ad.group(1).lower()][tg.group(1).lower()] += 1
            s, w, g = SET.search(rec), WAY.search(rec), TAG.search(rec)
            if s and ad:
                key = (ad.group(1).lower(), s.group(1), w.group(1) if w else "")
                if key not in l2_seen and len(l2_seen) < args.cap:
                    l2_seen.add(key)
                    out["l2"].append({
                        "addr": ad.group(1), "set": s.group(1),
                        "way": w.group(1) if w else None, "tag": g.group(1) if g else None,
                        "hitTag": int(HIT_TAG.search(rec).group(1)) if HIT_TAG.search(rec) else None,
                        "hitDir": int(HIT_DIR.search(rec).group(1)) if HIT_DIR.search(rec) else None,
                    })
            if "DDR_INTF" in rec:
                d = DDR.search(rec)
                t = TIME.search(rec)
                if d and t:
                    key = (t.group(1), d.group(1))
                    if key not in ddr_seen and len(ddr_seen) < args.cap:
                        ddr_seen.add(key)
                        out["ddr"].append({"t": int(t.group(1)), "addr": d.group(1),
                                           "burst": int(d.group(2)),
                                           "dmc": d.group(3)})
        tail = re.findall(r"\d+", path.stem)
        ha_map[tail[-1] if tail else path.stem] = seen

    target = args.target_tgt.lower() if args.target_tgt else None
    for path in flit_files:
        flit_records = [t for _, t in records_ts(path)]
        out["counts"]["flit_records"] += len(flit_records)
        for ns, rec in records_ts(path):
            if args.trace_addr and any(a.lower() in rec.lower() for a in args.trace_addr) and len(out["trace_addr"]) < args.cap:
                out["trace_addr"].append({"file": path.name, "kind": "flit",
                                          "t": int(TIME.search(rec).group(1)) if TIME.search(rec) else None,
                                          "ns": ns,
                                          "ch": (CHANNEL.search(rec).group(1) if CHANNEL.search(rec)
                                                 else (CHANNEL_ALT.search(rec).group(1).upper() if CHANNEL_ALT.search(rec) else None)),
                                          "src": (SRCID.search(rec).group(1) if SRCID.search(rec) else None),
                                          "tgt": (TGTID.search(rec).group(1) if TGTID.search(rec) else None)})
            for sig in SIGNATURES:
                if sig in rec:
                    sig_counts[sig] += 1
        for rec in flit_records:
            tg = TGTID.search(rec)
            ch = CHANNEL.search(rec)
            sr = SRCID.search(rec)
            if ch and tg:
                tgt_channels[tg.group(1).lower()][ch.group(1)] += 1
            if ch and sr:
                src_channels[sr.group(1).lower()][ch.group(1)] += 1
            fid = FLIT_ID.search(rec)
            if target and tg and fid and tg.group(1).lower() == target and "sendFlit to direction" in rec:
                t = TIME.search(rec)
                mod = MODULE.search(rec)
                if t and mod:
                    hops[fid.group(1)].append({
                        "t": int(t.group(1)), "die": int(mod.group(3)),
                        "ring": int(mod.group(4)), "cs": int(mod.group(7)),
                        "dir": int(re.search(r"direction:?\s*(\d+)", rec).group(1))
                        if re.search(r"direction:?\s*(\d+)", rec) else None,
                    })

    out["record_types"] = dict(sig_counts.most_common())
    out["ha_files"] = {k: dict(v.most_common(20)) for k, v in
                       sorted(ha_map.items())[: args.cap]}
    out["addr_to_tgt"] = {k: dict(v) for k, v in
                          sorted(addr_to_tgt.items())[: args.cap]}
    out["tgt_channels"] = {k: dict(v) for k, v in
                           sorted(tgt_channels.items())[: args.cap]}
    out["src_channels"] = {k: dict(v) for k, v in
                           sorted(src_channels.items())[: args.cap]}

    if target and hops:
        def nearest(item):
            fid, hs = item
            if args.target_time is None:
                return min(h["t"] for h in hs)
            return min(abs(h["t"] - args.target_time) for h in hs)

        fid, hs = min(hops.items(), key=nearest)
        hs.sort(key=lambda h: h["t"])
        out["paths"] = {"tgtid": target, "flitID": int(fid),
                        "nearest": min((h["t"] for h in hs),
                                       key=lambda t: abs(t - args.target_time))
                        if args.target_time is not None else None,
                        "hops": hs}

    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(json.dumps(out, ensure_ascii=False, indent=1, sort_keys=True) + "\n",
                        encoding="utf-8")
    print(f"[OK] ha_files={len(ha_files)} flit_files={len(flit_files)} -> {args.out}")
    print(f"[OK] addr_to_tgt={len(out['addr_to_tgt'])} targets={len(out['tgt_channels'])} "
          f"path_hops={len(out['paths'].get('hops', [])) if out['paths'] else 0}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
