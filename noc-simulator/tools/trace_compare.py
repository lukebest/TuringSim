#!/usr/bin/env python3
"""Compare MoonSim report.json against ESL reference report.json.gz with Core (loose) and NI (strict) tiers."""

import argparse
import collections
import gzip
import json
import os
from typing import Any, Dict, List, Tuple


def load_json(path: str) -> dict:
    if path.endswith(".gz"):
        with gzip.open(path, "rt", encoding="utf-8") as f:
            return json.load(f)
    with open(path, "r", encoding="utf-8") as f:
        return json.load(f)


def rel_err(mine: float, ref: float) -> float:
    if ref == 0.0:
        return 0.0 if mine == 0.0 else float("inf")
    return abs(mine - ref) / abs(ref)


def routing_field_stats(report: dict) -> Dict[str, Dict[int, int]]:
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
    out: Dict[str, Dict[int, int]] = {f: collections.Counter() for f in fields}
    for r in report.get("routing", {}).get("rows", []):
        fl = int(r.get("flits", 0))
        for f in fields:
            out[f][int(r[f])] += fl
    return out


def die_req_snp_shares(report: dict) -> Dict[str, float]:
    items = report.get("dev", {}).get("die_bytes_per_ns", [])
    total = sum(x["bytes"] for x in items if x["bytes"] > 0)
    if total <= 0:
        return {}
    return {x["key"]: x["bytes"] / total for x in items if x["bytes"] > 0}


def ring_row_shares(report: dict) -> Dict[str, float]:
    rows = report.get("hops", {}).get("ring_rows", [])
    total = sum(r["events"] for r in rows)
    if total <= 0:
        return {}
    agg: Dict[str, int] = collections.Counter()
    for r in rows:
        tier = "bot" if r["die"] in (0, 7) else "top"
        agg[f"{tier}/{r['channel']}/{r['kind']}"] += r["events"]
    return {k: v / total for k, v in agg.items()}


