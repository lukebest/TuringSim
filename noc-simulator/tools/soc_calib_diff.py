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
import json
import math
import re
import statistics
import sys
from pathlib import Path
from typing import Any, Dict, List, Optional, Sequence, Tuple

from sanitize_check import audit_file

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
RE_DRAM_CMD = re.compile(r"\b(ACT|PRE|RD|WR|READ|WRITE|REF)\b")
RE_CBUSY = re.compile(r"\bcbusy(?:_level)?\s*[:=]\s*(\d+)", re.IGNORECASE)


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


def summarize_moon(results_dir: Path, top_n_divs: int = 30) -> dict:
    stats = load_moon_stats(results_dir)
    tdir = _trace_root(results_dir)

    calib_path = tdir / "calib_events.csv"
    flit_path = tdir / "flit.csv"
    hop_path = tdir / "hop.csv"

    up_events: Dict[str, Dict[str, List[dict]]] = collections.defaultdict(lambda: collections.defaultdict(list))
    io_events: Dict[str, Dict[str, List[dict]]] = collections.defaultdict(lambda: collections.defaultdict(list))
    net_events: Dict[str, Dict[str, List[dict]]] = collections.defaultdict(lambda: collections.defaultdict(list))
    up_to_down: Dict[str, str] = {}
    stage_counts: collections.Counter = collections.Counter()
    l2_tags = collections.Counter()
    addrs_seen: set = set()

    up_stages = {"STIM_INJ", "STIM_DONE", "COC_RX", "COC_TX_UP", "COC_MERGE"}
    io_stages = {"COC_TX_IO", "COC_RX_IO"}

    if calib_path.is_file():
        with calib_path.open("r", encoding="utf-8", newline="") as f:
            for r in csv.DictReader(f):
                st = r["stage"]
                stage_counts[st] += 1
                addr = r["addr"].lower()
                if addr not in ("", "0", "0x0"):
                    addrs_seen.add(addr)
                tx = r["tx_id"]
                dn = r["down_id"]
                ev = {
                    "t": float(r["time_ns"]),
                    "stage": st,
                    "die": int(r["die"]),
                    "mod": int(r["mod_id"]),
                    "tx": tx,
                    "down": dn,
                    "ch": r["ch"],
                    "addr": addr,
                    "bytes": int(r["bytes"]),
                    "aux": int(r["aux"]),
                }
                if st in up_stages:
                    if tx != "0":
                        up_events[tx][st].append(ev)
                    if st == "COC_MERGE" and tx != "0" and dn != "0":
                        up_to_down[tx] = dn
                elif st in io_stages:
                    if dn != "0":
                        io_events[dn][st].append(ev)
                else:
                    if tx != "0":
                        net_events[tx][st].append(ev)
                if st == "HA_TAG":
                    l2_tags["hit" if ev["aux"] == 1 else "miss"] += 1

    # Stage breakdown per upstream tx_id (bridged via up_to_down -> down_id when COC is on).
    tx_stage_durs: Dict[str, List[float]] = collections.defaultdict(list)
    tx_rows: List[dict] = []
    for tx, by_st in up_events.items():
        inj = by_st.get("STIM_INJ")
        done = by_st.get("STIM_DONE")
        if not inj or not done:
            continue
        t0 = inj[0]["t"]
        t7 = done[-1]["t"]
        e2e = round(t7 - t0, 3)
        addr = inj[0]["addr"]

        dn_key = up_to_down.get(tx)
        net_key = dn_key if dn_key else tx

        def first_ev(stage: str, side: str = "req") -> Optional[dict]:
            if stage in io_stages:
                evs = list(io_events.get(dn_key, {}).get(stage, [])) if dn_key else []
            elif stage in up_stages:
                evs = list(by_st.get(stage, []))
            else:
                evs = list(net_events.get(net_key, {}).get(stage, []))
            if not evs:
                return None
            if side == "req":
                req_evs = [x for x in evs if x["ch"] in ("req", "snp")]
                return min(req_evs or evs, key=lambda x: x["t"])
            rsp_evs = [x for x in evs if x["ch"] in ("dat", "rsp")]
            return max(rsp_evs or evs, key=lambda x: x["t"])

        coc_rx = by_st.get("COC_RX", [])
        ev_coc_rx = min(coc_rx, key=lambda x: x["t"]) if coc_rx else None
        ev_coc_tx = first_ev("COC_TX_IO", "req")
        ev_dio_rx_f = first_ev("DIO3D_RX", "req")
        ev_dio_tx_f = first_ev("DIO3D_TX", "req")
        ev_ha_rx = first_ev("HA_RX", "req")
        ev_ha_tx = first_ev("HA_TX", "rsp")
        ev_coc_rx_b = first_ev("COC_RX_IO", "rsp")
        ev_coc_up = max(by_st.get("COC_TX_UP", []), key=lambda x: x["t"]) if by_st.get("COC_TX_UP") else None

        segs: Dict[str, Optional[float]] = {
            "e2e_ns": e2e,
            "s1_top_fwd_ns": round(ev_coc_rx["t"] - t0, 3) if ev_coc_rx else None,
            "s2_coc_fwd_ns": round(ev_coc_tx["t"] - ev_coc_rx["t"], 3) if (ev_coc_rx and ev_coc_tx) else None,
            "s3_3dio_fwd_ns": round(ev_dio_tx_f["t"] - ev_dio_rx_f["t"], 3) if (ev_dio_rx_f and ev_dio_tx_f) else None,
            "s4_bot_fwd_ns": round(ev_ha_rx["t"] - ev_dio_tx_f["t"], 3) if (ev_dio_tx_f and ev_ha_rx) else None,
            "s5_ha_mem_ns": round(ev_ha_tx["t"] - ev_ha_rx["t"], 3) if (ev_ha_rx and ev_ha_tx) else None,
            "s6_bot_3dio_coc_ret_ns": round(ev_coc_up["t"] - ev_ha_tx["t"], 3) if (ev_ha_tx and ev_coc_up) else (
                round(ev_coc_rx_b["t"] - ev_ha_tx["t"], 3) if (ev_ha_tx and ev_coc_rx_b) else None
            ),
            "s7_top_ret_ns": round(t7 - ev_coc_up["t"], 3) if ev_coc_up else None,
        }
        for k, v in segs.items():
            if v is not None and v >= 0.0:
                tx_stage_durs[k].append(v)
        tx_rows.append({"tx": tx, "addr": addr, "t0": round(t0, 2), "t7": round(t7, 2), **segs})

    stages_summary = {k: dist_stats(v) for k, v in sorted(tx_stage_durs.items())}

    # Routing consistency table from flit.csv
    routing_by_addr: Dict[str, collections.Counter] = collections.defaultdict(collections.Counter)
    dev_in_cnt = 0
    if flit_path.is_file():
        with flit_path.open("r", encoding="utf-8", newline="") as f:
            for r in csv.DictReader(f):
                if r.get("kind") != "DEV_IN":
                    continue
                dev_in_cnt += 1
                addr = (r.get("addr") or "").lower()
                if not addr or addr == "0x0":
                    continue
                ch = (r.get("channel") or "").upper()
                ha_id = r.get("ha_id", "")
                part_id = r.get("partition_id", "")
                die = r.get("die", "")
                if ch in ("REQ", "SNP") and ha_id:
                    routing_by_addr[addr][(int(die), ch, ha_id, part_id)] += 1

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
            for r in csv.DictReader(f):
                hop_count += 1
                die = int(r.get("die", "0"))
                tier = "bot" if die in (0, 7) else "top"
                hop_by_tier[f"{tier}/{(r.get('channel') or '').lower()}"] += 1

    # Highlight slowest / earliest sample transactions for visibility
    tx_rows.sort(key=lambda x: (-x["e2e_ns"], x["t0"]))
    sample_slow = tx_rows[:min(top_n_divs, len(tx_rows))]

    counters = {
        "simulatedNs": stats.get("simulatedNs", 0.0),
        "drained": int(stats.get("drained", 0.0)),
        "inFlightAtEnd": int(stats.get("inFlightAtEnd", 0.0)),
        "leakedFlits": int(stats.get("leakedFlits", 0.0)),
        "stimInjected": int(stats.get("stimInjected", 0.0)),
        "stimResponses": int(stats.get("stimResponses", 0.0)),
        "cocReadsIn": int(stats.get("cocReadsIn", 0.0)),
        "cocReadsOut": int(stats.get("cocReadsOut", 0.0)),
        "cocCoalesceSucc": int(stats.get("cocCoalesceSucc", 0.0)),
        "cocCoalesceFail": int(stats.get("cocCoalesceFail", 0.0)),
        "haReadsIn": int(stats.get("haReadsIn", 0.0)),
        "haTagHit": int(stats.get("haTagHit", 0.0)),
        "haTagMiss": int(stats.get("haTagMiss", 0.0)),
        "haHbmRdReqs": int(stats.get("haHbmRdReqs", 0.0)),
        "haHbmRowHit": int(stats.get("haHbmRowHit", 0.0)),
        "haHbmRowMiss": int(stats.get("haHbmRowMiss", 0.0)),
        "haHbmRowConflict": int(stats.get("haHbmRowConflict", 0.0)),
        "dio3dTransactions": int(stats.get("dio3dTransactions", 0.0)),
        "dio3dFlitsIn_REQ": int(stats.get("dio3dFlitsIn_REQ", 0.0)),
        "dio3dFlitsIn_SNP": int(stats.get("dio3dFlitsIn_SNP", 0.0)),
        "dio3dFlitsIn_DAT": int(stats.get("dio3dFlitsIn_DAT", 0.0)),
        "dio3dCbusyMarks": int(stats.get("dio3dCbusyMarks", 0.0)),
        "sllcTransactions": int(stats.get("sllcTransactions", 0.0)),
        "ringHops": hop_count,
    }

    return {
        "counters": counters,
        "stages": stages_summary,
        "stage_event_counts": dict(stage_counts),
        "routing": routing_summary,
        "hops_by_tier": dict(hop_by_tier),
        "l2_tag_events": dict(l2_tags),
        "slowest_samples": sample_slow,
    }


