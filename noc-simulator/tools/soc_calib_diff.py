#!/usr/bin/env python3
"""Seven-stage SoC baseline extractor & MoonSim-vs-ESL differential diagnoser.

Mode A (--moon-only):
  Summarizes a MoonSim run directory (statistics_*, trace/calib_events.csv,
  trace/flit.csv, trace/hop.csv) into compact sanitized MOON_BASELINE.json/.md.

Mode B (--moon + --esl-logs):
  Parses MoonSim outputs plus internal ESL module logs (RingLog, CoalesceLog,
  3DioLog, HALog, L2Log, HBMCLog, SllcLog) and produces DIFF_<case>.json (<256 KiB)
  and REPORT_<case>.md (<128 KiB), passing sanitize_check before exit.

Stdlib only (Python 3.8+).
"""

import argparse
import collections
import csv
import heapq
import json
import math
import re
import statistics
import sys
from pathlib import Path
from typing import Any, Dict, List, Optional, Sequence, Tuple

from sanitize_check import PATH_PATTERNS, audit_file

MAX_JSON_BYTES = 256 * 1024
MAX_MD_BYTES = 128 * 1024

RE_RECORD = re.compile(r"\[\s*(\d+(?:\.\d+)?)\s*ns\]")
RE_TIME = re.compile(r"\bTime\s*:\s*(\d+)")
RE_TASK = re.compile(r"\btask\s*=\s*(\d+)")
RE_TXNID = re.compile(r"\btxnid\s*[:=]\s*(0x[0-9a-fA-F]+|\d+)")
RE_ADDR = re.compile(r"\baddr\s*[:=]\s*(0x[0-9a-fA-F]+)")
RE_TGT = re.compile(r"\btgtid\s*[:=]\s*\"?(0x[0-9a-fA-F]+)")
RE_CH_BRACKET = re.compile(r"<(REQ|RSP|SNP|DAT),", re.IGNORECASE)
RE_CH_JSON = re.compile(r"\"channel\"\s*:\s*\"(\w+)\"")
RE_SET_TAG = re.compile(r"\bset\s*=\s*(0x[0-9a-fA-F]+).*?\bhit ai TAG\s*=\s*(\d)")
RE_L2_HIT_ALT = re.compile(r"\b(?:tag|l2)\s*hit\b", re.IGNORECASE)
RE_L2_MISS_ALT = re.compile(r"\b(?:tag|l2)\s*miss\b", re.IGNORECASE)
RE_DRAM_CMD = re.compile(r"\b(ACT|PRE|RD|WR|READ|WRITE|REF)\b")
RE_CBUSY = re.compile(r"\bcbusy(?:_level)?\s*[:=]\s*(\d+)", re.IGNORECASE)
RE_TAIL_KV = re.compile(
    r"\b([A-Za-z][A-Za-z0-9_ ]{1,40}?)\s*[:=]\s*(\d+(?:\.\d+)?)\b"
)
RE_HEX_TOK = re.compile(r"\b0x[0-9a-fA-F]+\b")
RE_NUM_TOK = re.compile(r"\b\d+(?:\.\d+)?\b")
RE_KW_PARENS = re.compile(r"\b(?:if|for|while)\s*\(", re.IGNORECASE)
RE_CPP_INC = re.compile(r"#include\b", re.IGNORECASE)
_SKIP_SUM_COLS = {
    "cycle", "cycles", "time", "time_ns", "ns", "ps", "current time", "current_time",
    "id", "die", "ring", "port", "subport", "channel", "subchannel", "csid", "ha_id",
    "bank", "rank", "bg", "qos", "mid", "ch_num", "log_start_time", "log_end_time",
}


def _scrub_schema_line(line: str) -> str:
    """Scrub raw ESL log lines/headers into safe structural templates (< 140 chars)."""
    s = str(line).strip()
    for _, pat in PATH_PATTERNS:
        s = pat.sub("<PATH>", s)
    s = RE_CPP_INC.sub("<INC>", s)
    s = RE_KW_PARENS.sub("<KW> ", s)
    s = RE_HEX_TOK.sub("<HEX>", s)
    s = RE_NUM_TOK.sub("<N>", s)
    s = s.replace("::", " ").replace("->", " ")
    s = re.sub(r"[;{}]+", " ", s)
    return re.sub(r"\s+", " ", s).strip()[:140]


def pct(vals: Sequence[float], p: float) -> float:
    if not vals:
        return 0.0
    s = sorted(vals)
    idx = min(len(s) - 1, max(0, int(round((len(s) - 1) * p))))
    return float(s[idx])


def dist_stats(vals: Sequence[float]) -> Dict[str, Any]:
    if not vals:
        return {"count": 0, "mean": 0.0, "min": 0.0, "p50": 0.0, "p95": 0.0, "p99": 0.0, "max": 0.0}
    return {
        "count": len(vals),
        "mean": round(statistics.fmean(vals), 3),
        "min": round(min(vals), 3),
        "p50": round(pct(vals, 0.50), 3),
        "p95": round(pct(vals, 0.95), 3),
        "p99": round(pct(vals, 0.99), 3),
        "max": round(max(vals), 3),
    }


def load_moon_stats(results_dir: Path) -> Dict[str, float]:
    out: Dict[str, float] = {}
    for p in sorted(results_dir.glob("statistics_*")):
        if not p.is_file():
            continue
        for line in p.read_text(encoding="utf-8", errors="replace").splitlines():
            parts = line.strip().split(None, 1)
            if len(parts) != 2:
                continue
            try:
                out[parts[0]] = float(parts[1])
            except ValueError:
                pass
        break
    return out


def _trace_root(results_dir: Path) -> Path:
    if (results_dir / "trace").is_dir():
        return results_dir / "trace"
    return results_dir


def _min_pair_update(d: Dict[str, List[Optional[float]]], key: str, t: float, is_pref: bool) -> None:
    cur = d.get(key)
    if cur is None:
        d[key] = [t if is_pref else None, t]
        return
    if is_pref and (cur[0] is None or t < cur[0]):
        cur[0] = t
    if cur[1] is None or t < cur[1]:
        cur[1] = t


def _max_pair_update(d: Dict[str, List[Optional[float]]], key: str, t: float, is_pref: bool) -> None:
    cur = d.get(key)
    if cur is None:
        d[key] = [t if is_pref else None, t]
        return
    if is_pref and (cur[0] is None or t > cur[0]):
        cur[0] = t
    if cur[1] is None or t > cur[1]:
        cur[1] = t


def _pick_pair(d: Dict[str, List[Optional[float]]], key: Optional[str]) -> Optional[float]:
    if not key:
        return None
    cur = d.get(key)
    if not cur:
        return None
    return cur[0] if cur[0] is not None else cur[1]