def compare(ref: dict, mine: dict) -> Tuple[List[dict], List[dict]]:
    core_checks: List[dict] = []
    ni_checks: List[dict] = []

    def add(bucket: List[dict], name: str, ref_val: Any, mine_val: Any, tol_desc: str, passed: bool, note: str = ""):
        bucket.append(
            {
                "name": name,
                "ref": ref_val,
                "mine": mine_val,
                "tol": tol_desc,
                "pass": passed,
                "note": note,
            }
        )

    # =========================================================================
    # CORE TIER (LOOSE: +-30%)
    # =========================================================================
    r_aic = ref["aic_drain"]
    m_aic = mine["aic_drain"]
    r_top_rate = (
        sum(r["bytes_per_ns"] for r in r_aic["rows"]) / len(r_aic["rows"]) if r_aic["rows"] else 0.0
    )
    m_top_rate = (
        sum(r["bytes_per_ns"] for r in m_aic["rows"]) / len(m_aic["rows"]) if m_aic["rows"] else 0.0
    )
    add(
        core_checks,
        "aic_top10_bytes_per_ns",
        f"{r_top_rate:.2f}",
        f"{m_top_rate:.2f}",
        "+-30%",
        rel_err(m_top_rate, r_top_rate) <= 0.30,
        f"err={rel_err(m_top_rate, r_top_rate)*100:.1f}%",
    )

    for stat in ("p50", "p95"):
        rv = float(r_aic["span"][stat])
        mv = float(m_aic["span"][stat])
        add(
            core_checks,
            f"aic_span_{stat}_ns",
            f"{rv:.1f}",
            f"{mv:.1f}",
            "+-30%",
            rel_err(mv, rv) <= 0.30,
            f"err={rel_err(mv, rv)*100:.1f}%",
        )

    # Wave start times (top-10 sources: min t0 = wave1, max t0 = wave2)
    r_t0s = [r["t0"] for r in r_aic["rows"]]
    m_t0s = [r["t0"] for r in m_aic["rows"]]
    r_w1, r_w2 = (min(r_t0s), max(r_t0s)) if r_t0s else (0.0, 0.0)
    m_w1, m_w2 = (min(m_t0s), max(m_t0s)) if m_t0s else (0.0, 0.0)
    add(
        core_checks,
        "wave1_start_ns",
        f"{r_w1:.1f}",
        f"{m_w1:.1f}",
        "+-30%",
        rel_err(m_w1, r_w1) <= 0.30,
        f"err={rel_err(m_w1, r_w1)*100:.1f}%",
    )
    add(
        core_checks,
        "wave2_start_ns",
        f"{r_w2:.1f}",
        f"{m_w2:.1f}",
        "+-30%",
        rel_err(m_w2, r_w2) <= 0.30,
        f"err={rel_err(m_w2, r_w2)*100:.1f}%",
    )

    r_req_rate = r_aic["total_bytes"] / max(ref["dev"]["span_ns"], 1e-9)
    m_req_rate = m_aic["total_bytes"] / max(mine["dev"]["span_ns"], 1e-9)
    add(
        core_checks,
        "total_req_bytes_per_ns",
        f"{r_req_rate:.1f}",
        f"{m_req_rate:.1f}",
        "+-30%",
        rel_err(m_req_rate, r_req_rate) <= 0.30,
        f"err={rel_err(m_req_rate, r_req_rate)*100:.1f}%",
    )

    # =========================================================================
    # NI TIER (STRICT, NORMALIZED)
    # =========================================================================
    r_dev = ref["dev"]
    m_dev = mine["dev"]
    r_tot = max(1, r_dev["total"])
    m_tot = max(1, m_dev["total"])

    # 1. Channel mix shares (+-5%)
    for ch in ("req", "rsp", "snp", "dat"):
        rs = r_dev["by_channel"].get(ch, 0) / r_tot
        ms = m_dev["by_channel"].get(ch, 0) / m_tot
        err = rel_err(ms, rs)
        add(
            ni_checks,
            f"channel_share/{ch}",
            f"{rs*100:.2f}%",
            f"{ms*100:.2f}%",
            "+-5% rel",
            err <= 0.05,
            f"err={err*100:.1f}%",
        )

    # 2. SNP/REQ, RSP/REQ, DAT/REQ ratios (+-5%)
    r_req = max(1, r_dev["by_channel"].get("req", 0))
    m_req = max(1, m_dev["by_channel"].get("req", 0))
    for ch in ("snp", "rsp", "dat"):
        rr = r_dev["by_channel"].get(ch, 0) / r_req
        mr = m_dev["by_channel"].get(ch, 0) / m_req
        err = rel_err(mr, rr)
        add(
            ni_checks,
            f"dev_in_ratio/{ch}_per_req",
            f"{rr:.4f}",
            f"{mr:.4f}",
            "+-5% rel",
            err <= 0.05,
            f"err={err*100:.1f}%",
        )

    # 3. Opcode share (+-5% rel for every opcode >= 0.5% of total DEV_IN)
    major_ops = [op for op, cnt in r_dev["opcodes"].items() if cnt / r_tot >= 0.005]
    for op in sorted(major_ops, key=lambda x: int(x)):
        rs = r_dev["opcodes"].get(op, 0) / r_tot
        ms = m_dev["opcodes"].get(op, 0) / m_tot
        err = rel_err(ms, rs)
        add(
            ni_checks,
            f"opcode_share/{op}",
            f"{rs*100:.2f}%",
            f"{ms*100:.2f}%",
            "+-5% rel",
            err <= 0.05,
            f"err={err*100:.1f}%",
        )

    # 4. Routing field distinct sets (exact) and per-value histogram balance (+-5% L1 TVD)
    r_rf = routing_field_stats(ref)
    m_rf = routing_field_stats(mine)
    for f in r_rf:
        r_set = set(r_rf[f].keys())
        m_set = set(m_rf[f].keys())
        add(
            ni_checks,
            f"routing_set/{f}",
            f"n={len(r_set)} [{min(r_set) if r_set else '-'}..{max(r_set) if r_set else '-'}]",
            f"n={len(m_set)} [{min(m_set) if m_set else '-'}..{max(m_set) if m_set else '-'}]",
            "exact",
            r_set == m_set,
            "" if r_set == m_set else f"missing={len(r_set-m_set)} extra={len(m_set-r_set)}",
        )
        r_sum = max(1, sum(r_rf[f].values()))
        m_sum = max(1, sum(m_rf[f].values()))
        all_k = r_set | m_set
        tvd = 0.5 * sum(abs(r_rf[f].get(k, 0) / r_sum - m_rf[f].get(k, 0) / m_sum) for k in all_k)
        add(
            ni_checks,
            f"routing_hist_tvd/{f}",
            "0.00%",
            f"{tvd*100:.2f}%",
            "<=5% TVD",
            tvd <= 0.05,
            f"tvd={tvd*100:.2f}%",
        )

    # 5. Per-die REQ/SNP bytes share (+-10% rel)
    r_die = die_req_snp_shares(ref)
    m_die = die_req_snp_shares(mine)
    for k in sorted(r_die.keys()):
        rv = r_die[k]
        mv = m_die.get(k, 0.0)
        err = rel_err(mv, rv)
        add(
            ni_checks,
            f"die_bytes_share/{k}",
            f"{rv*100:.2f}%",
            f"{mv*100:.2f}%",
            "+-10% rel",
            err <= 0.10,
            f"err={err*100:.1f}%",
        )

    # 6. Ring-row events share (+-10% rel for major categories >= 0.5% of events)
    r_rr = ring_row_shares(ref)
    m_rr = ring_row_shares(mine)
    for k, rv in sorted(r_rr.items()):
        if rv < 0.005:
            continue
        mv = m_rr.get(k, 0.0)
        err = rel_err(mv, rv)
        add(
            ni_checks,
            f"ring_events_share/{k}",
            f"{rv*100:.2f}%",
            f"{mv*100:.2f}%",
            "+-10% rel",
            err <= 0.10,
            f"err={err*100:.1f}%",
        )

    # 7. EXC devType share (+-10% rel) and fanout p50/p95 (exact)
    r_exc = ref["exc"]
    m_exc = mine["exc"]
    r_etot = max(1, r_exc["total"])
    m_etot = max(1, m_exc["total"])
    for dt in ("SLLC_D2D", "RBRG", "T_3DIO", "AIC", "COC", "HA"):
        rs = r_exc["by_devtype"].get(dt, 0) / r_etot
        ms = m_exc["by_devtype"].get(dt, 0) / m_etot
        err = rel_err(ms, rs)
        add(
            ni_checks,
            f"exc_share/{dt}",
            f"{rs*100:.2f}%",
            f"{ms*100:.2f}%",
            "+-10% rel",
            err <= 0.10,
            f"err={err*100:.1f}%",
        )
    for stat in ("p50", "p95"):
        rv = float(r_exc["fanout_per_txn"][stat])
        mv = float(m_exc["fanout_per_txn"][stat])
        add(
            ni_checks,
            f"exc_fanout/{stat}",
            f"{rv:.1f}",
            f"{mv:.1f}",
            "exact",
            abs(mv - rv) < 1e-6,
            "",
        )

    # 8. Hop latency: p50 within 1 NoC cycle (0.56 ns @ 1.8 GHz), p95/p99 within +-20% (or 1 cycle if < 3 ns)
    noc_cycle_ns = 1.0 / 1.8
    r_hops = ref["hops"]["hops"]
    m_hops = mine["hops"]["hops"]
    for key in ("req/flit_in", "rsp/flit_in", "snp/flit_in", "dat/flit_in"):
        rh = r_hops.get(key)
        mh = m_hops.get(key, {"p50": 0.0, "p95": 0.0, "p99": 0.0, "n": 0})
        if not rh:
            continue
        dp50 = abs(mh["p50"] - rh["p50"])
        add(
            ni_checks,
            f"hop_lat/{key}/p50",
            f"{rh['p50']:.3f} ns",
            f"{mh['p50']:.3f} ns",
            f"<= {noc_cycle_ns:.2f} ns (1 cyc)",
            mh["n"] > 0 and dp50 <= noc_cycle_ns,
            f"delta={mh['p50']-rh['p50']:+.3f} ns",
        )
        for p in ("p95", "p99"):
            rv = rh[p]
            mv = mh[p]
            ok = mh["n"] > 0 and (rel_err(mv, rv) <= 0.20 or (rv < 3.0 and abs(mv - rv) <= noc_cycle_ns))
            add(
                ni_checks,
                f"hop_lat/{key}/{p}",
                f"{rv:.3f} ns",
                f"{mv:.3f} ns",
                "+-20% (or 1 cyc)",
                ok,
                f"err={rel_err(mv, rv)*100:.1f}%",
            )

    return core_checks, ni_checks