def _sniffer_esl(log_dir: Path) -> dict:
    """Scan internal ESL log directory for HA, Ring, COC, 3DIO, HBM metrics."""
    ha_addr_ch = collections.defaultdict(collections.Counter)
    ha_req_cnt = 0
    ha_rsp_cnt = 0
    l2_hit = 0
    l2_miss = 0
    dram_cmds = collections.Counter()
    ring_hops = 0
    cbusy_counts = collections.Counter()
    file_kinds = collections.Counter()

    for p in sorted(log_dir.rglob("*")):
        if not p.is_file() or p.stat().st_size == 0:
            continue
        name = p.name.lower()
        text = p.read_text(encoding="utf-8", errors="replace")
        head = text[:4096]
        if "ManyRing_" in head and ("sendFlit" in head or "pushFlitToIn" in head):
            file_kinds["ring_debug"] += 1
            ring_hops += len(re.findall(r"sendFlit to direction", text))
        elif "recvChiFlit" in head or "TOP RXREQ" in head or "DDR_INTF" in head or "ha" in name:
            file_kinds["ha_debug"] += 1
            for line in text.splitlines():
                if "TOP RXREQ" in line or "TOP RXSNP" in line:
                    ha_req_cnt += 1
                    ad = RE_ADDR.search(line)
                    tg = RE_TGT.search(line)
                    ch = RE_CH_BRACKET.search(line)
                    if ad and tg and ch:
                        ha_addr_ch[ad.group(1).lower()][(ch.group(1).upper(), tg.group(1).lower())] += 1
                elif "TOP TXDAT" in line or "TOP TXRSP" in line:
                    ha_rsp_cnt += 1
                m_l2 = RE_SET_TAG.search(line)
                if m_l2:
                    if m_l2.group(2) == "1":
                        l2_hit += 1
                    else:
                        l2_miss += 1
                if "DDR_INTF" in line:
                    cm = RE_DRAM_CMD.search(line)
                    if cm:
                        dram_cmds[cm.group(1)] += 1
        elif "3dio" in name or "cbusy" in head.lower():
            file_kinds["dio3d"] += 1
            for m_cb in RE_CBUSY.finditer(text):
                cbusy_counts[m_cb.group(1)] += 1
        elif "coalesce" in name or "coc" in name:
            file_kinds["coc"] += 1
        else:
            file_kinds["other"] += 1

    # Also parse RingPerf CSVs if present
    ring_perf_rows = 0
    ring_ejt_fail = 0
    for p in sorted(log_dir.rglob("*.csv")):
        try:
            with p.open("r", encoding="utf-8", newline="") as f:
                rdr = csv.DictReader(f)
                cols = set(rdr.fieldnames or [])
                if "UPOutFail" in cols or "DNOutFail" in cols:
                    file_kinds["ring_perf_csv"] += 1
                    for r in rdr:
                        ring_perf_rows += 1
                        ring_ejt_fail += int(float(r.get("UPOutFail", 0) or 0))
                        ring_ejt_fail += int(float(r.get("DNOutFail", 0) or 0))
        except Exception:
            pass

    return {
        "file_kinds": dict(file_kinds),
        "ha_req_cnt": ha_req_cnt,
        "ha_rsp_cnt": ha_rsp_cnt,
        "ha_addr_ch": {a: {f"{c}:{t}": n for (c, t), n in cnt.items()} for a, cnt in sorted(ha_addr_ch.items())},
        "l2_hit": l2_hit,
        "l2_miss": l2_miss,
        "dram_cmds": dict(dram_cmds),
        "ring_hops": ring_hops,
        "ring_perf_rows": ring_perf_rows,
        "ring_ejt_fail": ring_ejt_fail,
        "cbusy_counts": dict(cbusy_counts),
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
    txt = json.dumps(trimmed, ensure_ascii=False, indent=1) + "\n"
    if len(txt.encode("utf-8")) <= max_bytes:
        return txt
    trimmed.pop("slowest_samples", None)
    return json.dumps(trimmed, ensure_ascii=False) + "\n"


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
    ap.add_argument("--out-dir", type=Path, required=True, help="output directory")
    args = ap.parse_args(argv)

    args.out_dir.mkdir(parents=True, exist_ok=True)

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

    if not args.moon or not args.esl_logs:
        ap.error("provide either --moon-only, (--ref-summary & --ext-summary), or (--moon & --esl-logs)")

    moon = summarize_moon(args.moon)
    esl = _sniffer_esl(args.esl_logs)

    # Pair observable counters & HA address/channel mapping against internal ESL logs.
    m_ctr = moon["counters"]
    route_cmp = []
    for addr, rlist in sorted(moon["routing"].items()):
        m_ch = rlist[0]["ch"] if rlist else "NA"
        e_map = esl["ha_addr_ch"].get(addr, {})
        e_chs = sorted({k.split(":")[0] for k in e_map})
        route_cmp.append({"addr": addr, "moon_ch": m_ch, "esl_ch": e_chs, "match": (not e_chs) or (m_ch in e_chs)})

    paired = {
        "case": args.case,
        "moon": moon,
        "esl_summary": {k: v for k, v in esl.items() if k != "ha_addr_ch"},
        "routing_channel_check": route_cmp,
        "counter_pair": {
            "moon_ring_hops": m_ctr["ringHops"],
            "esl_ring_hops": esl["ring_hops"],
            "moon_ha_reads": m_ctr["haReadsIn"],
            "esl_ha_req_logs": esl["ha_req_cnt"],
            "moon_l2_hit": m_ctr["haTagHit"],
            "moon_l2_miss": m_ctr["haTagMiss"],
            "esl_l2_hit": esl["l2_hit"],
            "esl_l2_miss": esl["l2_miss"],
            "moon_hbm_rd": m_ctr["haHbmRdReqs"],
            "esl_dram_cmds": esl["dram_cmds"],
            "esl_ring_ejt_fail": esl["ring_ejt_fail"],
        },
    }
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
    md.extend([
        "",
        "## Cross-Simulator Counters",
        "",
        f"- Moon ring hops: {m_ctr['ringHops']} vs ESL ring hops: {esl['ring_hops']}",
        f"- Moon HA reads: {m_ctr['haReadsIn']} vs ESL HA reqs seen: {esl['ha_req_cnt']}",
        f"- Moon L2 hit/miss: {m_ctr['haTagHit']}/{m_ctr['haTagMiss']} vs ESL L2 hit/miss: {esl['l2_hit']}/{esl['l2_miss']}",
        f"- Moon E2E mean/p95 (ns): {moon['stages'].get('e2e_ns', {}).get('mean', 0)} / {moon['stages'].get('e2e_ns', {}).get('p95', 0)}",
        "",
        _render_moon_md(moon, args.case),
    ])
    mp.write_text("\n".join(md) + "\n", encoding="utf-8")
    _enforce_export((jp, mp))
    print(f"[OK] paired diff written -> {args.out_dir}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
