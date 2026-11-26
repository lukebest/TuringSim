#!/usr/bin/env python3
"""Aggregate MoonSim flit.csv, pkg.csv, exc.csv into ESL report.json + report.md schema."""

import argparse
import collections
import gzip
import json
import math
import os
import sys
from typing import Dict, List, Optional, Tuple


DEVTYPE_NAMES = {
    2: "SLLC_D2D",
    4: "RBRG",
    7: "T_3DIO",
    8: "AIC",
    9: "COC",
    10: "HA",
    11: "STARS",
}


def pct(sorted_vals: List[float], p: float) -> float:
    if not sorted_vals:
        return 0.0
    n = len(sorted_vals)
    if n == 1:
        return float(sorted_vals[0])
    pos = (p / 100.0) * (n - 1)
    lo = int(math.floor(pos))
    hi = int(math.ceil(pos))
    if lo == hi:
        return float(sorted_vals[lo])
    frac = pos - lo
    return float(sorted_vals[lo] * (1.0 - frac) + sorted_vals[hi] * frac)


def summarize(vals: List[float]) -> Dict[str, float]:
    if not vals:
        return {"n": 0, "sum": 0.0, "mean": 0.0, "p50": 0.0, "p95": 0.0, "p99": 0.0, "max": 0.0}
    s = sorted(vals)
    total = float(sum(s))
    n = len(s)
    return {
        "n": n,
        "sum": total,
        "mean": total / n,
        "p50": pct(s, 50.0),
        "p95": pct(s, 95.0),
        "p99": pct(s, 99.0),
        "max": float(s[-1]),
    }


def open_text(path: str):
    if path.endswith(".gz"):
        return gzip.open(path, "rt", encoding="utf-8")
    return open(path, "r", encoding="utf-8", buffering=1 << 20)


def parse_window(win_str: Optional[str]) -> Tuple[Optional[float], Optional[float]]:
    if not win_str:
        return None, None
    a, b = win_str.split(":", 1)
    return float(a), float(b)