def render_diff(core_checks: List[dict], ni_checks: List[dict], ref_path: str, mine_path: str) -> str:
    c_pass = sum(1 for c in core_checks if c["pass"])
    n_pass = sum(1 for c in ni_checks if c["pass"])
    lines = [
        "# af01 ESL vs MoonSim Trace Comparison",
        "",
        f"- Reference: `{ref_path}`",
        f"- MoonSim: `{mine_path}`",
        f"- **Core tier (loose):** {c_pass}/{len(core_checks)} PASS",
        f"- **NI tier (strict, normalized):** {n_pass}/{len(ni_checks)} PASS",
        "",
        "## Core tier (loose tolerance)",
        "",
        "| Metric | ESL Ref | MoonSim | Tolerance | Status | Detail |",
        "| --- | ---: | ---: | --- | :---: | --- |",
    ]
    for c in core_checks:
        st = "PASS" if c["pass"] else "**FAIL**"
        lines.append(f"| `{c['name']}` | {c['ref']} | {c['mine']} | {c['tol']} | {st} | {c['note']} |")

    lines += [
        "",
        "## NI tier (strict, normalized)",
        "",
        "| Metric | ESL Ref | MoonSim | Tolerance | Status | Detail |",
        "| --- | ---: | ---: | --- | :---: | --- |",
    ]
    for c in ni_checks:
        st = "PASS" if c["pass"] else "**FAIL**"
        lines.append(f"| `{c['name']}` | {c['ref']} | {c['mine']} | {c['tol']} | {st} | {c['note']} |")

    return "\n".join(lines) + "\n"


def main() -> int:
    ap = argparse.ArgumentParser(description="Compare MoonSim trace report against ESL reference report.")
    ap.add_argument("--ref", required=True, help="ESL reference report.json[.gz]")
    ap.add_argument("--mine", required=True, help="MoonSim report.json[.gz]")
    ap.add_argument("--out", required=True, help="output diff.md")
    args = ap.parse_args()

    ref = load_json(args.ref)
    mine = load_json(args.mine)
    core_checks, ni_checks = compare(ref, mine)
    md = render_diff(core_checks, ni_checks, args.ref, args.mine)

    os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
    with open(args.out, "w", encoding="utf-8") as f:
        f.write(md)

    c_pass = sum(1 for c in core_checks if c["pass"])
    n_pass = sum(1 for c in ni_checks if c["pass"])
    print(f"Core tier: {c_pass}/{len(core_checks)} PASS | NI tier: {n_pass}/{len(ni_checks)} PASS")
    for c in core_checks + ni_checks:
        if not c["pass"]:
            print(f"  [FAIL] {c['name']}: ref={c['ref']} mine={c['mine']} ({c['note']})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