def summarize_moon(results_dir: Path, top_n_divs: int = 30) -> dict:
    stats = load_moon_stats(results_dir)
    tdir = _trace_root(results_dir)

    calib_path = tdir / "calib_events.csv"
    flit_path = tdir / "flit.csv"
    hop_path = tdir / "hop.csv"

    stim_inj: Dict[str, Tuple[float, str]] = {}
    stim_done: Dict[str, float] = {}
    coc_rx_min: Dict[str, float] = {}
    coc_tx_up_max: Dict[str, float] = {}
    coc_tx_io: Dict[str, List[Optional[float]]] = {}
    coc_rx_io: Dict[str, List[Optional[float]]] = {}
    dio_rx: Dict[str, List[Optional[float]]] = {}
    dio_tx: Dict[str, List[Optional[float]]] = {}
    dio_rx_ret: Dict[str, List[Optional[float]]] = {}
    dio_tx_ret: Dict[str, List[Optional[float]]] = {}
    ha_rx: Dict[str, List[Optional[float]]] = {}
    ha_tx: Dict[str, List[Optional[float]]] = {}
    ha_tx_loc: Dict[str, Tuple[int, int]] = {}
    sllc_rx_dat: Dict[str, float] = {}
    sllc_tx_dat: Dict[str, float] = {}
    up_to_down: Dict[str, str] = {}
    stage_counts: collections.Counter = collections.Counter()
    l2_tags = collections.Counter()

    if calib_path.is_file():
        with calib_path.open("r", encoding="utf-8", newline="") as f:
            rdr = csv.reader(f)
            hdr = next(rdr, None)
            if hdr:
                idx = {c.strip(): i for i, c in enumerate(hdr)}
                i_t = idx["time_ns"]
                i_st = idx["stage"]
                i_die = idx.get("die")
                i_mod = idx.get("mod_id")
                i_tx = idx["tx_id"]
                i_dn = idx["down_id"]
                i_ch = idx["ch"]
                i_ad = idx["addr"]
                i_aux = idx["aux"]
                for r in rdr:
                    if not r:
                        continue
                    st = r[i_st]
                    stage_counts[st] += 1
                    tx = r[i_tx]
                    dn = r[i_dn]
                    t = float(r[i_t])
                    ch = r[i_ch]
                    if st == "STIM_INJ":
                        if tx != "0" and tx not in stim_inj:
                            stim_inj[tx] = (t, r[i_ad].lower())
                    elif st == "STIM_DONE":
                        if tx != "0":
                            stim_done[tx] = t
                    elif st == "COC_RX":
                        if tx != "0" and (tx not in coc_rx_min or t < coc_rx_min[tx]):
                            coc_rx_min[tx] = t
                    elif st == "COC_TX_UP":
                        if tx != "0" and (tx not in coc_tx_up_max or t > coc_tx_up_max[tx]):
                            coc_tx_up_max[tx] = t
                    elif st == "COC_MERGE":
                        if tx != "0" and dn != "0":
                            up_to_down[tx] = dn
                    elif st == "COC_TX_IO":
                        if dn != "0":
                            _min_pair_update(coc_tx_io, dn, t, ch in ("req", "snp"))
                    elif st == "COC_RX_IO":
                        if dn != "0":
                            _max_pair_update(coc_rx_io, dn, t, ch in ("dat", "rsp"))
                    elif st == "DIO3D_RX":
                        if tx != "0":
                            _min_pair_update(dio_rx, tx, t, ch in ("req", "snp"))
                            if ch in ("dat", "rsp"):
                                _max_pair_update(dio_rx_ret, tx, t, ch == "dat")
                    elif st == "DIO3D_TX":
                        if tx != "0":
                            _min_pair_update(dio_tx, tx, t, ch in ("req", "snp"))
                            if ch in ("dat", "rsp"):
                                _max_pair_update(dio_tx_ret, tx, t, ch == "dat")
                    elif st == "HA_RX":
                        if tx != "0":
                            _min_pair_update(ha_rx, tx, t, ch in ("req", "snp"))
                    elif st == "HA_TX":
                        if tx != "0":
                            _max_pair_update(ha_tx, tx, t, ch in ("dat", "rsp"))
                            if ch == "dat" and i_die is not None and i_mod is not None:
                                ha_tx_loc[tx] = (int(r[i_die]), int(r[i_mod]))
                    elif st == "SLLC_RX":
                        if tx != "0" and ch == "dat" and (tx not in sllc_rx_dat or t < sllc_rx_dat[tx]):
                            sllc_rx_dat[tx] = t
                    elif st == "SLLC_TX":
                        if tx != "0" and ch == "dat" and (tx not in sllc_tx_dat or t > sllc_tx_dat[tx]):
                            sllc_tx_dat[tx] = t
                    elif st == "HA_TAG":
                        l2_tags["hit" if int(r[i_aux]) == 1 else "miss"] += 1

    # Stage breakdown per upstream tx_id (bridged via up_to_down -> down_id when COC is on).
    tx_stage_durs: Dict[str, List[float]] = collections.defaultdict(list)
    bucket_data: Dict[int, Dict[str, List[float]]] = collections.defaultdict(lambda: collections.defaultdict(list))
    by_ha_s6a: Dict[Tuple[int, int], List[float]] = collections.defaultdict(list)
    slow_heap: List[Tuple[float, float, int, dict]] = []
    heap_seq = 0
    for tx, (t0, addr) in stim_inj.items():
        t7 = stim_done.get(tx)
        if t7 is None:
            continue
        e2e = round(t7 - t0, 3)

        dn_key = up_to_down.get(tx)
        net_key = dn_key if dn_key else tx

        t_coc_rx = coc_rx_min.get(tx)
        t_coc_tx = _pick_pair(coc_tx_io, dn_key)
        t_dio_rx_f = _pick_pair(dio_rx, net_key)
        t_dio_tx_f = _pick_pair(dio_tx, net_key)
        t_ha_rx = _pick_pair(ha_rx, net_key)
        t_ha_tx = _pick_pair(ha_tx, net_key)
        t_sllc_rx = sllc_rx_dat.get(net_key)
        t_sllc_tx = sllc_tx_dat.get(net_key)
        t_dio_rx_b = _pick_pair(dio_rx_ret, net_key)
        t_dio_tx_b = _pick_pair(dio_tx_ret, net_key)
        t_coc_rx_b = _pick_pair(coc_rx_io, dn_key)
        t_coc_up = coc_tx_up_max.get(tx)
        t_ret_coc = t_coc_up if t_coc_up is not None else t_coc_rx_b

        s5_val = round(t_ha_tx - t_ha_rx, 3) if (t_ha_rx is not None and t_ha_tx is not None) else None
        s6a_val = round(t_dio_rx_b - t_ha_tx, 3) if (t_ha_tx is not None and t_dio_rx_b is not None) else None
        is_rem_ret = t_sllc_rx is not None
        segs: Dict[str, Optional[float]] = {
            "e2e_ns": e2e,
            "s1_top_fwd_ns": round(t_coc_rx - t0, 3) if t_coc_rx is not None else None,
            "s2_coc_fwd_ns": round(t_coc_tx - t_coc_rx, 3) if (t_coc_rx is not None and t_coc_tx is not None) else None,
            "s3_3dio_fwd_ns": round(t_dio_tx_f - t_dio_rx_f, 3) if (t_dio_rx_f is not None and t_dio_tx_f is not None) else None,
            "s4_bot_fwd_ns": round(t_ha_rx - t_dio_tx_f, 3) if (t_dio_tx_f is not None and t_ha_rx is not None) else None,
            "s5_ha_mem_ns": s5_val,
            "s6_bot_3dio_coc_ret_ns": round(t_ret_coc - t_ha_tx, 3) if (t_ha_tx is not None and t_ret_coc is not None) else None,
            "s6a_bot_ret_ns": s6a_val,
            "s6a_local_ns": s6a_val if (s6a_val is not None and not is_rem_ret) else None,
            "s6a_remote_ns": s6a_val if (s6a_val is not None and is_rem_ret) else None,
            "s6a_rem_ha_to_sllc_ns": round(t_sllc_rx - t_ha_tx, 3) if (t_ha_tx is not None and t_sllc_rx is not None) else None,
            "s6a_rem_sllc_transit_ns": round(t_sllc_tx - t_sllc_rx, 3) if (t_sllc_rx is not None and t_sllc_tx is not None) else None,
            "s6a_rem_sllc_to_3dio_ns": round(t_dio_rx_b - t_sllc_tx, 3) if (t_sllc_tx is not None and t_dio_rx_b is not None) else None,
            "s6b_3dio_ret_ns": round(t_dio_tx_b - t_dio_rx_b, 3) if (t_dio_rx_b is not None and t_dio_tx_b is not None) else None,
            "s6c_coc_ret_ns": round(t_ret_coc - t_dio_tx_b, 3) if (t_dio_tx_b is not None and t_ret_coc is not None) else None,
            "s7_top_ret_ns": round(t7 - t_coc_up, 3) if t_coc_up is not None else None,
        }
        for k, v in segs.items():
            if v is not None and v >= 0.0:
                tx_stage_durs[k].append(v)
        b_id = int(t0 // 2000.0) * 2000
        if e2e >= 0.0:
            bucket_data[b_id]["e2e"].append(e2e)
        if s5_val is not None and s5_val >= 0.0:
            bucket_data[b_id]["s5"].append(s5_val)
        if s6a_val is not None and s6a_val >= 0.0:
            bucket_data[b_id]["s6a"].append(s6a_val)
            loc = ha_tx_loc.get(net_key)
            if loc is not None:
                by_ha_s6a[loc].append(s6a_val)
        if top_n_divs > 0:
            row_d = {"tx": tx, "addr": addr, "t0": round(t0, 2), "t7": round(t7, 2), **segs}
            item = (e2e, -t0, heap_seq, row_d)
            heap_seq += 1
            if len(slow_heap) < top_n_divs:
                heapq.heappush(slow_heap, item)
            elif item > slow_heap[0]:
                heapq.heapreplace(slow_heap, item)

    stages_summary = {k: dist_stats(v) for k, v in sorted(tx_stage_durs.items())}
    time_buckets = [
        {
            "bucket_ns": b_id,
            "count": len(d["e2e"]),
            "e2e_mean": round(statistics.fmean(d["e2e"]), 2) if d["e2e"] else 0.0,
            "s5_mean": round(statistics.fmean(d["s5"]), 2) if d["s5"] else 0.0,
            "s6a_mean": round(statistics.fmean(d["s6a"]), 2) if d["s6a"] else 0.0,
            "s6a_p95": round(pct(d["s6a"], 0.95), 2) if d["s6a"] else 0.0,
        }
        for b_id, d in sorted(bucket_data.items())[:24]
    ]
    top_slow_has = [
        {
            "die": die_id,
            "ha_id": ha_id,
            "count": len(vals),
            "s6a_mean": round(statistics.fmean(vals), 2),
            "s6a_max": round(max(vals), 2),
        }
        for (die_id, ha_id), vals in sorted(
            by_ha_s6a.items(), key=lambda kv: (max(kv[1]), statistics.fmean(kv[1])), reverse=True
        )[:10]
    ]

    # Optional detail=1 summary CSVs (sllc_*.csv, linkload_*.csv)
    detail_hotspots: Dict[str, Any] = {}
    sllc_dat_rows: List[Tuple[int, float, float, int, str, int]] = []
    for sp in sorted(results_dir.glob("sllc_*.csv")):
        try:
            with sp.open("r", encoding="utf-8", errors="replace", newline="") as sf:
                for row in csv.DictReader(sf):
                    if row.get("channel") == "dat":
                        sllc_dat_rows.append((
                            int(float(row.get("maxTransitCycles", 0) or 0)),
                            round(float(row.get("avgTransitCycles", 0) or 0), 2),
                            round(float(row.get("pldUtil", 0) or 0), 4),
                            int(float(row.get("flitsOut", 0) or 0)),
                            _scrub_schema_line(row.get("link", "")),
                            int(float(row.get("port", 0) or 0)),
                        ))
        except Exception:
            pass
    if sllc_dat_rows:
        sllc_dat_rows.sort(reverse=True)
        detail_hotspots["top_sllc_dat"] = [
            {
                "link": lnk,
                "port": pt,
                "flitsOut": fl,
                "pldUtil": util,
                "avgTransitCycles": avg,
                "maxTransitCycles": mx,
            }
            for mx, avg, util, fl, lnk, pt in sllc_dat_rows[:8]
        ]

    bot_ring_max: Dict[Tuple[int, int, int, int], Tuple[float, int]] = {}
    for lp in sorted(results_dir.glob("linkload_*.csv")):
        try:
            with lp.open("r", encoding="utf-8", errors="replace", newline="") as lf:
                for row in csv.DictReader(lf):
                    if row.get("channel") != "dat":
                        continue
                    d_id = int(row.get("die", -1))
                    if d_id not in (0, 7):
                        continue
                    key = (d_id, int(row["ring"]), int(row["sub"]), int(row["dir"]))
                    vl = round(float(row.get("validLoad", 0) or 0), 4)
                    if key not in bot_ring_max or vl > bot_ring_max[key][0]:
                        bot_ring_max[key] = (vl, int(row.get("cs", 0)))
        except Exception:
            pass
    if bot_ring_max:
        detail_hotspots["top_bot_rings"] = [
            {"die": d_id, "ring": rg, "sub": sb, "dir": dr, "cs": cs, "validLoad": vl}
            for (d_id, rg, sb, dr), (vl, cs) in sorted(bot_ring_max.items(), key=lambda kv: -kv[1][0])[:10]
        ]

    # Routing consistency table from flit.csv (streaming)
    routing_by_addr: Dict[str, collections.Counter] = collections.defaultdict(collections.Counter)
    if flit_path.is_file():
        with flit_path.open("r", encoding="utf-8", newline="") as f:
            rdr = csv.reader(f)
            hdr = next(rdr, None)
            if hdr:
                idx = {c.strip(): i for i, c in enumerate(hdr)}
                i_k = idx.get("kind")
                i_ad = idx.get("addr")
                i_ch = idx.get("channel")
                i_ha = idx.get("ha_id")
                i_pa = idx.get("partition_id")
                i_di = idx.get("die")
                if None not in (i_k, i_ad, i_ch, i_ha, i_pa, i_di):
                    for r in rdr:
                        if not r or r[i_k] != "DEV_IN":
                            continue
                        addr = r[i_ad].lower()
                        if not addr or addr == "0x0":
                            continue
                        ch = r[i_ch].upper()
                        ha_id = r[i_ha]
                        if ch in ("REQ", "SNP") and ha_id:
                            routing_by_addr[addr][(int(r[i_di]), ch, ha_id, r[i_pa])] += 1

    routing_summary = {}
    for addr, cnt in sorted(routing_by_addr.items()):
        routing_summary[addr] = [
            {"die": d, "ch": ch, "ha_id": h, "part_id": p, "count": n}
            for (d, ch, h, p), n in cnt.most_common(4)
        ]

    hop_count = 0
    hop_by_tier = collections.Counter()
    if hop_path.is_file():
        with hop_path.open("r", encoding="utf-8", newline="") as f:
            rdr = csv.reader(f)
            hdr = next(rdr, None)
            if hdr:
                idx = {c.strip(): i for i, c in enumerate(hdr)}
                i_di = idx.get("die")
                i_ch = idx.get("channel")
                for r in rdr:
                    if not r:
                        continue
                    hop_count += 1
                    die = int(r[i_di] or "0") if i_di is not None and i_di < len(r) else 0
                    ch = r[i_ch].lower() if i_ch is not None and i_ch < len(r) else ""
                    tier = "bot" if die in (0, 7) else "top"
                    hop_by_tier[f"{tier}/{ch}"] += 1

    # Highlight slowest / earliest sample transactions for visibility
    sample_slow = [x[3] for x in sorted(slow_heap, key=lambda it: (-it[0], -it[1]))]

    def _sum_die_stats(dies: Sequence[int], suffix: str) -> int:
        return sum(int(stats.get(f"die{d}_{suffix}", 0.0)) for d in dies)

    def _avg_die_stats(dies: Sequence[int], suffix: str) -> float:
        vals = [stats[f"die{d}_{suffix}"] for d in dies if f"die{d}_{suffix}" in stats]
        return round(statistics.fmean(vals), 4) if vals else 0.0

    top_dies = [1, 2, 3, 4, 5, 6, 8, 9, 10, 11, 12, 13]
    bot_dies = [0, 7]

    counters = {
        "simulatedNs": stats.get("simulatedNs", 0.0),
        "drained": int(stats.get("drained", 0.0)),
        "inFlightAtEnd": int(stats.get("inFlightAtEnd", 0.0)),
        "leakedFlits": int(stats.get("leakedFlits", 0.0)),
        "stimInjected": int(stats.get("stimInjected", 0.0)),
        "stimResponses": int(stats.get("stimResponses", 0.0)),
        "cocReadsIn": int(stats.get("cocReadsIn", 0.0)),
        "cocReadsOut": int(stats.get("cocReadsOut", 0.0)),
        "cocWritesIn": int(stats.get("cocWritesIn", 0.0)),
        "cocWritesOut": int(stats.get("cocWritesOut", 0.0)),
        "cocReadBytesIn": int(stats.get("cocReadBytesIn", 0.0)),
        "cocWriteBytesIn": int(stats.get("cocWriteBytesIn", 0.0)),
        "cocAvgReadResidencyNs": round(stats.get("cocAvgReadResidencyNs", 0.0), 3),
        "cocAvgWriteResidencyNs": round(stats.get("cocAvgWriteResidencyNs", 0.0), 3),
        "cocCoalesceSucc": int(stats.get("cocCoalesceSucc", 0.0)),
        "cocCoalesceFail": int(stats.get("cocCoalesceFail", 0.0)),
        "cocSchdBufFull": int(stats.get("cocSchdBufFull", 0.0)),
        "cocLockTableFull": int(stats.get("cocLockTableFull", 0.0)),
        "cocTxReqBufFull": int(stats.get("cocTxReqBufFull", 0.0)),
        "cocIoStallCycles": int(stats.get("cocIoStallCycles", 0.0)),
        "cocRateLimitStallCycles": int(stats.get("cocRateLimitStallCycles", 0.0)),
        "cocBypassLockFull": int(stats.get("cocBypassLockFull", 0.0)),
        "cocBypassSchdFull": int(stats.get("cocBypassSchdFull", 0.0)),
        "cocReschedules": int(stats.get("cocReschedules", 0.0)),
        "haReadsIn": int(stats.get("haReadsIn", 0.0)),
        "haWritesIn": int(stats.get("haWritesIn", 0.0)),
        "haTagHit": int(stats.get("haTagHit", 0.0)),
        "haTagMiss": int(stats.get("haTagMiss", 0.0)),
        "haEvictions": int(stats.get("haEvictions", 0.0)),
        "haDirtyWritebacks": int(stats.get("haDirtyWritebacks", 0.0)),
        "haL2bRdBytes": int(stats.get("haL2bRdBytes", 0.0)),
        "haL2bWrBytes": int(stats.get("haL2bWrBytes", 0.0)),
        "haDmcRdBytes": int(stats.get("haDmcRdBytes", 0.0)),
        "haDmcWrBytes": int(stats.get("haDmcWrBytes", 0.0)),
        "haHbmRdReqs": int(stats.get("haHbmRdReqs", 0.0)),
        "haHbmWrReqs": int(stats.get("haHbmWrReqs", 0.0)),
        "haHbmRdBytes": int(stats.get("haHbmRdBytes", 0.0)),
        "haHbmWrBytes": int(stats.get("haHbmWrBytes", 0.0)),
        "haHbmRowHit": int(stats.get("haHbmRowHit", 0.0)),
        "haHbmRowMiss": int(stats.get("haHbmRowMiss", 0.0)),
        "haHbmRowConflict": int(stats.get("haHbmRowConflict", 0.0)),
        "haHbmAct": int(stats.get("haHbmAct", 0.0)),
        "haHbmPre": int(stats.get("haHbmPre", 0.0)),
        "haHbmRd": int(stats.get("haHbmRd", 0.0)),
        "haHbmWr": int(stats.get("haHbmWr", 0.0)),
        "haHbmRef": int(stats.get("haHbmRef", 0.0)),
        "haHbmWrDrains": int(stats.get("haHbmWrDrains", 0.0)),
        "haHbmAvgReadLatencyNs": round(stats.get("haHbmAvgReadLatencyNs", 0.0), 3),
        "haHbmAvgWriteLatencyNs": round(stats.get("haHbmAvgWriteLatencyNs", 0.0), 3),
        "haHbmDataCycles": int(stats.get("haHbmDataCycles", 0.0)),
        "haHbmActiveCycles": int(stats.get("haHbmActiveCycles", 0.0)),
        "haHbmEfficiency": round(stats.get("haHbmEfficiency", 0.0), 4),
        "haHbmRdQueuePeak": int(stats.get("haHbmRdQueuePeak", 0.0)),
        "haHbmWrQueuePeak": int(stats.get("haHbmWrQueuePeak", 0.0)),
        "haHbmAxiStallCycles": int(stats.get("haHbmAxiStallCycles", 0.0)),
        "haHbmWrForward": int(stats.get("haHbmWrForward", 0.0)),
        "haHbmTdmWakeups": int(stats.get("haHbmTdmWakeups", 0.0)),
        "haHbmTdmWakeStallCycles": int(stats.get("haHbmTdmWakeStallCycles", 0.0)),
        "haHbmReadLatencyCount": int(stats.get("haHbmReadLatencyCount", 0.0)),
        "haHbmMaxReadLatencyNs": round(stats.get("haHbmMaxReadLatencyNs", 0.0), 3),
        "haRxFull": int(stats.get("haRxFull", 0.0)),
        "haPqFull": int(stats.get("haPqFull", 0.0)),
        "haLockFull": int(stats.get("haLockFull", 0.0)),
        "haMergeFull": int(stats.get("haMergeFull", 0.0)),
        "haLockConflicts": int(stats.get("haLockConflicts", 0.0)),
        "haPqPeak": int(stats.get("haPqPeak", 0.0)),
        "haLockPeak": int(stats.get("haLockPeak", 0.0)),
        "haMergePeak": int(stats.get("haMergePeak", 0.0)),
        "haTxDatLimitStallCycles": int(stats.get("haTxDatLimitStallCycles", 0.0)),
        "haTxDatFull": int(stats.get("haTxDatFull", 0.0)),
        "haDatBufFull": int(stats.get("haDatBufFull", 0.0)),        "haAvgReadLatencyNs": round(stats.get("haAvgReadLatencyNs", 0.0), 3),
        "haAvgWriteLatencyNs": round(stats.get("haAvgWriteLatencyNs", 0.0), 3),
        "dio3dTransactions": int(stats.get("dio3dTransactions", 0.0)),
        "dio3dFlitsIn_REQ": int(stats.get("dio3dFlitsIn_REQ", 0.0)),
        "dio3dFlitsIn_SNP": int(stats.get("dio3dFlitsIn_SNP", 0.0)),
        "dio3dFlitsIn_DAT": int(stats.get("dio3dFlitsIn_DAT", 0.0)),
        "dio3dCbusyMarks": int(stats.get("dio3dCbusyMarks", 0.0)),
        "dio3dTxBlockedCycles": int(stats.get("dio3dTxBlockedCycles", 0.0)),
        "averageDio3dTransitCycles_DAT": round(stats.get("averageDio3dTransitCycles_DAT", 0.0), 3),
        "maxDio3dTransitCycles_DAT": int(stats.get("maxDio3dTransitCycles_DAT", 0.0)),
        "sllcTransactions": int(stats.get("sllcTransactions", 0.0)),
        "sllcFlitsIn_REQ": int(stats.get("sllcFlitsIn_REQ", 0.0)),
        "sllcFlitsIn_SNP": int(stats.get("sllcFlitsIn_SNP", 0.0)),
        "sllcFlitsIn_RSP": int(stats.get("sllcFlitsIn_RSP", 0.0)),
        "sllcFlitsIn_DAT": int(stats.get("sllcFlitsIn_DAT", 0.0)),
        "sllcPldUtil": round(stats.get("sllcPldUtil", 0.0), 4),
        "sllcTxBlockedCycles": int(stats.get("sllcTxBlockedCycles", 0.0)),
        "averageSllcTransitCycles_REQ": round(stats.get("averageSllcTransitCycles_REQ", 0.0), 3),
        "averageSllcTransitCycles_RSP": round(stats.get("averageSllcTransitCycles_RSP", 0.0), 3),
        "averageSllcTransitCycles_DAT": round(stats.get("averageSllcTransitCycles_DAT", 0.0), 3),
        "maxSllcTransitCycles_DAT": int(stats.get("maxSllcTransitCycles_DAT", 0.0)),
        "ringHops": hop_count,
        "topFlitInjections": _sum_die_stats(top_dies, "FlitInjections"),
        "topFlitEjections": _sum_die_stats(top_dies, "FlitEjections"),
        "topEjectFailures": _sum_die_stats(top_dies, "EjectFailures"),
        "topFlowCtrlBlocks": _sum_die_stats(top_dies, "FlowCtrlBlocks"),
        "topL1SwapEntries": _sum_die_stats(top_dies, "L1SwapEntries"),
        "topL2SwapEntries": _sum_die_stats(top_dies, "L2SwapEntries"),
        "topItagIssued": _sum_die_stats(top_dies, "ItagIssued"),
        "topEtagHits": _sum_die_stats(top_dies, "EtagHits"),
        "topHighwayValidUtilAvg": _avg_die_stats(top_dies, "HighwayValidUtilization"),
        "die0_EjectFailures": int(stats.get("die0_EjectFailures", 0.0)),
        "die7_EjectFailures": int(stats.get("die7_EjectFailures", 0.0)),
        "botEjectFailures": _sum_die_stats(bot_dies, "EjectFailures"),
        "botDetourFlits": _sum_die_stats(bot_dies, "DetourFlits"),
        "botL1SwapEntries": _sum_die_stats(bot_dies, "L1SwapEntries"),
        "botL2SwapEntries": _sum_die_stats(bot_dies, "L2SwapEntries"),
        "botItagIssued": _sum_die_stats(bot_dies, "ItagIssued"),
        "botFlowCtrlBlocks": _sum_die_stats(bot_dies, "FlowCtrlBlocks"),
        "botHighwayValidUtilAvg": _avg_die_stats(bot_dies, "HighwayValidUtilization"),
    }

    bot_ring_ej_rows: List[Dict[str, Any]] = []
    for d_id in bot_dies:
        pref = f"die{d_id}_r"
        for k, v in stats.items():
            if not (k.startswith(pref) and k.endswith("EjectFailures")):
                continue
            r_str = k[len(pref) : -len("EjectFailures")]
            if not r_str.isdigit() or int(v) <= 0:
                continue
            r_id = int(r_str)
            bot_ring_ej_rows.append({
                "die": d_id,
                "ring": r_id,
                "eject_fail": int(v),
                "l1_swap": int(stats.get(f"{pref}{r_id}L1SwapEntries", 0.0)),
                "l1_cyc": int(stats.get(f"{pref}{r_id}L1SwapCycles", 0.0)),
                "inj": int(stats.get(f"{pref}{r_id}Injections", 0.0)),
            })
    bot_ring_ej_rows.sort(key=lambda row: (-row["eject_fail"], -row["l1_swap"], row["die"], row["ring"]))
    top_eject_fail_rings = bot_ring_ej_rows[:10]

    return {
        "counters": counters,
        "stages": stages_summary,
        "time_buckets": time_buckets,
        "top_slow_has": top_slow_has,
        "top_eject_fail_rings": top_eject_fail_rings,
        "detail_hotspots": detail_hotspots,
        "stage_event_counts": dict(stage_counts),
        "routing": routing_summary,
        "hops_by_tier": dict(hop_by_tier),
        "l2_tag_events": dict(l2_tags),
        "slowest_samples": sample_slow,
    }


def _classify_esl_file(p: Path, log_dir: Path, head: str) -> str:
    rel_dirs = [part.lower() for part in p.relative_to(log_dir).parts[:-1]]
    for d in rel_dirs:
        if d == "halog":
            return "ha"
        if d == "l2log":
            return "l2"
        if d == "hbmclog":
            return "hbmc"
        if d == "sllclog":
            return "sllc"
        if d == "coalescelog":
            return "coc"
        if d == "3diolog":
            return "dio3d"
        if d in ("ringlog_perf", "ringlog/perf") or ("ring" in d and "perf" in d):
            return "ring_perf"
        if d == "ringlog":
            return "ring_perf" if "perf" in p.name.lower() and p.suffix.lower() == ".csv" else "ring_debug"

    name = p.name.lower()
    hlow = head.lower()
    if (p.parent == log_dir and name.endswith("_debug.txt")) or (
        "manyring_" in hlow and ("sendflit" in hlow or "pushflittoin" in hlow or "pushflittooutputbuffer" in hlow)
    ):
        return "ring_debug"
    if "recvchiflit" in head or "TOP RXREQ" in head or "DDR_INTF" in head or "ha" in name:
        return "ha"
    if "l2" in name or "hit ai tag" in hlow:
        return "l2"
    if "hbm" in name or "dram" in name:
        return "hbmc"
    if "sllc" in name:
        return "sllc"
    if "3dio" in name or "cbusy" in hlow:
        return "dio3d"
    if "coalesce" in name or "coc" in name:
        return "coc"
    return "other"


def _read_tail_text(p: Path, max_bytes: int = 16384) -> str:
    size = p.stat().st_size
    with p.open("rb") as f:
        if size > max_bytes:
            f.seek(size - max_bytes)
        raw = f.read().decode("utf-8", errors="replace")
    if size > max_bytes:
        nl = raw.find("\n")
        if nl >= 0:
            raw = raw[nl + 1 :]
    return raw


def _extract_tail_metrics(tail: str, out_counter: collections.Counter) -> List[str]:
    lines = [ln.strip() for ln in tail.splitlines() if ln.strip()]
    tail_lines: List[str] = []
    # Find last major separator ('===' banner or 'current time'), ignoring END / short sub-headers.
    start = 0
    for idx in range(len(lines) - 1, -1, -1):
        low = lines[idx].lower()
        if low.startswith("current time") or "outputpmu" in low:
            start = idx
            break
        if (
            lines[idx].startswith("=====")
            and len(lines[idx]) >= 30
            and "end" not in low
            and idx < len(lines) - 3
        ):
            start = idx
            break
    block = lines[start:] if (len(lines) - start) <= 300 else lines[-200:]
    interesting_tokens = (
        "total", "hit", "miss", "coalesce", "bypass", "cbusy", "read", "write",
        "row_hit", "row_miss", "row_conflict", "req", "snp", "rsp", "dat", "flit", "retry", "drop",
        "replaced", "backpress", "stall", "lock", "full", "bandwidth", "bw", "lat",
        "act", "pre", "ref", "bank", "succ", "fail",
    )
    for ln in block:
        sc = _scrub_schema_line(ln)
        if sc and len(tail_lines) < 15 and sc not in tail_lines:
            tail_lines.append(sc)
        low = ln.lower()
        for m in RE_TAIL_KV.finditer(ln):
            raw_k = " ".join(m.group(1).strip().split())
            raw_k = re.sub(r"^(?:[GMK]?Bps|bps|ns|ps|us|ms)\s+", "", raw_k, flags=re.IGNORECASE)
            klow = raw_k.lower()
            if klow in ("current time", "time", "port id", "core", "state_num", "lanenum", "port", "ch_num"):
                continue
            if not any(tok in klow for tok in interesting_tokens):
                continue
            ck = _scrub_schema_line(raw_k).replace(" ", "_")[:48]
            if not ck:
                continue
            try:
                out_counter[ck] += float(m.group(2))
            except ValueError:
                pass
        if "row_hit" in low:
            out_counter["row_hit_lines"] += 1
        if "row_miss" in low:
            out_counter["row_miss_lines"] += 1
        if "row_conflict" in low:
            out_counter["row_conflict_lines"] += 1
    return tail_lines


def _sniffer_esl(log_dir: Path, skip_ring_debug: bool = False, skip_ha_debug: bool = False) -> dict:
    """Scan internal ESL log directory for HA, Ring, COC, 3DIO, L2, HBM, SLLC metrics."""
    ha_addr_ch = collections.defaultdict(collections.Counter)
    ha_req_cnt = 0
    ha_req_snp_cnt = 0
    ha_req_plain_cnt = 0
    ha_rsp_cnt = 0
    ha_retry_cnt = 0
    l2_hit = 0
    l2_miss = 0
    dram_cmds = collections.Counter()
    ring_hops = 0
    ring_inject = 0
    ring_eject = 0
    cbusy_counts = collections.Counter()
    file_kinds = collections.Counter()
    ring_perf_rows = 0
    ring_ejt_fail = 0
    perf_csv_rows = collections.Counter()
    perf_csv_sums: Dict[str, collections.Counter] = collections.defaultdict(collections.Counter)
    text_perf_sums: Dict[str, collections.Counter] = collections.defaultdict(collections.Counter)
    log_schemas: Dict[str, List[dict]] = collections.defaultdict(list)
    seen_schema_keys: Dict[str, set] = collections.defaultdict(set)

    for p in sorted(log_dir.rglob("*")):
        if not p.is_file() or p.stat().st_size == 0:
            continue
        try:
            with p.open("r", encoding="utf-8", errors="replace") as f:
                head = f.read(4096)
        except OSError:
            continue

        kind = _classify_esl_file(p, log_dir, head)
        file_kinds[kind] += 1
        is_csv = p.suffix.lower() == ".csv"

        if kind == "ring_debug" and skip_ring_debug:
            if not log_schemas["ring_debug"]:
                split_recs = [r for r in re.split(r"(?=\[\s*\d+(?:\.\d+)?\s*ns\])", head) if r.strip()]
                samples: List[str] = []
                for rec in split_recs:
                    sc = _scrub_schema_line(rec)
                    if sc and sc not in samples:
                        samples.append(sc)
                    if len(samples) >= 3:
                        break
                if samples:
                    log_schemas["ring_debug"].append({"type": "text", "sample_lines": samples})
            continue

        if kind == "ha" and skip_ha_debug and not is_csv:
            if not log_schemas["ha"]:
                samples_ha: List[str] = []
                for ln in head.splitlines():
                    if not ln.strip():
                        continue
                    sc = _scrub_schema_line(ln)
                    if sc and sc not in samples_ha:
                        samples_ha.append(sc)
                    if len(samples_ha) >= 3:
                        break
                if samples_ha:
                    log_schemas["ha"].append({"type": "text", "sample_lines": samples_ha})
            continue

        if is_csv:
            try:
                with p.open("r", encoding="utf-8", errors="replace", newline="") as f:
                    rdr = csv.reader(f)
                    raw_hdr = next(rdr, None)
                    if not raw_hdr:
                        continue
                    cols = [c.strip() for c in raw_hdr]
                    hdr_sig = tuple(cols[:30])
                    if len(log_schemas[kind]) < 2 and hdr_sig not in seen_schema_keys[kind]:
                        seen_schema_keys[kind].add(hdr_sig)
                        log_schemas[kind].append({"type": "csv", "cols": [_scrub_schema_line(c) for c in cols[:30]]})

                    is_ring_perf = (kind == "ring_perf") or ("UPOutFail" in cols or "DNOutFail" in cols)
                    if is_ring_perf and kind != "ring_perf":
                        file_kinds["ring_perf_csv"] += 1
                    col_idx = {c: i for i, c in enumerate(cols)}
                    up_i = col_idx.get("UPOutFail")
                    dn_i = col_idx.get("DNOutFail")
                    sum_cols = [
                        (i, _scrub_schema_line(c))
                        for i, c in enumerate(cols)
                        if c and c.lower() not in _SKIP_SUM_COLS and not c.lower().endswith("_id")
                    ][:40]
                    for row in rdr:
                        if not row:
                            continue
                        perf_csv_rows[kind] += 1
                        if is_ring_perf:
                            ring_perf_rows += 1
                            if up_i is not None and up_i < len(row):
                                try:
                                    ring_ejt_fail += int(float(row[up_i] or 0))
                                except ValueError:
                                    pass
                            if dn_i is not None and dn_i < len(row):
                                try:
                                    ring_ejt_fail += int(float(row[dn_i] or 0))
                                except ValueError:
                                    pass
                        for i, cname in sum_cols:
                            if i >= len(row) or not cname:
                                continue
                            val_s = row[i].strip()
                            if not val_s:
                                continue
                            try:
                                perf_csv_sums[kind][cname] += float(val_s)
                            except ValueError:
                                pass
            except Exception:
                pass
            continue

        # Streaming text parser (safe for multi-hundred-MB logs)
        sample_lines: List[str] = []
        if kind == "ring_debug":
            split_recs = [r for r in re.split(r"(?=\[\s*\d+(?:\.\d+)?\s*ns\])", head) if r.strip()]
            for rec in split_recs:
                sc = _scrub_schema_line(rec)
                if sc and sc not in sample_lines:
                    sample_lines.append(sc)
                if len(sample_lines) >= 3:
                    break
            overlap = ""
            with p.open("r", encoding="utf-8", errors="replace") as f:
                while True:
                    chunk = f.read(1024 * 1024)
                    if not chunk:
                        break
                    buf = overlap + chunk
                    keep = min(32, len(buf)) if len(chunk) == 1024 * 1024 else 0
                    scan = buf[: len(buf) - keep] if keep else buf
                    ring_hops += scan.count("sendFlit to direction")
                    ring_inject += scan.count("pushFlitToIn")
                    ring_eject += scan.count("pushFlitToOutputBuffer")
                    overlap = buf[len(buf) - keep :] if keep else ""
        elif kind in ("coc", "dio3d", "l2", "hbmc", "sllc"):
            tail_txt = _read_tail_text(p, max_bytes=32768)
            tail_samples = _extract_tail_metrics(tail_txt, text_perf_sums[kind])
            tail_key = f"{kind}_tail"
            if tail_samples and not log_schemas[tail_key]:
                log_schemas[tail_key].append({"type": "text", "sample_lines": tail_samples})

            scan_txt = tail_txt if p.stat().st_size <= 32768 else (head + "\n" + tail_txt)
            for line in scan_txt.splitlines():
                if not line.strip():
                    continue
                if len(sample_lines) < 3:
                    sc = _scrub_schema_line(line)
                    if sc and sc not in sample_lines:
                        sample_lines.append(sc)
                if kind == "l2":
                    m_l2 = RE_SET_TAG.search(line)
                    if m_l2:
                        if m_l2.group(2) == "1":
                            l2_hit += 1
                        else:
                            l2_miss += 1
                    elif RE_L2_HIT_ALT.search(line):
                        l2_hit += 1
                    elif RE_L2_MISS_ALT.search(line):
                        l2_miss += 1
                elif kind == "hbmc":
                    cm = RE_DRAM_CMD.search(line)
                    if cm:
                        dram_cmds[cm.group(1)] += 1
                elif kind == "dio3d":
                    for m_cb in RE_CBUSY.finditer(line):
                        cbusy_counts[m_cb.group(1)] += 1
        else:
            with p.open("r", encoding="utf-8", errors="replace") as f:
                for line in f:
                    if not line.strip():
                        continue
                    if len(sample_lines) < 3:
                        sc = _scrub_schema_line(line)
                        if sc and sc not in sample_lines:
                            sample_lines.append(sc)
                    if kind == "ha":
                        if "TOP RXREQ(SNP)" in line or "TOP RXSNP" in line:
                            ha_req_cnt += 1
                            ha_req_snp_cnt += 1
                            ad = RE_ADDR.search(line)
                            tg = RE_TGT.search(line)
                            ch = RE_CH_BRACKET.search(line)
                            if ad and tg and ch:
                                ha_addr_ch[ad.group(1).lower()][(ch.group(1).upper(), tg.group(1).lower())] += 1
                        elif "TOP RXREQ" in line:
                            ha_req_cnt += 1
                            ha_req_plain_cnt += 1
                            ad = RE_ADDR.search(line)
                            tg = RE_TGT.search(line)
                            ch = RE_CH_BRACKET.search(line)
                            if ad and tg and ch:
                                ha_addr_ch[ad.group(1).lower()][(ch.group(1).upper(), tg.group(1).lower())] += 1
                        elif "TOP TXDAT" in line or "TOP TXRSP" in line:
                            ha_rsp_cnt += 1
                        if "RETRY" in line.upper():
                            ha_retry_cnt += 1
                        m_l2 = RE_SET_TAG.search(line)
                        if m_l2:
                            if m_l2.group(2) == "1":
                                l2_hit += 1
                            else:
                                l2_miss += 1
                        elif RE_L2_HIT_ALT.search(line):
                            l2_hit += 1
                        elif RE_L2_MISS_ALT.search(line):
                            l2_miss += 1
                        if "DDR_INTF" in line:
                            cm = RE_DRAM_CMD.search(line)
                            if cm:
                                dram_cmds[cm.group(1)] += 1

        if sample_lines and len(log_schemas[kind]) < 2:
            sig = tuple(sample_lines)
            if sig not in seen_schema_keys[kind]:
                seen_schema_keys[kind].add(sig)
                log_schemas[kind].append({"type": "text", "sample_lines": sample_lines})

    def _round_sums(src: Dict[str, collections.Counter]) -> Dict[str, Dict[str, Any]]:
        out_m: Dict[str, Dict[str, Any]] = {}
        for k, cnt in sorted(src.items()):
            out_m[k] = {
                ck: (int(round(cv)) if abs(cv - round(cv)) < 1e-6 else round(cv, 3))
                for ck, cv in sorted(cnt.items())
                if cv != 0
            }
        return out_m

    return {
        "file_kinds": dict(file_kinds),
        "ha_req_cnt": ha_req_cnt,
        "ha_req_plain_cnt": ha_req_plain_cnt,
        "ha_req_snp_cnt": ha_req_snp_cnt,
        "ha_rsp_cnt": ha_rsp_cnt,
        "ha_retry_cnt": ha_retry_cnt,
        "ha_addr_ch": {a: {f"{c}:{t}": n for (c, t), n in cnt.items()} for a, cnt in sorted(ha_addr_ch.items())},
        "l2_hit": l2_hit,
        "l2_miss": l2_miss,
        "dram_cmds": dict(dram_cmds),
        "ring_hops": ring_hops,
        "ring_inject": ring_inject,
        "ring_eject": ring_eject,
        "ring_perf_rows": ring_perf_rows,
        "ring_ejt_fail": ring_ejt_fail,
        "ring_debug_skipped": skip_ring_debug,
        "ha_debug_skipped": skip_ha_debug,
        "cbusy_counts": dict(cbusy_counts),
        "perf_csv_rows": dict(perf_csv_rows),
        "perf_csv_sums": _round_sums(perf_csv_sums),
        "text_perf_sums": _round_sums(text_perf_sums),
        "log_schemas": dict(log_schemas),
    }


def compare_moon_vs_stages(ref: dict, ext: dict, tol_pct: float = 5.0) -> dict:
    """Compare two MoonSim/canonical stage summaries (or synthetic reference in tests)."""
    diffs = []
    stage_checks = []
    ref_st = ref.get("stages", {})
    ext_st = ext.get("stages", {})
    for s in sorted(set(ref_st) | set(ext_st)):
        rm = ref_st.get(s, {}).get("mean", 0.0)
        em = ext_st.get(s, {}).get("mean", 0.0)
        rp95 = ref_st.get(s, {}).get("p95", 0.0)
        ep95 = ext_st.get(s, {}).get("p95", 0.0)
        err = abs(em - rm) / rm * 100.0 if rm > 0 else (0.0 if em == 0.0 else 100.0)
        ok = err <= tol_pct
        row = {
            "stage": s,
            "ref_mean": rm,
            "ext_mean": em,
            "ref_p95": rp95,
            "ext_p95": ep95,
            "rel_err_pct": round(err, 2),
            "pass": ok,
        }
        stage_checks.append(row)
        if not ok:
            diffs.append({"bucket": "FIXED_LATENCY_OFFSET" if em != rm else "UNKNOWN", **row})

    ref_c = ref.get("counters", {})
    ext_c = ext.get("counters", {})
    ctr_checks = []
    for k in sorted(set(ref_c) & set(ext_c)):
        rv, ev = ref_c[k], ext_c[k]
        if rv == 0 and ev == 0:
            continue
        err = abs(ev - rv) / abs(rv) * 100.0 if rv != 0 else 100.0
        ctr_checks.append({"counter": k, "ref": rv, "ext": ev, "rel_err_pct": round(err, 2)})

    # Routing check
    route_mismatches = []
    ref_r = ref.get("routing", {})
    ext_r = ext.get("routing", {})
    for a in sorted(set(ref_r) & set(ext_r)):
        r0 = ref_r[a][0] if ref_r[a] else {}
        e0 = ext_r[a][0] if ext_r[a] else {}
        if (r0.get("ha_id"), r0.get("ch")) != (e0.get("ha_id"), e0.get("ch")):
            route_mismatches.append({"addr": a, "ref": r0, "ext": e0})
            diffs.append({"bucket": "MAPPING_DIFF", "addr": a, "ref": r0, "ext": e0})

    first_bad = next((d for d in stage_checks if not d["pass"]), None)
    return {
        "passed": len(diffs) == 0,
        "first_divergent_stage": first_bad["stage"] if first_bad else ("MAPPING" if route_mismatches else None),
        "stage_checks": stage_checks,
        "counter_checks": ctr_checks,
        "route_mismatches": route_mismatches,
        "diffs": diffs[:30],
    }


def _render_moon_md(summary: dict, case_name: str) -> str:
    c = summary["counters"]
    lines = [f"# MoonSim Calibration Baseline: {case_name}", ""]
    lines.append("## Summary Counters")
    lines.append("")
    lines.append("| Metric | Value |")
    lines.append("| --- | ---: |")
    for k, v in c.items():
        lines.append(f"| {k} | {v} |")
    lines.append("")
    lines.append("## Seven-Stage Latency Breakdown (ns)")
    lines.append("")
    lines.append("| Stage | Count | Min | P50 | Mean | P95 | P99 | Max |")
    lines.append("| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |")
    for st, d in summary["stages"].items():
        lines.append(
            f"| {st} | {d['count']} | {d['min']} | {d['p50']} | {d['mean']} | {d['p95']} | {d['p99']} | {d['max']} |"
        )
    lines.append("")
    if summary.get("time_buckets"):
        lines.extend([
            "## Time-Bucketed Latency (2000 ns)",
            "",
            "| WindowStartNs | Count | E2E Mean | s5 HA Mean | s6a Bot Mean | s6a Bot P95 |",
            "| --- | ---: | ---: | ---: | ---: | ---: |",
        ])
        for b in summary["time_buckets"]:
            lines.append(
                f"| {b['bucket_ns']} | {b['count']} | {b['e2e_mean']} | {b['s5_mean']} | {b['s6a_mean']} | {b['s6a_p95']} |"
            )
        lines.append("")
    if summary.get("top_slow_has"):
        lines.extend([
            "## Top 10 Slowest HAs (s6a)",
            "",
            "| Die | HA ID | Count | s6a Mean | s6a Max |",
            "| ---: | ---: | ---: | ---: | ---: |",
        ])
        for h in summary["top_slow_has"]:
            lines.append(f"| {h['die']} | {h['ha_id']} | {h['count']} | {h['s6a_mean']} | {h['s6a_max']} |")
        lines.append("")
    if summary.get("top_eject_fail_rings"):
        lines.extend([
            "## Top 10 Bottom Rings by Eject Failures",
            "",
            "| Die | Ring | EjectFailures | L1SwapEntries | L1SwapCycles | Injections |",
            "| ---: | ---: | ---: | ---: | ---: | ---: |",
        ])
        for rr in summary["top_eject_fail_rings"]:
            lines.append(
                f"| {rr['die']} | {rr['ring']} | {rr['eject_fail']} | {rr['l1_swap']} | {rr['l1_cyc']} | {rr['inj']} |"
            )
        lines.append("")
    dh = summary.get("detail_hotspots") or {}
    if dh.get("top_sllc_dat") or dh.get("top_bot_rings"):
        lines.extend(["## Detail Hotspots (SLLC DAT & Bottom DAT Rings)", ""])
        if dh.get("top_sllc_dat"):
            lines.extend([
                "### Top SLLC DAT Links",
                "",
                "| Link | Port | FlitsOut | PldUtil | AvgTransitCyc | MaxTransitCyc |",
                "| --- | ---: | ---: | ---: | ---: | ---: |",
            ])
            for s in dh["top_sllc_dat"]:
                lines.append(
                    f"| {s['link']} | {s['port']} | {s['flitsOut']} | {s['pldUtil']} | {s['avgTransitCycles']} | {s['maxTransitCycles']} |"
                )
            lines.append("")
        if dh.get("top_bot_rings"):
            lines.extend([
                "### Top Bottom DAT Ring Segments",
                "",
                "| Die | Ring | Sub | Dir | CS | ValidLoad |",
                "| ---: | ---: | ---: | ---: | ---: | ---: |",
            ])
            for r in dh["top_bot_rings"]:
                lines.append(f"| {r['die']} | {r['ring']} | {r['sub']} | {r['dir']} | {r['cs']} | {r['validLoad']} |")
            lines.append("")
    if summary["routing"]:
        lines.append("## Address Routing Sample")
        lines.append("")
        lines.append("| Addr | Die | Sub-Ch | HA ID | Partition | Count |")
        lines.append("| --- | ---: | --- | ---: | ---: | ---: |")
        for addr, items in list(summary["routing"].items())[:25]:
            it = items[0]
            lines.append(f"| {addr} | {it['die']} | {it['ch']} | {it['ha_id']} | {it['part_id']} | {it['count']} |")
        lines.append("")
    return "\n".join(lines)


def _trim_json_to_cap(obj: dict, max_bytes: int = MAX_JSON_BYTES) -> str:
    txt = json.dumps(obj, ensure_ascii=False, indent=1) + "\n"
    if len(txt.encode("utf-8")) <= max_bytes:
        return txt
    trimmed = dict(obj)
    trimmed["slowest_samples"] = trimmed.get("slowest_samples", [])[:10]
    trimmed["routing"] = dict(list(trimmed.get("routing", {}).items())[:30])
    if isinstance(trimmed.get("moon"), dict):
        trimmed["moon"] = dict(trimmed["moon"])
        trimmed["moon"]["slowest_samples"] = trimmed["moon"].get("slowest_samples", [])[:10]
        trimmed["moon"]["routing"] = dict(list(trimmed["moon"].get("routing", {}).items())[:30])
    txt = json.dumps(trimmed, ensure_ascii=False, indent=1) + "\n"
    if len(txt.encode("utf-8")) <= max_bytes:
        return txt
    trimmed.pop("slowest_samples", None)
    if isinstance(trimmed.get("moon"), dict):
        trimmed["moon"].pop("slowest_samples", None)
    txt = json.dumps(trimmed, ensure_ascii=False) + "\n"
    if len(txt.encode("utf-8")) <= max_bytes:
        return txt
    if isinstance(trimmed.get("esl_summary"), dict):
        trimmed["esl_summary"] = dict(trimmed["esl_summary"])
        trimmed["esl_summary"].pop("log_schemas", None)
        trimmed["esl_summary"]["perf_csv_sums"] = {
            k: dict(list(v.items())[:15])
            for k, v in trimmed["esl_summary"].get("perf_csv_sums", {}).items()
        }
        trimmed["esl_summary"]["text_perf_sums"] = {
            k: dict(list(v.items())[:15])
            for k, v in trimmed["esl_summary"].get("text_perf_sums", {}).items()
        }
    txt = json.dumps(trimmed, ensure_ascii=False) + "\n"
    if len(txt.encode("utf-8")) <= max_bytes:
        return txt
    if isinstance(trimmed.get("routing_channel_check"), dict):
        rc = dict(trimmed["routing_channel_check"])
        rc.pop("sample", None)
        trimmed["routing_channel_check"] = rc
    if isinstance(trimmed.get("moon"), dict):
        trimmed["moon"].pop("routing", None)
    txt = json.dumps(trimmed, ensure_ascii=False) + "\n"
    if len(txt.encode("utf-8")) <= max_bytes:
        return txt
    trimmed.pop("routing", None)
    txt = json.dumps(trimmed, ensure_ascii=False) + "\n"
    if len(txt.encode("utf-8")) <= max_bytes:
        return txt
    if isinstance(trimmed.get("moon"), dict):
        trimmed["moon"].pop("detail_hotspots", None)
        trimmed["moon"].pop("top_slow_has", None)
        trimmed["moon"].pop("time_buckets", None)
    return json.dumps(trimmed, ensure_ascii=False) + "\n"


def _summarize_stim_csv(path: Path) -> Dict[str, Any]:
    rows = rd_rows = wr_rows = other_rows = sys_rows = 0
    first_cycle: Optional[int] = None
    last_cycle: Optional[int] = None
    with path.open("r", encoding="utf-8", errors="replace") as fh:
        for line in fh:
            s = line.strip()
            if not s or s.startswith("#"):
                continue
            cols = s.split(",")
            if len(cols) < 5:
                continue
            try:
                cyc = int(cols[0])
                op_t = int(cols[2])
            except ValueError:
                continue
            rows += 1
            if op_t == 0:
                rd_rows += 1
            elif op_t == 1:
                wr_rows += 1
            else:
                other_rows += 1
            if len(cols) > 5 and cols[5].strip():
                try:
                    if int(cols[5], 0) == 0xFFFFFFFF:
                        sys_rows += 1
                except ValueError:
                    pass
            first_cycle = cyc if first_cycle is None else min(first_cycle, cyc)
            last_cycle = cyc if last_cycle is None else max(last_cycle, cyc)
    return {
        "rows": rows,
        "rd_rows": rd_rows,
        "wr_rows": wr_rows,
        "other_rows": other_rows,
        "sys_rows": sys_rows,
        "first_cycle": first_cycle if first_cycle is not None else 0,
        "last_cycle": last_cycle if last_cycle is not None else 0,
    }


_RE_PER_BANK_METRIC = re.compile(r"^(?:Bank\d+_|RANK\d+_bg\d+_)")


def _rank_tail_metric(kind: str, key: str) -> Tuple[int, str]:
    if kind == "hbmc" and _RE_PER_BANK_METRIC.match(key):
        return (1, key)
    return (0, key)


def summarize_phase3_dir(diff_dir: Path, title_case: str = "phase3") -> str:
    cases: List[Dict[str, Any]] = []
    for jp in sorted(diff_dir.glob("DIFF_*.json")):
        if jp.name.endswith("_cache.json"):
            continue
        try:
            data = json.loads(jp.read_text(encoding="utf-8"))
        except Exception:
            continue
        if not isinstance(data, dict) or "moon" not in data or "esl_summary" not in data:
            continue
        cases.append(data)

    lines = [
        f"# SoC Phase 3 Multi-Case Summary ({title_case})",
        "",
        f"Cases summarized: {len(cases)}",
        "",
        "## Overview: Timing, Stimulus & E2E Latency",
        "",
        "| Case | Stim (Rd/Wr/Sys) | ESL Exit Cyc (ns) | Moon ns (Drained) | E2E Mean / P95 (ns) | Moon COC In (Rd/Wr) |",
        "| --- | --- | --- | --- | --- | --- |",
    ]
    for data in cases:
        cname = str(data.get("case", "unknown"))
        m = data.get("moon", {})
        mc = m.get("counters", {})
        e2e = m.get("stages", {}).get("e2e_ns", {})
        stim = data.get("stim_summary") or {}
        tp = data.get("timing_pair") or {}
        if stim:
            stim_str = f"{stim.get('rows', 0)} ({stim.get('rd_rows', 0)}/{stim.get('wr_rows', 0)}/{stim.get('sys_rows', 0)})"
        else:
            stim_str = f"{mc.get('stimInjected', 0)} ({mc.get('cocReadsIn', 0)}/{mc.get('cocWritesIn', 0)}/-)"
        esl_cyc = tp.get("esl_exit_cycle", 0)
        esl_ns = tp.get("esl_simulated_ns", 0)
        esl_str = f"{esl_cyc} ({esl_ns})" if esl_cyc else "0 (-)"
        moon_ns = mc.get("simulatedNs", 0)
        drained = mc.get("drained", 0)
        e2e_str = f"{e2e.get('mean', 0)} / {e2e.get('p95', 0)}"
        coc_in = f"{mc.get('cocReadsIn', 0)} / {mc.get('cocWritesIn', 0)}"
        lines.append(f"| {cname} | {stim_str} | {esl_str} | {moon_ns} ({drained}) | {e2e_str} | {coc_in} |")

    lines.extend([
        "",
        "## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)",
        "",
        "| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |",
        "| --- | --- | --- | --- | --- | --- | --- |",
    ])
    for data in cases:
        cname = str(data.get("case", "unknown"))
        mc = data.get("moon", {}).get("counters", {})
        esl = data.get("esl_summary", {})
        tail = esl.get("text_perf_sums", {})
        esl_l2 = tail.get("l2", {})
        esl_hbmc = tail.get("hbmc", {})
        esl_sllc = tail.get("sllc", {})

        ha_str = f"{mc.get('haReadsIn', 0)}/{mc.get('haWritesIn', 0)}/{mc.get('haEvictions', 0)}/{mc.get('haDirtyWritebacks', 0)}"
        m_l2_wr = round(mc.get("haL2bWrBytes", 0) / 256.0, 1)
        m_l2_rd = round(mc.get("haL2bRdBytes", 0) / 256.0, 1)
        e_l2_wr = round(esl_l2.get("Total_Rx_ha_dat_cnt", 0) / 8.0, 1)
        e_l2_rd = round((esl_l2.get("Total_Tx_noc_dat_cnt", 0) + esl_l2.get("Total_Tx_ha_dat_cnt", 0)) / 8.0, 1)

        m_hbm_rd = mc.get("haHbmRdReqs", 0)
        m_hbm_wr = mc.get("haHbmWrReqs", 0)
        e_hbm_rd = esl_hbmc.get("Total_Gbuf_read", esl_hbmc.get("Active_cnt", esl.get("dram_cmds", {}).get("READ", 0)))
        e_hbm_wr = esl_hbmc.get("Total_Gbuf_write", esl_hbmc.get("Write_cnt", esl.get("dram_cmds", {}).get("WRITE", 0)))

        m_sllc_dat = mc.get("sllcFlitsIn_DAT", 0)
        e_sllc_dat = esl_sllc.get("Cycle_DAT_Flit", 0)
        blk_str = f"{mc.get('sllcTxBlockedCycles', 0)}/{mc.get('dio3dTxBlockedCycles', 0)}"
        lines.append(
            f"| {cname} | {ha_str} | {m_l2_wr} vs {e_l2_wr} | {m_l2_rd} vs {e_l2_rd} | "
            f"{m_hbm_rd}/{m_hbm_wr} vs {e_hbm_rd}/{e_hbm_wr} | {m_sllc_dat} vs {e_sllc_dat} | {blk_str} |"
        )
    lines.append("")
    return "\n".join(lines)


def _enforce_export(paths: Sequence[Path]) -> None:
    for p in paths:
        cap = MAX_JSON_BYTES if p.suffix == ".json" else MAX_MD_BYTES
        errs, _ = audit_file(p, max_bytes=cap)
        if errs:
            raise RuntimeError(f"sanitization/size failure on {p.name}: {errs}")


def main(argv: Sequence[str] = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--case", default="bl00", help="calibration case name")
    ap.add_argument("--moon-only", type=Path, help="summarize one MoonSim results directory only")
    ap.add_argument("--moon", type=Path, help="MoonSim results directory for paired diff")
    ap.add_argument("--esl-logs", type=Path, help="internal ESL logs directory for paired diff")
    ap.add_argument("--ref-summary", type=Path, help="reference MOON_BASELINE.json (for regression/negative tests)")
    ap.add_argument("--ext-summary", type=Path, help="external MOON_BASELINE.json (for regression/negative tests)")
    ap.add_argument("--tol-pct", type=float, default=5.0, help="allowed relative percentage difference (default 5.0)")
    ap.add_argument("--skip-ring-debug", action="store_true",
                    help="skip scanning multi-GB ring_debug file bodies (keep file count + 1 head schema sample)")
    ap.add_argument("--skip-ha-debug", action="store_true",
                    help="skip scanning multi-GB HALog text bodies (keep file count + 1 head schema sample)")
    ap.add_argument("--esl-from-diff", type=Path,
                    help="reuse esl_summary / routing_channel_check from a prior DIFF_*.json when skipping heavy logs")
    ap.add_argument("--esl-exit-cycle", type=int, default=0,
                    help="internal ESL total top-die cycles at simulation exit")
    ap.add_argument("--esl-top-ghz", type=float, default=2.5,
                    help="top-die frequency in GHz for converting --esl-exit-cycle to ns (default 2.5)")
    ap.add_argument("--stim-csv", type=Path,
                    help="optional stimulus CSV to include aggregate row/op counts (sanitized)")
    ap.add_argument("--summarize-dir", type=Path,
                    help="aggregate all DIFF_*.json files in this directory into SUMMARY_<case>.md")
    ap.add_argument("--out-dir", type=Path, required=True, help="output directory")
    args = ap.parse_args(argv)

    args.out_dir.mkdir(parents=True, exist_ok=True)

    if args.summarize_dir:
        sp = args.out_dir / f"SUMMARY_{args.case}.md"
        sp.write_text(summarize_phase3_dir(args.summarize_dir, args.case), encoding="utf-8")
        _enforce_export((sp,))
        print(f"[OK] summary written -> {sp}")
        return 0

    if args.moon_only:
        summary = summarize_moon(args.moon_only)
        jp = args.out_dir / "MOON_BASELINE.json"
        mp = args.out_dir / "MOON_BASELINE.md"
        jp.write_text(_trim_json_to_cap(summary), encoding="utf-8")
        mp.write_text(_render_moon_md(summary, args.case), encoding="utf-8")
        _enforce_export((jp, mp))
        print(f"[OK] moon baseline: {summary['counters'].get('stimResponses', 0)} resp, "
              f"e2e_mean={summary['stages'].get('e2e_ns', {}).get('mean', 0)} ns -> {args.out_dir}")
        return 0

    if args.ref_summary and args.ext_summary:
        ref = json.loads(args.ref_summary.read_text(encoding="utf-8"))
        ext = json.loads(args.ext_summary.read_text(encoding="utf-8"))
        res = compare_moon_vs_stages(ref, ext, args.tol_pct)
        jp = args.out_dir / f"DIFF_{args.case}.json"
        mp = args.out_dir / f"REPORT_{args.case}.md"
        jp.write_text(_trim_json_to_cap(res), encoding="utf-8")
        md = [
            f"# SoC Diff Report: {args.case}",
            "",
            f"- Result: {'PASS' if res['passed'] else 'FAIL'}",
            f"- First divergent stage: {res['first_divergent_stage'] or 'NONE'}",
            "",
            "| Stage | Ref Mean | Ext Mean | Rel Err Pct | Status |",
            "| --- | ---: | ---: | ---: | --- |",
        ]
        for s in res["stage_checks"]:
            md.append(
                f"| {s['stage']} | {s['ref_mean']} | {s['ext_mean']} | {s['rel_err_pct']} | "
                f"{'PASS' if s['pass'] else 'FAIL'} |"
            )
        mp.write_text("\n".join(md) + "\n", encoding="utf-8")
        _enforce_export((jp, mp))
        print(f"[{'PASS' if res['passed'] else 'FAIL'}] stage_diff first_bad={res['first_divergent_stage']}")
        return 0 if res["passed"] else 1

    if not args.moon or (not args.esl_logs and not args.esl_from_diff):
        ap.error("provide either --moon-only, (--ref-summary & --ext-summary), or (--moon & (--esl-logs | --esl-from-diff))")

    moon = summarize_moon(args.moon)
    cached_diff = {}
    if args.esl_from_diff and args.esl_from_diff.is_file():
        cached_diff = json.loads(args.esl_from_diff.read_text(encoding="utf-8"))
    cached_esl = cached_diff.get("esl_summary", {}) if isinstance(cached_diff, dict) else {}
    cached_route = cached_diff.get("routing_channel_check") if isinstance(cached_diff, dict) else None

    if args.esl_logs:
        esl = _sniffer_esl(
            args.esl_logs,
            skip_ring_debug=args.skip_ring_debug,
            skip_ha_debug=args.skip_ha_debug,
        )
        if cached_esl:
            if args.skip_ha_debug:
                for k in ("ha_req_cnt", "ha_req_plain_cnt", "ha_req_snp_cnt", "ha_rsp_cnt", "ha_retry_cnt"):
                    if esl.get(k, 0) == 0 and cached_esl.get(k, 0) > 0:
                        esl[k] = cached_esl[k]
                if cached_esl.get("dram_cmds") and sum(cached_esl["dram_cmds"].values()) > sum(esl.get("dram_cmds", {}).values()):
                    esl["dram_cmds"] = cached_esl["dram_cmds"]
                if esl.get("l2_hit", 0) == 0 and esl.get("l2_miss", 0) == 0:
                    esl["l2_hit"] = cached_esl.get("l2_hit", 0)
                    esl["l2_miss"] = cached_esl.get("l2_miss", 0)
                if "ha" in cached_esl.get("log_schemas", {}) and not esl["log_schemas"].get("ha"):
                    esl["log_schemas"]["ha"] = cached_esl["log_schemas"]["ha"]
                esl["ha_from_cache"] = True
            if args.skip_ring_debug and esl.get("ring_hops", 0) == 0 and cached_esl.get("ring_hops", 0) > 0:
                for k in ("ring_hops", "ring_inject", "ring_eject", "ring_ejt_fail"):
                    esl[k] = cached_esl.get(k, 0)
    else:
        esl = {
            "file_kinds": cached_esl.get("file_kinds", {}),
            "ha_req_cnt": cached_esl.get("ha_req_cnt", 0),
            "ha_req_plain_cnt": cached_esl.get("ha_req_plain_cnt", 0),
            "ha_req_snp_cnt": cached_esl.get("ha_req_snp_cnt", 0),
            "ha_rsp_cnt": cached_esl.get("ha_rsp_cnt", 0),
            "ha_retry_cnt": cached_esl.get("ha_retry_cnt", 0),
            "ha_addr_ch": {},
            "l2_hit": cached_esl.get("l2_hit", 0),
            "l2_miss": cached_esl.get("l2_miss", 0),
            "dram_cmds": cached_esl.get("dram_cmds", {}),
            "ring_hops": cached_esl.get("ring_hops", 0),
            "ring_inject": cached_esl.get("ring_inject", 0),
            "ring_eject": cached_esl.get("ring_eject", 0),
            "ring_perf_rows": cached_esl.get("ring_perf_rows", 0),
            "ring_ejt_fail": cached_esl.get("ring_ejt_fail", 0),
            "ring_debug_skipped": True,
            "ha_debug_skipped": True,
            "ha_from_cache": True,
            "cbusy_counts": cached_esl.get("cbusy_counts", {}),
            "perf_csv_rows": cached_esl.get("perf_csv_rows", {}),
            "perf_csv_sums": cached_esl.get("perf_csv_sums", {}),
            "text_perf_sums": cached_esl.get("text_perf_sums", {}),
            "log_schemas": cached_esl.get("log_schemas", {}),
        }

    # Pair observable counters & HA address/channel mapping against internal ESL logs.
    m_ctr = moon["counters"]
    if (args.skip_ha_debug or not args.esl_logs) and not esl["ha_addr_ch"]:
        if isinstance(cached_route, dict) and cached_route.get("total", 0) > 0:
            route_summary_cmp = dict(cached_route)
            route_summary_cmp["note"] = "reused_from_cache"
            n_ok = route_summary_cmp.get("matched", 0)
            route_total = route_summary_cmp.get("total", 0)
            bad_count = route_summary_cmp.get("mismatched", 0)
        else:
            route_total = len(moon["routing"])
            n_ok = 0
            bad_count = 0
            route_summary_cmp = {
                "total": route_total,
                "matched": 0,
                "mismatched": 0,
                "skipped": True,
                "mismatches": [],
                "sample": [],
            }
    else:
        route_cmp = []
        for addr, rlist in sorted(moon["routing"].items()):
            m_ch = rlist[0]["ch"] if rlist else "NA"
            e_map = esl["ha_addr_ch"].get(addr, {})
            e_chs = sorted({k.split(":")[0] for k in e_map})
            route_cmp.append({"addr": addr, "moon_ch": m_ch, "esl_ch": e_chs, "match": (not e_chs) or (m_ch in e_chs)})

        n_ok = sum(1 for r in route_cmp if r["match"])
        bad_routes = [r for r in route_cmp if not r["match"]]
        route_total = len(route_cmp)
        bad_count = len(bad_routes)
        route_summary_cmp = {
            "total": route_total,
            "matched": n_ok,
            "mismatched": bad_count,
            "mismatches": bad_routes[:30],
            "sample": route_cmp[:20],
        }

    paired = {
        "case": args.case,
        "moon": moon,
        "esl_summary": {k: v for k, v in esl.items() if k != "ha_addr_ch"},
        "routing_channel_check": route_summary_cmp,
        "counter_pair": {
            "moon_ring_hops": m_ctr["ringHops"],
            "esl_ring_hops": esl["ring_hops"],
            "esl_ring_inject": esl["ring_inject"],
            "esl_ring_eject": esl["ring_eject"],
            "esl_ring_ejt_fail": esl["ring_ejt_fail"],
            "moon_ha_reads": m_ctr["haReadsIn"],
            "moon_ha_writes": m_ctr["haWritesIn"],
            "moon_ha_evictions": m_ctr["haEvictions"],
            "moon_ha_dirty_wb": m_ctr["haDirtyWritebacks"],
            "esl_ha_req_logs": esl["ha_req_cnt"],
            "esl_ha_req_plain_logs": esl["ha_req_plain_cnt"],
            "esl_ha_req_snp_logs": esl["ha_req_snp_cnt"],
            "esl_ha_rsp_logs": esl["ha_rsp_cnt"],
            "esl_ha_retry_logs": esl["ha_retry_cnt"],
            "moon_l2_hit": m_ctr["haTagHit"],
            "moon_l2_miss": m_ctr["haTagMiss"],
            "esl_l2_hit": esl["l2_hit"],
            "esl_l2_miss": esl["l2_miss"],
            "moon_hbm_rd": m_ctr["haHbmRdReqs"],
            "moon_hbm_wr": m_ctr["haHbmWrReqs"],
            "esl_dram_cmds": esl["dram_cmds"],
        },
    }
    stim_summary: Optional[Dict[str, Any]] = None
    if args.stim_csv and args.stim_csv.is_file():
        stim_summary = _summarize_stim_csv(args.stim_csv)
        paired["stim_summary"] = stim_summary
    timing_pair: Optional[Dict[str, Any]] = None
    if args.esl_exit_cycle > 0:
        esl_ns = round(args.esl_exit_cycle / max(args.esl_top_ghz, 1e-6), 3)
        moon_ns = round(float(m_ctr.get("simulatedNs", 0.0)), 3)
        rel = round(abs(moon_ns - esl_ns) / esl_ns * 100.0, 2) if esl_ns > 0 else 0.0
        timing_pair = {
            "esl_exit_cycle": args.esl_exit_cycle,
            "esl_top_ghz": args.esl_top_ghz,
            "esl_simulated_ns": esl_ns,
            "moon_simulated_ns": moon_ns,
            "rel_err_pct": rel,
        }
        paired["timing_pair"] = timing_pair
    jp = args.out_dir / f"DIFF_{args.case}.json"
    mp = args.out_dir / f"REPORT_{args.case}.md"
    jp.write_text(_trim_json_to_cap(paired), encoding="utf-8")

    md = [
        f"# SoC Paired Calibration Report: {args.case}",
        "",
        "## ESL Log Coverage",
        "",
        "| Log Kind | Files |",
        "| --- | ---: |",
    ]
    for k, v in sorted(esl["file_kinds"].items()):
        md.append(f"| {k} | {v} |")
    ring_note = " (body skipped by flag)" if esl.get("ring_debug_skipped") else ""
    ha_note = " (cached)" if esl.get("ha_from_cache") else (" (skipped)" if esl.get("ha_debug_skipped") else "")
    route_note = (
        f" [{route_summary_cmp['note']}]" if "note" in route_summary_cmp
        else (" [skipped]" if route_summary_cmp.get("skipped") else "")
    )
    md.extend([
        "",
        "## Cross-Simulator Counters",
        "",
    ])
    if timing_pair:
        md.append(
            f"- Total simulated ns: Moon {timing_pair['moon_simulated_ns']} ns vs ESL {timing_pair['esl_simulated_ns']} ns "
            f"(exit cycle {timing_pair['esl_exit_cycle']} @ {timing_pair['esl_top_ghz']} GHz, diff {timing_pair['rel_err_pct']}%)"
        )
    if stim_summary:
        md.append(
            f"- Stimulus rows: total={stim_summary['rows']} (rd={stim_summary['rd_rows']}, "
            f"wr={stim_summary['wr_rows']}, other={stim_summary['other_rows']}, sys={stim_summary['sys_rows']}), "
            f"cycles={stim_summary['first_cycle']}..{stim_summary['last_cycle']}"
        )
    md.extend([
        f"- Moon COC in/out (rd/wr): in={m_ctr['cocReadsIn']}/{m_ctr['cocWritesIn']}, out={m_ctr['cocReadsOut']}/{m_ctr['cocWritesOut']}",
        f"- Moon ring hops: {m_ctr['ringHops']} vs ESL ring hops{ring_note}: {esl['ring_hops']} (inject={esl['ring_inject']}, eject={esl['ring_eject']}, ejt_fail={esl['ring_ejt_fail']})",
        f"- Moon HA reads/writes/evictions/dirtyWB: {m_ctr['haReadsIn']}/{m_ctr['haWritesIn']}/{m_ctr['haEvictions']}/{m_ctr['haDirtyWritebacks']} vs ESL HA req/rsp seen{ha_note}: {esl['ha_req_cnt']}/{esl['ha_rsp_cnt']} (plain={esl['ha_req_plain_cnt']}, snp={esl['ha_req_snp_cnt']}, retry={esl['ha_retry_cnt']})",
        f"- Moon L2 hit/miss: {m_ctr['haTagHit']}/{m_ctr['haTagMiss']} vs ESL L2 hit/miss{ha_note}: {esl['l2_hit']}/{esl['l2_miss']}",
        f"- Moon HBM reads/writes: {m_ctr['haHbmRdReqs']}/{m_ctr['haHbmWrReqs']} vs ESL DRAM cmds: "
        + (", ".join(f"{k}={v}" for k, v in sorted(esl["dram_cmds"].items())) or "none"),
        f"- Routing channel check{route_note}: {n_ok}/{route_total} matched ({bad_count} mismatched)",
        f"- Moon E2E mean/p95 (ns): {moon['stages'].get('e2e_ns', {}).get('mean', 0)} / {moon['stages'].get('e2e_ns', {}).get('p95', 0)}",
        "",
    ])
    if esl.get("perf_csv_sums"):
        md.extend(["## ESL Perf CSV Sums", ""])
        for k, sums in sorted(esl["perf_csv_sums"].items()):
            rows_n = esl.get("perf_csv_rows", {}).get(k, 0)
            md.append(f"### {k} (rows={rows_n})")
            md.append("")
            md.append("| Column | Sum |")
            md.append("| --- | ---: |")
            for ck, cv in list(sums.items())[:25]:
                md.append(f"| {ck} | {cv} |")
            md.append("")
    if esl.get("text_perf_sums"):
        md.extend(["## ESL Text Perf Tail Sums", ""])
        for k, sums in sorted(esl["text_perf_sums"].items()):
            md.append(f"### {k}")
            md.append("")
            md.append("| Metric | Sum |")
            md.append("| --- | ---: |")
            ranked_items = sorted(sums.items(), key=lambda kv: _rank_tail_metric(k, kv[0]))[:35]
            for ck, cv in ranked_items:
                md.append(f"| {ck} | {cv} |")
            md.append("")
    if esl.get("log_schemas"):
        md.extend(["## ESL Log Schemas (Sanitized)", ""])
        for k, samples in sorted(esl["log_schemas"].items()):
            md.append(f"### {k}")
            for sm in samples:
                if sm["type"] == "csv":
                    md.append("- csv_cols: " + ", ".join(sm["cols"]))
                else:
                    for sl in sm["sample_lines"]:
                        md.append(f"- text: `{sl}`")
            md.append("")
    md.append(_render_moon_md(moon, args.case))
    mp.write_text("\n".join(md) + "\n", encoding="utf-8")
    _enforce_export((jp, mp))
    print(f"[OK] paired diff written -> {args.out_dir}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