def process_flit_csv(
    path: str,
    win_start: Optional[float],
    win_end: Optional[float],
) -> Tuple[dict, dict, dict, dict, dict]:
    # DEV_IN accumulators
    dev_total = 0
    dev_t0 = float("inf")
    dev_t1 = float("-inf")
    by_channel: Dict[str, int] = collections.Counter()
    by_channel_span: Dict[str, List[float]] = {}  # ch -> [n, t0, t1]
    opcodes: Dict[str, int] = collections.Counter()
    addr_hi_36: Dict[str, int] = collections.Counter()
    sources = set()
    targets = set()
    active_dies = set()
    die_ch_bytes: Dict[Tuple[int, str], int] = collections.Counter()
    ring_ch_bytes: Dict[Tuple[int, int, str], int] = collections.Counter()
    bridge_bytes: Dict[Tuple[int, str, str], int] = collections.Counter()
    bridge_fanin: Dict[str, set] = collections.defaultdict(set)

    # AIC drain (per srcid on REQ DEV_IN)
    src_req: Dict[int, List[float]] = {}  # src -> [flits, bytes, t0, t1]
    req_total_flits = 0
    req_total_bytes = 0

    # Routing tuples (REQ DEV_IN)
    routing_counts: Dict[Tuple, int] = collections.Counter()
    routing_errors = 0

    # Ring-side events + hop latencies
    ring_events = 0
    ring_t0 = float("inf")
    ring_t1 = float("-inf")
    ring_rows_cnt: Dict[Tuple[int, int, str, str], int] = collections.Counter()
    buckets_cnt: Dict[int, int] = collections.Counter()
    dev_in_ts: Dict[int, Tuple[float, str]] = {}
    hop_lat: Dict[str, List[float]] = collections.defaultdict(list)
    matched = 0

    with open_text(path) as f:
        header = f.readline()
        if not header:
            raise RuntimeError(f"Empty flit CSV: {path}")
        for line in f:
            parts = line.rstrip("\n").split(",")
            if len(parts) < 13:
                continue
            t = float(parts[0])
            if win_start is not None and t < win_start:
                continue
            if win_end is not None and t > win_end:
                continue
            die = int(parts[1])
            ring = int(parts[2])
            ch = parts[3]
            kind = parts[4]
            flitid = int(parts[10])

            if kind == "DEV_IN":
                op = parts[5]
                sz = int(parts[6])
                srcid = int(parts[7])
                tgtid = int(parts[8])
                addr = int(parts[11], 16) if parts[11] else 0
                bridge = parts[12]

                dev_total += 1
                if t < dev_t0:
                    dev_t0 = t
                if t > dev_t1:
                    dev_t1 = t
                by_channel[ch] += 1
                sp = by_channel_span.get(ch)
                if sp is None:
                    by_channel_span[ch] = [1, t, t]
                else:
                    sp[0] += 1
                    if t < sp[1]:
                        sp[1] = t
                    if t > sp[2]:
                        sp[2] = t
                opcodes[op] += 1
                hi36 = f"0x{(addr >> 36) & 0xfff:x}"
                addr_hi_36[hi36] += 1
                sources.add(srcid)
                targets.add(tgtid)
                active_dies.add(die)

                if ch in ("req", "snp"):
                    die_ch_bytes[(die, ch)] += sz
                    ring_ch_bytes[(die, ring, ch)] += sz
                    bridge_bytes[(die, ch, bridge)] += sz
                if ch == "req":
                    bridge_fanin[bridge].add((tgtid, addr >> 32))
                    req_total_flits += 1
                    req_total_bytes += sz
                    sr = src_req.get(srcid)
                    if sr is None:
                        src_req[srcid] = [1, sz, t, t]
                    else:
                        sr[0] += 1
                        sr[1] += sz
                        if t < sr[2]:
                            sr[2] = t
                        if t > sr[3]:
                            sr[3] = t
                    if len(parts) >= 22 and parts[13] != "":
                        key = (
                            srcid,
                            bridge,
                            int(parts[13]),  # ha_id
                            int(parts[14]),  # ha_pipe_id
                            int(parts[15]),  # partition_id
                            int(parts[16]),  # cob_super_pipe_id
                            int(parts[17]),  # cob_ring_port_idx
                            int(parts[18]),  # coc_local_set_id
                            int(parts[19]),  # hha_bank
                            int(parts[20]),  # l3t_cq_id
                            int(parts[21]),  # io_port_id
                        )
                        routing_counts[key] += 1
                    else:
                        routing_errors += 1

                if flitid > 0:
                    dev_in_ts[flitid] = (t, ch)
            else:
                ring_events += 1
                if t < ring_t0:
                    ring_t0 = t
                if t > ring_t1:
                    ring_t1 = t
                ring_rows_cnt[(die, ring, ch, kind)] += 1
                buckets_cnt[int(t // 100.0) * 100] += 1
                if flitid > 0:
                    inj = dev_in_ts.pop(flitid, None)
                    if inj is not None:
                        matched += 1
                        dt = t - inj[0]
                        if dt < 0.0:
                            dt = 0.0
                        hop_lat[f"{inj[1]}/{kind}"].append(dt)

    if dev_total == 0:
        dev_t0 = dev_t1 = 0.0
    span_ns = max(0.0, dev_t1 - dev_t0)
    if win_start is not None and win_end is not None and span_ns > 0.0:
        # Use observed span (matching ESL report.json.gz where span_ns = t1 - t0)
        pass
    denom = span_ns if span_ns > 0.0 else 1.0

    # Ensure rsp/dat 0-byte entries exist for every active die (ESL report quirk)
    for d in sorted(active_dies):
        for ch in ("rsp", "dat"):
            die_ch_bytes.setdefault((d, ch), 0)

    die_bytes_list = [
        {"key": f"die{d}/{ch}", "bytes": b, "GBps": b / denom}
        for (d, ch), b in die_ch_bytes.items()
    ]
    die_bytes_list.sort(key=lambda x: (-x["bytes"], x["key"]))

    ring_bytes_list = [
        {"key": f"die{d}/ring{r}/{ch}", "bytes": b, "GBps": b / denom}
        for (d, r, ch), b in ring_ch_bytes.items()
    ]
    ring_bytes_list.sort(key=lambda x: (-x["bytes"], x["key"]))

    bridge_bytes_list = [
        {"key": f"die{d}/{ch}/{br}", "bytes": b, "GBps": b / denom}
        for (d, ch, br), b in bridge_bytes.items()
    ]
    bridge_bytes_list.sort(key=lambda x: (-x["bytes"], x["key"]))

    fanin_items = sorted(((b, len(s)) for b, s in bridge_fanin.items()), key=lambda x: (-x[1], x[0]))
    fanin_dict = {
        "bridges": len(fanin_items),
        "max_src_per_bridge": fanin_items[0][1] if fanin_items else 0,
        "top": [[b, c] for b, c in fanin_items[:10]],
    }

    dev_dict = {
        "total": dev_total,
        "span_ns": span_ns,
        "sources": len(sources),
        "targets": len(targets),
        "by_channel": {ch: by_channel.get(ch, 0) for ch in ("req", "rsp", "snp", "dat")},
        "by_channel_span": {
            ch: {"n": int(v[0]), "t0": v[1], "t1": v[2]}
            for ch, v in sorted(by_channel_span.items())
        },
        "opcodes": {k: v for k, v in sorted(opcodes.items(), key=lambda kv: -kv[1])},
        "addr_hi_36": {k: v for k, v in sorted(addr_hi_36.items())},
        "bridge_fanin": fanin_dict,
        "die_bytes_per_ns": die_bytes_list,
        "ring_bytes_per_ns": ring_bytes_list,
        "bridge_bytes_per_ns": bridge_bytes_list[:200],
    }

    # aic_drain
    src_rows = []
    spans = []
    for srcid, (fl, bt, st0, st1) in src_req.items():
        sp = max(0.0, st1 - st0)
        spans.append(sp)
        src_rows.append(
            {
                "src": srcid,
                "flits": int(fl),
                "bytes": int(bt),
                "t0": st0,
                "t1": st1,
                "span_ns": sp,
                "bytes_per_ns": (bt / sp) if sp > 0.0 else 0.0,
            }
        )
    src_rows.sort(key=lambda r: (-r["bytes"], r["src"]))
    aic_drain_dict = {
        "sources": len(src_rows),
        "total_flits": req_total_flits,
        "total_bytes": req_total_bytes,
        "span": summarize(spans),
        "rows": src_rows[:10],
    }

    # routing
    routing_rows = [
        {
            "src": k[0],
            "bridge": k[1],
            "ha_id": k[2],
            "ha_pipe_id": k[3],
            "partition_id": k[4],
            "cob_super_pipe_id": k[5],
            "cob_ring_port_idx": k[6],
            "coc_local_set_id": k[7],
            "hha_bank": k[8],
            "l3t_cq_id": k[9],
            "io_port_id": k[10],
            "flits": cnt,
        }
        for k, cnt in routing_counts.items()
    ]
    routing_rows.sort(key=lambda r: (-r["flits"], r["src"], r["bridge"]))
    routing_dict = {
        "errors": routing_errors,
        "pairs": len(routing_rows),
        "rows": routing_rows,
    }

    # hops + full
    if ring_events == 0:
        ring_t0 = ring_t1 = 0.0
    ring_span = max(0.0, ring_t1 - ring_t0)
    rdenom = ring_span if ring_span > 0.0 else 1.0
    ring_rows_list = [
        {
            "die": d,
            "ring": r,
            "channel": ch,
            "kind": k,
            "events": cnt,
            "events_per_ns": cnt / rdenom,
        }
        for (d, r, ch, k), cnt in ring_rows_cnt.items()
    ]
    ring_rows_list.sort(key=lambda x: (-x["events"], x["die"], x["ring"], x["channel"], x["kind"]))

    buckets_list = [{"t0_ns": t0, "events": cnt} for t0, cnt in sorted(buckets_cnt.items())]
    hops_dict = {
        "events": ring_events,
        "injections": dev_total,
        "matched": matched,
        "span": {"n": ring_events, "t0": ring_t0, "t1": ring_t1},
        "hops": {k: summarize(v) for k, v in sorted(hop_lat.items())},
        "ring_rows": ring_rows_list,
        "buckets": buckets_list,
    }
    full_dict = {"n": ring_events, "t0": ring_t0, "t1": ring_t1}
    return dev_dict, aic_drain_dict, routing_dict, hops_dict, full_dict


def process_pkg_csv(path: str, win_start: Optional[float], win_end: Optional[float]) -> dict:
    n = 0
    t0 = float("inf")
    t1 = float("-inf")
    with open_text(path) as f:
        f.readline()
        for line in f:
            idx = line.find(",")
            if idx <= 0:
                continue
            t = float(line[:idx])
            if win_start is not None and t < win_start:
                continue
            if win_end is not None and t > win_end:
                continue
            n += 1
            if t < t0:
                t0 = t
            if t > t1:
                t1 = t
    if n == 0:
        t0 = t1 = 0.0
    return {"n": n, "t0": t0, "t1": t1}


def process_exc_csv(path: str, win_start: Optional[float], win_end: Optional[float]) -> dict:
    total = 0
    t0 = float("inf")
    t1 = float("-inf")
    by_dt: Dict[str, int] = collections.Counter()
    bytes_dt: Dict[str, int] = collections.Counter()
    fanout_sets: Dict[Tuple[int, int], int] = {}  # (srcid, txnid) -> bitmask of devtypes

    with open_text(path) as f:
        f.readline()
        for line in f:
            parts = line.rstrip("\n").split(",")
            if len(parts) < 7:
                continue
            t = float(parts[0])
            if win_start is not None and t < win_start:
                continue
            if win_end is not None and t > win_end:
                continue
            dt = int(parts[1])
            srcid = int(parts[4])
            txnid = int(parts[5])
            sz = int(parts[6])

            name = DEVTYPE_NAMES.get(dt, f"DEV_{dt}")
            total += 1
            if t < t0:
                t0 = t
            if t > t1:
                t1 = t
            by_dt[name] += 1
            bytes_dt[name] += sz
            key = (srcid, txnid)
            fanout_sets[key] = fanout_sets.get(key, 0) | (1 << dt)

    if total == 0:
        t0 = t1 = 0.0
    span_ns = max(0.0, t1 - t0)
    denom = span_ns if span_ns > 0.0 else 1.0
    fanout_vals = [float(mask.bit_count()) for mask in fanout_sets.values()]
    return {
        "total": total,
        "span_ns": span_ns,
        "by_devtype": dict(sorted(by_dt.items())),
        "bytes_per_devtype_ns": {k: bytes_dt.get(k, 0) / denom for k in sorted(by_dt.keys())},
        "fanout_per_txn": summarize(fanout_vals),
    }


def render_markdown(report: dict, args: argparse.Namespace) -> str:
    dev = report["dev"]
    exc = report["exc"]
    aic = report["aic_drain"]
    rt = report["routing"]
    hops = report["hops"]

    lines = [
        "# af01 MoonSim flit-trace report",
        "",
        "Generated by `noc-simulator/tools/trace_perf.py`.",
        "",
        "## Inputs",
        "",
        f"- `dev`: `{args.dev}`",
        f"- `pkt`: `{args.pkt}`",
        f"- `exc`: `{args.exc}`",
        f"- `full`: `{args.full}`",
        "",
        "## Device injection (DEV_IN)",
        "",
        f"- flits: {dev['total']}, span: {dev['span_ns']:.3f} ns, targets: {dev['targets']}, sources: {dev['sources']}",
        "",
        "| channel | DEV_IN flits | first ns | last ns |",
        "| --- | ---: | ---: | ---: |",
    ]
    for ch in ("req", "rsp", "snp", "dat"):
        sp = dev["by_channel_span"].get(ch, {"n": 0, "t0": 0.0, "t1": 0.0})
        lines.append(f"| {ch} | {sp['n']} | {sp['t0']:.2f} | {sp['t1']:.2f} |")

    top_ops = ", ".join(f"{k}={v}" for k, v in list(dev["opcodes"].items())[:15])
    hi36 = ", ".join(f"{k}={v}" for k, v in dev["addr_hi_36"].items())
    fi = dev["bridge_fanin"]
    lines += [
        "",
        f"- opcode histogram (top): {top_ops}",
        f"- address bits [47:36]: {hi36}",
        f"- bridge fan-in: {fi['bridges']} REQ bridges, max upstream (tgtid, addr[63:32]) tuples per bridge = {fi['max_src_per_bridge']}",
        "",
        "| die/channel | bytes | GB/s (bytes/ns) |",
        "| --- | ---: | ---: |",
    ]
    for item in dev["die_bytes_per_ns"]:
        if item["bytes"] > 0:
            lines.append(f"| {item['key']} | {item['bytes']} | {item['GBps']:.3f} |")

    lines += [
        "",
        "## Device excitation (EXC)",
        "",
        f"- rows: {exc['total']}, span: {exc['span_ns']:.3f} ns",
        f"- fanout per (srcid, txnid): p50={exc['fanout_per_txn']['p50']:.1f}, "
        f"p95={exc['fanout_per_txn']['p95']:.1f}, max={int(exc['fanout_per_txn']['max'])} devTypes",
        "",
        "| devType | flits | bytes/ns |",
        "| --- | ---: | ---: |",
    ]
    name_to_id = {v: k for k, v in DEVTYPE_NAMES.items()}
    for name, cnt in sorted(exc["by_devtype"].items(), key=lambda kv: name_to_id.get(kv[0], 99)):
        dt_id = name_to_id.get(name, -1)
        bpns = exc["bytes_per_devtype_ns"].get(name, 0.0)
        lines.append(f"| {name} ({dt_id}) | {cnt} | {bpns:.3f} |")

    lines += [
        "",
        "## REQ activity per source",
        "",
        f"- source ids: {aic['sources']}, REQ flits: {aic['total_flits']}, bytes: {aic['total_bytes']} ({aic['total_bytes'] / 1e6:.1f} MB)",
        f"- per-source active span (ns): p50={aic['span']['p50']:.3f}, p95={aic['span']['p95']:.3f}, max={aic['span']['max']:.3f}",
        "",
        "| srcid | REQ flits | bytes | first ns | last ns | span ns | bytes/ns |",
        "| ---: | ---: | ---: | ---: | ---: | ---: | ---: |",
    ]
    for r in aic["rows"]:
        lines.append(
            f"| {r['src']} | {r['flits']} | {r['bytes']} | {r['t0']:.2f} | {r['t1']:.2f} | {r['span_ns']:.2f} | {r['bytes_per_ns']:.4f} |"
        )

    lines += [
        "",
        "## DEV_IN routing (model rules)",
        "",
        f"- distinct (source, bridge, route) tuples: {rt['pairs']}; undecodable: {rt['errors']}",
        "",
        "| srcid | bridge | ha | pipe | part | super | ringPort | cocSet | hhaBank | io | cq | flits |",
        "| ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |",
    ]
    for r in rt["rows"][: args.routing_limit]:
        lines.append(
            f"| {r['src']} | {r['bridge']} | {r['ha_id']} | {r['ha_pipe_id']} | {r['partition_id']} | "
            f"{r['cob_super_pipe_id']} | {r['cob_ring_port_idx']} | {r['coc_local_set_id']} | "
            f"{r['hha_bank']} | {r['io_port_id']} | {r['l3t_cq_id']} | {r['flits']} |"
        )

    fields = [
        "ha_id",
        "ha_pipe_id",
        "partition_id",
        "cob_super_pipe_id",
        "cob_ring_port_idx",
        "io_port_id",
        "coc_local_set_id",
        "hha_bank",
        "l3t_cq_id",
    ]
    lines += [
        "",
        "Distinct values over all REQ flits (model rules):",
        "",
        "| field | distinct | min | max |",
        "| --- | ---: | ---: | ---: |",
    ]
    for f in fields:
        vals = {r[f] for r in rt["rows"]}
        if vals:
            lines.append(f"| {f} | {len(vals)} | {min(vals)} | {max(vals)} |")
        else:
            lines.append(f"| {f} | 0 | - | - |")

    pct_matched = (100.0 * hops["matched"] / hops["injections"]) if hops["injections"] else 0.0
    lines += [
        "",
        "## Per-hop latency",
        "",
        f"- ring-side events: {hops['events']} in [{hops['span']['t0']:.2f}, {hops['span']['t1']:.2f}] ns",
        f"- injections joined to a ring event: {hops['matched']} of {hops['injections']} ({pct_matched:.1f}%)",
        "",
        "| channel/first event | n | mean | p50 | p95 | p99 | max |",
        "| --- | ---: | ---: | ---: | ---: | ---: | ---: |",
    ]
    for k, st in hops["hops"].items():
        lines.append(
            f"| {k} | {st['n']} | {st['mean']:.3f} | {st['p50']:.3f} | {st['p95']:.3f} | {st['p99']:.3f} | {st['max']:.3f} |"
        )

    lines += [
        "",
        "Ring-side event throughput (top 30).",
        "",
        "| die | ring | channel | kind | events | events/ns |",
        "| ---: | ---: | --- | --- | ---: | ---: |",
    ]
    for r in hops["ring_rows"][:30]:
        lines.append(
            f"| {r['die']} | {r['ring']} | {r['channel']} | {r['kind']} | {r['events']} | {r['events_per_ns']:.4f} |"
        )

    bks = hops["buckets"]
    if bks:
        peak = max(bks, key=lambda b: b["events"])
        first_s = ", ".join(f"{b['t0_ns']}={b['events']}" for b in bks[:10])
        last_s = ", ".join(f"{b['t0_ns']}={b['events']}" for b in bks[-10:])
        lines += [
            "",
            f"- 100 ns buckets with traffic: {len(bks)}; first={bks[0]['t0_ns']} ns, last={bks[-1]['t0_ns']} ns; "
            f"peak={peak['events']} events at {peak['t0_ns']} ns",
            f"- first buckets (t0_ns=events): {first_s}",
            f"- last buckets  (t0_ns=events): {last_s}",
        ]
    return "\n".join(lines) + "\n"


def main() -> int:
    ap = argparse.ArgumentParser(description="Generate ESL-compatible report.json and report.md from MoonSim trace CSVs.")
    ap.add_argument("--dev", required=True, help="flit.csv path")
    ap.add_argument("--pkt", required=True, help="pkg.csv path")
    ap.add_argument("--exc", required=True, help="exc.csv path")
    ap.add_argument("--full", required=True, help="flit.csv path (ring-side events)")
    ap.add_argument("--window", default=None, help="optional window 't0:t1' in ns")
    ap.add_argument("--routing-limit", type=int, default=10)
    ap.add_argument("--out", required=True, help="output report.md")
    ap.add_argument("--json", required=True, help="output report.json or report.json.gz")
    args = ap.parse_args()

    w0, w1 = parse_window(args.window)
    dev, aic_drain, routing, hops, full = process_flit_csv(args.dev, w0, w1)
    pkt = process_pkg_csv(args.pkt, w0, w1)
    exc = process_exc_csv(args.exc, w0, w1)

    win_out = [
        w0 if w0 is not None else pkt["t0"],
        w1 if w1 is not None else pkt["t1"],
    ]
    report = {
        "command": " ".join(sys.argv),
        "window": win_out,
        "dev": dev,
        "pkt": pkt,
        "exc": exc,
        "aic_drain": aic_drain,
        "routing": routing,
        "hops": hops,
        "full": full,
    }

    os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
    with open(args.out, "w", encoding="utf-8") as f:
        f.write(render_markdown(report, args))

    os.makedirs(os.path.dirname(os.path.abspath(args.json)), exist_ok=True)
    if args.json.endswith(".gz"):
        with gzip.open(args.json, "wt", encoding="utf-8") as f:
            json.dump(report, f)
    else:
        with open(args.json, "w", encoding="utf-8") as f:
            json.dump(report, f)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
