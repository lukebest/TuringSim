#!/usr/bin/env python3
"""Theoretical performance ceiling of the 17 DV200 microbench cases.

Builds a per-stage roofline from the hardware configuration (clocks, flit
widths, bus widths, per-cycle issue rates) and the per-stage byte / request
counts measured in the deterministic `off` runs, then reports for every case
the makespan lower bound and the read / write bandwidth upper bound.

The bound assumes a perfect source-side mechanism: every stage runs at its
structural peak, there is no congestion and no head-of-line blocking, and the
two configured rate limiters (COC read TxREQ, HA TX DAT) are switched off.
Both limiters are reported separately, as is the per-core outstanding window.

Usage:
    python3 analyze_upper_bound.py [--runs DIR] [--out FILE]
"""

from __future__ import annotations

import argparse
import math
from pathlib import Path

HERE = Path(__file__).resolve().parent
DEFAULT_RUNS = HERE / "srcfc_study" / "runs" / "off_12top"
DEFAULT_OUT = HERE / "perf_upper_bound.md"

CASES = [
    "af01", "af02", "af03", "g01", "g02", "bl00", "bl01", "bl04", "b02",
    "b03", "o05", "m11", "ll17", "d07", "d08", "e06", "e07",
]

CASE_NOTE = {
    "af01": "NZ 双缓冲，256 B 读写，HBM 冷读",
    "af02": "NZ 双缓冲，128 B 读写，HBM 冷读",
    "af03": "NZ 双缓冲，64 B 读写，HBM 冷读 + 大量脏回写",
    "g01": "NZ 双缓冲，256 B 读写，L2 常驻",
    "g02": "NZ 双缓冲，128 B 读写，L2 常驻 + 部分溢出",
    "bl00": "aic_access，512 B 读，L1.5(COC) 全命中",
    "bl01": "aic_access，256 B 读，L1.5(COC) 全命中",
    "bl04": "aic_access，64 B 读，L1.5(COC) 全命中",
    "b02": "aic_access，256 B 读，L2 全命中",
    "b03": "aic_access，128 B 读，L2 全命中",
    "o05": "ND↔NZ 往返，256 B 读，L2 全命中",
    "m11": "NZ v2 切分，128 B 读，L2 全命中",
    "ll17": "NZ v2 切分，128 B 读，HBM 冷读",
    "d07": "aic_access，256 B 写，L2 吸收",
    "d08": "aic_access，256 B 写，L2 吸收（另一种分布）",
    "e06": "aic_access，256 B 写，脏行回写 HBM（240 MB 预热）",
    "e07": "aic_access，128 B 写，脏行回写 HBM",
}

# ================================================================ hardware
# Every constant below is traceable to a configuration file in the repo.

CORES = 120
DIES_TOP = 12
TOP_DIE_IDS = (1, 2, 3, 4, 5, 6, 8, 9, 10, 11, 12, 13)
BOT_DIE_IDS = (0, 7)
COCS = 96
DIO = 96
HAS = 188          # 190 home agents, haExclude=0x254,0x255
SLLC = 28

AIC_GHZ = 1.5     # core-simulator/data/dv200_aicore.cfg      core_ghz
TOP_GHZ = 2.5     # noc-simulator/data/dv200/system.cfg       die 1..6
BOT_GHZ = 1.8     # noc-simulator/data/dv200/system.cfg       die 0
HA_GHZ = 1.8      # memory-simulator/data/dv200_hha.cfg       hha_frequency

TOP_FLIT = 64     # dv200_12top/system.cfg top dies, flitBytes
BOT_FLIT = 64     # dv200_12top/system.cfg bottom dies, flitBytes

# manyring.csv: sub_channel_cnt req 1 rsp 2 snp 1 dat 2
SUBS = {"REQ": 1, "RSP": 2, "DAT": 2}

MTE_BYTES_PER_CYCLE = 256       # dv200_aicore.cfg mte1/mte3_bytes_per_cycle
READ_OSTD_BYTES = 512 * 64      # dv200_aicore.cfg read_ostd_64b (64 B units)

# Top-die ring: 2 rings, 20 cross stations each, 2 directional highway slots
# per cross station and sub-channel, one flit per slot and cycle.
TOP_RINGS = 2
TOP_CS = 20
TOP_DIRS = 2
AIC_CS = [0, 2, 4, 6, 8, 11, 13, 15, 17, 19]   # parameter_AI_top/ring_cfg/manyring.csv
COC_CS = [1, 3, 5, 7, 12, 14, 16, 18]
AIC_PORTS = 2                   # one ring port per ring per core

COC_DAT_FLITS_PER_CYCLE = 2     # dv200_coc.cfg p_dat_flit_throughput
COC_FLIT = 64                   # dv200_coc.cfg p_bus_size_in_bit 512
COC_LANES = 4                   # dv200_coc.cfg p_local_pipeline_cnt
COC_REQ_PER_CYCLE = 1           # CoalesceBuffer::issue(): one downstream REQ/cycle
COC_RDLIMIT_BPC = 62            # p_coalesce_buffer_rd_txreq_limit_bytes_per_cycle

HA_REQ_PER_CYCLE = 1            # dv200_hha.cfg p_ingress_queue_num
HA_TXDAT_BPC = 44               # dv200_hha.cfg p_txdat_limit_byte_per_cycle (per sub)
L2B_BUS_BYTES = 64              # dv200_12top_l2buffer.cfg bus_width 512 bit
L2_RD_LINKS = 2                 # rd_link_cnt: read flits returned per L2 cycle
L2_WR_LINKS = 2                 # wr_link_cnt: write flits accepted per L2 cycle
SLLC_DAT_FLITS = 2              # max_flits_per_cycle_dat, 64 B payload each
SLLC_GHZ = 1.8
HA_DMCS = 2                     # p_pipelineCnt 2 x p_dmc_cnt_per_pipe 1.0
HBM_BYTES_PER_DFI = 32          # dv200_hbm.cfg DFI/AXI bus, one channel per DMC
HBM_TDFI_NS = 0.834             # dv200_hbm.cfg tDFI


def gbps(bytes_per_cycle: float, ghz: float, count: int = 1) -> float:
    """bytes/cycle at `ghz` GHz over `count` instances, in GB/s (1e9 B/s)."""
    return bytes_per_cycle * ghz * count


def grps(per_cycle: float, ghz: float, count: int = 1) -> float:
    """requests/cycle at `ghz` GHz over `count` instances, in G req/s."""
    return per_cycle * ghz * count


def ring_avg_hops() -> float:
    """Mean shortest-path hop count between the AIC and COC cross stations."""
    tot = 0
    for a in AIC_CS:
        for c in COC_CS:
            d = abs(a - c)
            tot += min(d, TOP_CS - d)
    return tot / (len(AIC_CS) * len(COC_CS))


AVG_HOPS = ring_avg_hops()
HBM_CH_GBPS = HBM_BYTES_PER_DFI / HBM_TDFI_NS


def ring_flit_hops(channel: str) -> float:
    """Chip-wide top-die ring capacity for `channel`, in G flit-hops/s."""
    return TOP_RINGS * SUBS[channel] * TOP_CS * TOP_DIRS * TOP_GHZ * DIES_TOP


# Chip-aggregate structural peak of every stage.
# GB/s for byte stages, G req/s for request stages, G flit-hops/s for rings.
PEAK = {
    # devport AIC 1.5 1 2: per ring port, 2 read flits and 1 write flit
    # on each 1.5 GHz port edge. Two ports per core.
    "aic_rd": gbps(AIC_PORTS * 2 * TOP_FLIT, AIC_GHZ, CORES),
    "aic_wr": gbps(AIC_PORTS * 1 * TOP_FLIT, AIC_GHZ, CORES),
    "top_dat": ring_flit_hops("DAT") * TOP_FLIT / AVG_HOPS,
    "coc_dat": gbps(COC_DAT_FLITS_PER_CYCLE * COC_FLIT, TOP_GHZ, COCS),
    "dio_dat": gbps(SUBS["DAT"] * BOT_FLIT, TOP_GHZ, DIO),
    "ha_txdat": gbps(SUBS["DAT"] * BOT_FLIT, HA_GHZ, HAS),
    "l2b_rd": gbps(L2_RD_LINKS * L2B_BUS_BYTES, BOT_GHZ, HAS),
    "l2b_wr": gbps(L2_WR_LINKS * L2B_BUS_BYTES, BOT_GHZ, HAS),
    "hbm": HBM_CH_GBPS * HA_DMCS * HAS,
    # sllcDatBytes sums both directions, and each direction has its own payload
    # budget, so the divisor is twice the one-way peak. That keeps the stage
    # time a lower bound when the two directions split the bytes.
    "sllc": gbps(SLLC_DAT_FLITS * L2B_BUS_BYTES, SLLC_GHZ, SLLC) * 2,
}
RATE = {
    "aic_req": grps(AIC_PORTS, TOP_GHZ, CORES),
    "top_req": ring_flit_hops("REQ") / AVG_HOPS,
    "top_rsp": ring_flit_hops("RSP") / AVG_HOPS,
    "coc_lane": grps(COC_LANES, TOP_GHZ, COCS),
    "coc_req": grps(COC_REQ_PER_CYCLE, TOP_GHZ, COCS),
    "ha_req": grps(HA_REQ_PER_CYCLE, HA_GHZ, HAS),
}
LIMITER = {
    "coc_rdreq": gbps(COC_RDLIMIT_BPC, TOP_GHZ, COCS),
    "ha_txdat_lim": gbps(SUBS["DAT"] * HA_TXDAT_BPC, HA_GHZ, HAS),
}

# key, column header, long label, unit: "ns" | "GB" (bytes) | "G" (count)
STAGES = [
    ("compute", "核内流水", "核内流水（Cube/MTE1/MTE3/VEC 最忙者）", "ns"),
    ("aic_req", "AIC REQ 口", "AIC 环口 REQ 注入（1 flit/cycle/环口）", "G"),
    ("aic_rd", "AIC 读口", "AIC 设备口读 DAT（2 flit/端口/1.5 GHz）", "GB"),
    ("aic_wr", "AIC 写口", "AIC 设备口写 DAT（1 flit/端口/1.5 GHz）", "GB"),
    ("top_req", "顶环 REQ", "顶 die 环 REQ 高速路（跳数加权）", "G"),
    ("top_rsp", "顶环 RSP", "顶 die 环 RSP 高速路（跳数加权）", "G"),
    ("top_dat", "顶环 DAT", "顶 die 环 DAT 高速路（跳数加权）", "GB"),
    ("coc_lane", "COC 入口", "COC 入口 lane 受理（4 lane/cycle）", "G"),
    ("coc_dat", "COC DAT", "COC DAT 通道（2 flit/cycle/方向）", "GB"),
    ("coc_req", "COC 发射", "COC 下行 REQ 发射（1 REQ/cycle）", "G"),
    ("dio_dat", "3DIO DAT", "3DIO DAT 跨 die 传输", "GB"),
    ("ha_req", "HA 入口", "HA 入口 REQ 受理（1 REQ/cycle）", "G"),
    ("ha_txdat", "HA TXDAT", "HA TX DAT 物理出口（读数据）", "GB"),
    ("l2b_rd", "L2 读总线", "L2Buffer 读总线", "GB"),
    ("l2b_wr", "L2 写总线", "L2Buffer 写总线", "GB"),
    ("hbm", "HBM", "HBM 数据总线（读写共享）", "GB"),
    ("sllc", "SLLC", "底 die 之间 SLLC DAT（双向合计）", "GB"),
]
HEAD = {k: h for k, h, _, _ in STAGES}
LABEL = {k: lab for k, _, lab, _ in STAGES}
UNIT = {k: u for k, _, _, u in STAGES}

# ================================================================= parsing


def load_stats(case_dir: Path) -> dict[str, float]:
    results = case_dir / "results"
    files = [p for p in results.iterdir() if p.name.startswith("statistics")]
    if len(files) != 1:
        raise SystemExit(f"{results}: expected one statistics file, got {len(files)}")
    out: dict[str, float] = {}
    for line in files[0].read_text().splitlines():
        parts = line.split()
        if len(parts) >= 2:
            try:
                out[parts[0]] = float(parts[1])
            except ValueError:
                pass
    return out


def compute_ns(s: dict[str, float]) -> tuple[float, str]:
    units = {
        "Cube": s.get("cubeBusyCycles", 0.0),
        "MTE1": s.get("mte1BusyCycles", 0.0),
        "MTE3": s.get("mte3BusyCycles", 0.0),
        "VEC": s.get("vecBusyCycles", 0.0),
    }
    name, cycles = max(units.items(), key=lambda kv: kv[1])
    return cycles / CORES / AIC_GHZ, name


def analyse(case: str, runs: Path) -> dict:
    s = load_stats(runs / case)
    g = s.get
    rd, wr = s["bytesRead"], s["bytesWritten"]
    sim = s["simulatedNs"]
    comp_ns, comp_unit = compute_ns(s)

    # Work each stage must move. Directions that use physically separate
    # resources (read vs write) are reduced with max(), not sum().
    work = {
        "compute": comp_ns,
        "aic_req": g("readsIssued", 0.0) + g("writesIssued", 0.0) + g("atomicsIssued", 0.0),
        "aic_rd": rd,
        "aic_wr": wr,
        "top_req": g("cocRingRxReq", 0.0),
        "top_rsp": g("cocRingTxRsp", 0.0),
        "top_dat": rd + wr,
        "coc_lane": g("cocReadsIn", 0.0) + g("cocWritesIn", 0.0) + g("cocAtomicsIn", 0.0),
        "coc_dat": max(g("cocReadBytesIn", 0.0), g("cocWriteBytesIn", 0.0)),
        "coc_req": g("cocReadsOut", 0.0) + g("cocWritesOut", 0.0) + g("cocAtomicsOut", 0.0),
        "dio_dat": max(g("cocReadBytesOut", 0.0), g("cocWriteBytesOut", 0.0)),
        "ha_req": g("haReadsIn", 0.0) + g("haWritesIn", 0.0) + g("haAtomicsIn", 0.0),
        "ha_txdat": g("haReadBytes", 0.0),
        "l2b_rd": g("haL2bRdBytes", 0.0),
        "l2b_wr": g("haL2bWrBytes", 0.0),
        "hbm": g("haHbmRdBytes", 0.0) + g("haHbmWrBytes", 0.0),
        "sllc": g("sllcDatBytes", 0.0),
    }
    times = {"compute": comp_ns}
    for key in work:
        if key == "compute":
            continue
        # top_req / top_rsp count ring flits and are already hop-weighted in
        # RATE; the byte stages divide straight into their GB/s peak.
        times[key] = work[key] / (PEAK[key] if UNIT[key] == "GB" else RATE[key])

    lim_times = {
        "coc_rdreq": g("cocReadBytesOut", 0.0) / LIMITER["coc_rdreq"],
        "ha_txdat_lim": g("haReadBytes", 0.0) / LIMITER["ha_txdat_lim"],
    }

    bound_key, bound_ns = max(times.items(), key=lambda kv: kv[1])
    # Stages within 1% of the bound are co-bottlenecks; report them all.
    bound_keys = [k for k, t in times.items() if t >= bound_ns * 0.99]
    with_lim_ns = max(bound_ns, *lim_times.values())

    avg_lat = g("averageCoreReadLatencyNs", 0.0)
    min_lat = g("minCoreReadLatencyNs", 0.0)
    window = READ_OSTD_BYTES * CORES          # bytes in flight, chip-wide
    little_at_avg = window / avg_lat if avg_lat > 0 else 0.0

    hbm_eff = g("haHbmEfficiency", 0.0)
    top_util = sum(g(f"die{d}_HighwayUtilization", 0.0) for d in TOP_DIE_IDS) / len(TOP_DIE_IDS)
    bot_util = sum(g(f"die{d}_HighwayUtilization", 0.0) for d in BOT_DIE_IDS) / len(BOT_DIE_IDS)

    ub_rd = rd / bound_ns
    ub_wr = wr / bound_ns
    # The twelve top dies share one 2.5 GHz clock and stop together.
    top_cycles = g("die1_Cycles", round(sim * TOP_GHZ))
    return {
        "case": case, "stats": s, "work": work, "times": times,
        "lim_times": lim_times, "compute_unit": comp_unit,
        "bound_key": bound_key, "bound_keys": bound_keys,
        "bound_ns": bound_ns, "with_lim_ns": with_lim_ns,
        "sim_ns": sim, "rd": rd, "wr": wr,
        "bw_rd": rd / sim, "bw_wr": wr / sim, "bw_tot": (rd + wr) / sim,
        "ub_rd": ub_rd, "ub_wr": ub_wr, "ub_tot": (rd + wr) / bound_ns,
        "top_cycles": top_cycles,
        "die_ub_rd": ub_rd / DIES_TOP, "die_ub_wr": ub_wr / DIES_TOP,
        "eff": bound_ns / sim, "eff_lim": with_lim_ns / sim,
        "ratio": sim / bound_ns, "ratio_lim": sim / with_lim_ns,
        "avg_lat": avg_lat, "min_lat": min_lat,
        "little_at_avg": little_at_avg,
        "lat_needed": window / ub_rd if ub_rd > 0 else 0.0,
        "hbm_eff": hbm_eff, "top_util": top_util,
        "bot_util": bot_util,
    }


# ================================================================ reporting


def f(x: float, nd: int = 1) -> str:
    return f"{x:,.{nd}f}"


def geomean(xs: list[float]) -> float:
    xs = [x for x in xs if x > 0]
    return math.exp(sum(math.log(x) for x in xs) / len(xs)) if xs else 0.0


def mb(x: float) -> str:
    return f"{x / 1048576:,.1f}"


def dash(x: float, nd: int = 0) -> str:
    return "—" if x <= 0 else f(x, nd)


def group_by_bound(rows: list[dict]) -> dict[str, list[dict]]:
    """Stage -> cases it bounds. A case with co-bottlenecks appears twice."""
    out: dict[str, list[dict]] = {}
    for r in rows:
        for k in r["bound_keys"]:
            out.setdefault(k, []).append(r)
    return out


def cases_of(rs: list[dict]) -> str:
    return " ".join(f"`{r['case']}`" for r in rs)


# Ring stages are paced in flits, the rest in requests.
RATE_UNIT = {"top_req": "G flit/s", "top_rsp": "G flit/s"}


def cap_str(key: str) -> str:
    if key in PEAK:
        return f"{f(PEAK[key])} GB/s"
    return f"{f(RATE[key])} {RATE_UNIT.get(key, 'G req/s')}"


def build(rows: list[dict]) -> str:
    o: list[str] = []
    w = o.append
    by_bound = group_by_bound(rows)

    w("# DV200 17 个 microbench 用例的性能理论上限")
    w("")
    w("> 生成脚本：`noc-simulator/experiments/dv200_microbench/analyze_upper_bound.py`  ")
    w("> 字节 / 请求计数来源：`srcfc_study/runs/off_12top/<case>/results/statistics_*`"
      "（12 顶 die + 2 底 die，120 核，确定性单次运行，源端流控全关）  ")
    w("> 硬件常数来源：`noc-simulator/data/dv200_12top/system.cfg`、"
      "`sllc_d2d_12top.cfg`、`parameter_AI_top/ring_cfg/manyring.csv`、"
      "`parameter_base/3Dio.cfg`、"
      "`memory-simulator/data/dv200_12top_{coc,hha,l2buffer,hbm}.cfg`、"
      "`core-simulator/data/dv200_12top_aicore.cfg`")
    w("")
    w("本文回答一个问题：**在当前这套硬件参数下，如果存在一个完美的发射机制——"
      "每一级流水都能跑满结构峰值、没有拥塞、没有队头阻塞——"
      "这 17 个用例的 makespan 最少是多少，读写带宽最多能到多少。**")
    w("")

    # ---------------------------------------------------------- 1 TL;DR
    gm = geomean([r["ratio"] for r in rows])
    best = min(rows, key=lambda r: r["ratio"])
    worst = max(rows, key=lambda r: r["ratio"])

    w("## 1. 结论速览")
    w("")
    w("| 用例 | 顶 die 周期 | 读 (MB) | 写 (MB) | 平均读 (GB/s) | 平均写 (GB/s) | "
      "单 die 峰值读 (GB/s) | 单 die 峰值写 (GB/s) | "
      "实测 makespan (ns) | **makespan 下限 (ns)** | 实测/下限 | 决定下限的一级 | "
      "实测总带宽 (GB/s) | **总带宽上限 (GB/s)** |")
    w("|------|------:|------:|------:|------:|------:|------:|------:|------:|------:|------:|------|------:|------:|")
    for r in rows:
        avg_rd = f(r["bw_rd"]) if r["rd"] > 0 else "—"
        avg_wr = f(r["bw_wr"]) if r["wr"] > 0 else "—"
        peak_rd = f"**{f(r['die_ub_rd'])}**" if r["rd"] > 0 else "—"
        peak_wr = f"**{f(r['die_ub_wr'])}**" if r["wr"] > 0 else "—"
        w(f"| `{r['case']}` | {f(r['top_cycles'], 0)} | {mb(r['rd'])} | {mb(r['wr'])} | "
          f"{avg_rd} | {avg_wr} | {peak_rd} | {peak_wr} | "
          f"{f(r['sim_ns'])} | **{f(r['bound_ns'])}** | {r['ratio']:.2f}× | "
          f"{' + '.join(HEAD[k] for k in r['bound_keys'])} | {f(r['bw_tot'])} | "
          f"**{f(r['ub_tot'])}** |")
    w(f"| **几何平均** | | | | | | | | | | **{gm:.2f}×** | | | |")
    w("")
    w("新增列的口径：顶 die 周期是实测 makespan 对应的 2.5 GHz 周期数"
      "（12 颗顶 die 的 `dieN_Cycles` 相同）。"
      "读 / 写 MB 按 1024² 计。平均读写带宽是该方向字节数除以实测 makespan，整芯片合计。"
      f"单 die 峰值是该方向带宽上限除以 {DIES_TOP}：每个顶 die 10 个核，DAW 把流量摊匀，"
      f"所以一颗顶 die 分到整芯片上限的 {DIES_TOP} 分之一。该方向没有流量时记为 —。")
    w("")
    w("三句话总结：")
    w("")
    w(f"1. **离天花板还有 {gm:.2f} 倍。** 17 个用例实测 makespan 的几何平均是理论下限的 "
      f"{gm:.2f} 倍。最接近的 `{best['case']}` 已达上限的 {best['eff']:.0%}，"
      f"最远的 `{worst['case']}` 只有 {worst['eff']:.0%}。")
    w("2. **天花板只有 " + str(len(by_bound)) + " 种，而且集中在存储侧与请求发射率。** " +
      "；".join(f"**{HEAD[k]}**（{cases_of(v)}）" for k, v in by_bound.items()) + "。"
      "数据总线方面，瓶颈全部落在底 die 的 L2Buffer / HBM，"
      "或者数据不下沉底 die 时的 COC DAT 通道；"
      "**3DIO、顶 die 环 DAT、AIC 环口 DAT、核内流水在任何一个用例里都不是瓶颈**。"
      "注意 `bl04`（64 B 请求）并列撞上 COC DAT 和顶 die 环 REQ 槽位，"
      "后者是请求数的墙而不是字节的墙。")
    reads_ = [r for r in rows if r["rd"] > 0]
    fits = [r["bw_rd"] / r["little_at_avg"] for r in reads_]
    lat_gap = sorted(reads_, key=lambda r: -(r["avg_lat"] / r["lat_needed"]))
    w(f"3. **读延迟仍是实测带宽的主因。** 每核 "
      f"{READ_OSTD_BYTES // 1024} KB 的读 outstanding 窗口除以实测平均读延迟，"
      f"覆盖了实测读带宽的 {min(fits):.0%}–{max(fits):.0%}"
      f"（几何平均 {geomean(fits):.0%}，§7）。"
      "窗口没有一直打满，以及各级总线的占用，构成其余差额。"
      f"差距最大的 `{lat_gap[0]['case']}` 需要把平均读延迟从 "
      f"{lat_gap[0]['avg_lat']:.0f} ns 压到 {lat_gap[0]['lat_needed']:.0f} ns"
      f"（{lat_gap[0]['avg_lat'] / lat_gap[0]['lat_needed']:.1f} 倍）才能吃满上限。"
      "这正是源端流控的发力点。")
    w("")

    # ------------------------------------------------- 2 method
    w("## 2. 模型与假设")
    w("")
    w("### 2.1 做法")
    w("")
    w("把一次访存从核到 DRAM 的整条路径拆成若干**串行的共享资源**，每一级有两个量：")
    w("")
    w("1. **结构峰值**：由时钟、总线位宽、flit 宽度、每周期发射条数决定，与负载无关；")
    w("2. **该用例必须流经这一级的字节数（或请求数、flit·跳数）**：从 `off` 组的确定性统计直接读出。")
    w("")
    w("于是")
    w("")
    w("```")
    w("T_stage       = 流经量 / 该级结构峰值")
    w("makespan 下限 = max( T_核内流水, T_stage_1, T_stage_2, ... )")
    w("带宽上限      = 该用例字节数 / makespan 下限")
    w("```")
    w("")
    w("取 `max` 而不是 `sum`，正是“完美机制、无拥塞、无队头阻塞”的含义：各级完全流水重叠，"
      "最慢的一级独自决定时间。读与写方向用的是物理上独立的资源（两条 L2 总线、"
      "环的两个方向、NI 的收发两侧），所以同一级的读写取 `max` 而不是相加；"
      "HBM 的读写共享一条数据总线，那一级才是相加。")
    w("")
    w("### 2.2 明确排除的东西")
    w("")
    w("| 项 | 处理 | 理由 |")
    w("|----|------|------|")
    w("| AIC NI 静态令牌桶（`ring::FlowCtrlState`） | 关 | 源端流控 |")
    w("| cbusy 水线回压（`core.cbusy_en`） | 关 | 源端流控 |")
    w("| `srcfc_dfw` 窗口准入 | 关 | 源端流控 |")
    w("| COC 读 REQ 限速器（`p_coalesce_buffer_rd_txreq_limit_en`，62 B/cycle） | "
      "**主上限中关掉**，单列于 §6 | 可配置的发射限速器，不是物理结构 |")
    w("| HA TX DAT 限速器（`p_txdat_limit_en`，44 B/cycle/sub） | "
      "**主上限中关掉**（退回 2 flit/cycle 的物理出口），单列于 §6 | 同上 |")
    w("| 核读 outstanding 窗口（`read_ostd_64b=512`，32 KB/核） | "
      "不计入主上限，单列于 §7 | 源端在途上限，按题意属于被“完美机制”替代的部分 |")
    w("| 各级缓冲深度、锁表容量、ROB/STB 深度 | 不计入 | "
      "它们限制的是在途并发度（即延迟×带宽积），不是稳态吞吐 |")
    w("| 底 die 环的跳数容量 | 未建模 | "
      "28 个环 + 12 个 H 环，跳数分布无法从配置可靠解析；实测占用率见 §8，余量充足 |")
    w("")
    w("### 2.3 字节数沿用 `off` 组的测量值")
    w("")
    w("L2 命中率、COC 合并率、脏行回写量都是**工作集和地址映射的性质**，"
      "不随发射机制改变（DAW 交织是确定的）。因此直接取 `off` 组的测量值作为"
      "“必须流经各级的量”。这是本模型唯一的经验输入。")
    w("")

    # ------------------------------------------------- 3 hardware
    w("## 3. 硬件资源清单与峰值推导")
    w("")
    w("### 3.1 基本参数")
    w("")
    w("| 项 | 值 | 来源 |")
    w("|----|----|------|")
    w(f"| AI Core | {CORES} 个 @ {AIC_GHZ} GHz，每核 {AIC_PORTS} 个环口 | "
      "`dv200_aicore.cfg core_ghz` / `manyring.csv ConnectDev AIC` |")
    w(f"| 顶 die | {DIES_TOP} 个 @ {TOP_GHZ} GHz，flit {TOP_FLIT} B，每 die 10 核 + 8 COC | "
      "`dv200_12top/system.cfg` die 1–6 与 8–13 |")
    w(f"| 底 die | {len(BOT_DIE_IDS)} 个 @ {BOT_GHZ} GHz，flit {BOT_FLIT} B | "
      "`dv200_12top/system.cfg` die 0 与 die 7 |")
    w(f"| COC（L1.5 合并缓冲） | {COCS} 个 @ {TOP_GHZ} GHz | `dv200_12top_coc.cfg` |")
    w(f"| 3DIO | {DIO} 条 @ {TOP_GHZ} GHz（每顶 die 8 条） | "
      "`dv200_12top/system.cfg` link 3dio0..95 |")
    w(f"| 底 die 间 SLLC | {SLLC} 条 @ {SLLC_GHZ} GHz，DAT {SLLC_DAT_FLITS} flit/cycle/方向 | "
      "`sllc_d2d_12top.cfg` |")
    w(f"| Home Agent | {HAS} 个活跃 @ {HA_GHZ} GHz，各带 1 个 L2Buffer + {HA_DMCS} 个 DMC | "
      "`dv200_12top_hha.cfg`，`haExclude=0x254,0x255` |")
    w(f"| HBM 通道 | {HAS * HA_DMCS} 个（每 DMC 1 个）@ {HBM_BYTES_PER_DFI} B / "
      f"{HBM_TDFI_NS} ns | `dv200_hbm.cfg NUM_CHANS / tDFI` |")
    w(f"| CHI 子通道 | REQ {SUBS['REQ']}、RSP {SUBS['RSP']}、SNP 1、DAT {SUBS['DAT']} | "
      "`manyring.csv sub_channel_cnt` |")
    w(f"| 顶 die 环 | 2 环 × {TOP_CS} 站 × {TOP_DIRS} 方向，核↔COC 平均 {AVG_HOPS:.1f} 跳 | "
      "`manyring.csv ConnectDev` 站位 |")
    w("")
    w("### 3.2 各级结构峰值（整芯片聚合）")
    w("")
    w("| 级 | 推导 | **整芯片峰值** |")
    w("|----|------|---------------:|")
    w(f"| {LABEL['aic_req']} | {AIC_PORTS} 环口 × 1 REQ/cycle × {TOP_GHZ} GHz × {CORES} 核 | "
      f"**{f(RATE['aic_req'])} G req/s** |")
    w(f"| {LABEL['aic_rd']} | {AIC_PORTS} 环口 × 2 flit × {TOP_FLIT} B × "
      f"{AIC_GHZ} GHz × {CORES} 核（= {f(PEAK['aic_rd'] / CORES)} GB/s/核） | "
      f"**{f(PEAK['aic_rd'])} GB/s** |")
    w(f"| {LABEL['aic_wr']} | {AIC_PORTS} 环口 × 1 flit × {TOP_FLIT} B × "
      f"{AIC_GHZ} GHz × {CORES} 核（= {f(PEAK['aic_wr'] / CORES)} GB/s/核） | "
      f"**{f(PEAK['aic_wr'])} GB/s** |")
    w(f"| {LABEL['top_req']} | 2 环 × {SUBS['REQ']} 子通道 × {TOP_CS} 站 × {TOP_DIRS} 方向 × "
      f"{TOP_GHZ} GHz × {DIES_TOP} die ÷ {AVG_HOPS:.1f} 跳 | "
      f"**{f(RATE['top_req'])} G flit/s** |")
    w(f"| {LABEL['top_rsp']} | 同上，{SUBS['RSP']} 子通道 | "
      f"**{f(RATE['top_rsp'])} G flit/s** |")
    w(f"| {LABEL['top_dat']} | 同上，{SUBS['DAT']} 子通道 × {TOP_FLIT} B | "
      f"**{f(PEAK['top_dat'])} GB/s** |")
    w(f"| {LABEL['coc_lane']} | {COC_LANES} lane × 1 REQ/cycle × {TOP_GHZ} GHz × {COCS} COC | "
      f"**{f(RATE['coc_lane'])} G req/s** |")
    w(f"| {LABEL['coc_dat']} | {COC_DAT_FLITS_PER_CYCLE} flit/cycle × {COC_FLIT} B × "
      f"{TOP_GHZ} GHz × {COCS} COC（= {f(PEAK['coc_dat'] / COCS)} GB/s/COC） | "
      f"**{f(PEAK['coc_dat'])} GB/s** |")
    w(f"| {LABEL['coc_req']} | {COC_REQ_PER_CYCLE} REQ/cycle × {TOP_GHZ} GHz × {COCS} COC | "
      f"**{f(RATE['coc_req'])} G req/s** |")
    w(f"| {LABEL['dio_dat']} | {SUBS['DAT']} 子通道 × {BOT_FLIT} B（底 die flit）× "
      f"{TOP_GHZ} GHz × {DIO} 链路（= {f(PEAK['dio_dat'] / DIO)} GB/s/链路） | "
      f"**{f(PEAK['dio_dat'])} GB/s** |")
    w(f"| {LABEL['ha_req']} | {HA_REQ_PER_CYCLE} REQ/cycle × {HA_GHZ} GHz × {HAS} HA | "
      f"**{f(RATE['ha_req'])} G req/s** |")
    w(f"| {LABEL['ha_txdat']} | {SUBS['DAT']} 子通道 × {BOT_FLIT} B × {HA_GHZ} GHz × {HAS} HA | "
      f"**{f(PEAK['ha_txdat'])} GB/s** |")
    w(f"| {LABEL['l2b_rd']} | {L2_RD_LINKS} × {L2B_BUS_BYTES} B × {BOT_GHZ} GHz × {HAS} HA"
      f"（`rd_link_cnt=2`） | **{f(PEAK['l2b_rd'])} GB/s** |")
    w(f"| {LABEL['l2b_wr']} | {L2_WR_LINKS} × {L2B_BUS_BYTES} B × {BOT_GHZ} GHz × {HAS} HA"
      f"（`wr_link_cnt=2`） | **{f(PEAK['l2b_wr'])} GB/s** |")
    w(f"| {LABEL['sllc']} | {SLLC} 链路 × {SLLC_DAT_FLITS} × 64 B × {SLLC_GHZ} GHz × 2 方向 | "
      f"**{f(PEAK['sllc'])} GB/s** |")
    w(f"| {LABEL['hbm']} | {HBM_BYTES_PER_DFI} B / {HBM_TDFI_NS} ns × "
      f"{HAS * HA_DMCS} 通道（= {f(HBM_CH_GBPS)} GB/s/通道） | "
      f"**{f(PEAK['hbm'])} GB/s**（读+写） |")
    w(f"| 核内 MTE1 / MTE3 | {MTE_BYTES_PER_CYCLE} B/cycle × {AIC_GHZ} GHz × {CORES} 核 | "
      f"**{f(gbps(MTE_BYTES_PER_CYCLE, AIC_GHZ, CORES))} GB/s** |")
    w("")
    w("三点容易忽略的细节：")
    w("")
    w(f"- **L2Buffer 读写是两条独立总线**，各 {f(PEAK['l2b_rd'] / HAS)} GB/s。"
      "但读未命中回填 L2 走的是**写**总线，所以冷读用例的写总线压力等于读字节数——"
      "这就是 `af01` 的瓶颈落在写总线上的原因。")
    w(f"- **HBM 读写共享一条数据总线**，{f(PEAK['hbm'])} GB/s 是读+写的总和。")
    w(f"- **3DIO 用底 die 的 {BOT_FLIT} B flit**（`MultiRingFabric::buildDio3dLink` "
      "取底侧 die 的 `flitBytes`）。12top 的底 die flit 是 64 B。")
    w(f"- **SLLC 只计跨两颗底 die 的字节。** `sllcDatBytes` 把两个方向加在一起，"
      f"峰值按每方向 {f(PEAK['sllc'] / 2)} GB/s、双向同时计，所以这一级的时间是下限。")
    w("")

    # ------------------------------------------------- 4 per-case matrix
    w("## 4. 逐用例：每一级要多久")
    w("")
    w("每格是 `流经量 ÷ 该级结构峰值` 得到的时间 (ns)。**粗体**是该用例的瓶颈，即 makespan 下限"
      "（两级相差 1% 以内时都加粗，算并列瓶颈）。`—` 表示这一级该用例不经过——"
      "`bl00/bl01/bl04` 在第二张表里整行是 `—`，因为它们 L1.5 全命中，"
      "请求根本没有跨过 3DIO。")
    w("")
    keys = [k for k, _, _, _ in STAGES]
    front = keys[:8]
    back = ["compute"] + keys[8:]
    for title, group in (("顶 die 侧", front), ("跨 die 与底 die 侧", back)):
        w(f"**{title}**")
        w("")
        w("| 用例 | " + " | ".join(HEAD[k] for k in group) + " |")
        w("|------|" + "------:|" * len(group))
        for r in rows:
            cells = []
            for k in group:
                c = dash(r["times"][k])
                if k in r["bound_keys"]:
                    c = f"**{c}**"
                cells.append(c)
            w(f"| `{r['case']}` | " + " | ".join(cells) + " |")
        w("")

    w("### 4.1 瓶颈分类")
    w("")
    blurb = {
        "l2b_wr": ("**L2Buffer 写总线**",
                   "写总线同时承担核写下来的数据和**读未命中回填 L2 的数据**。"),
        "hbm": ("**HBM 数据总线**", "冷读 / 脏回写用例的最终硬墙，读写共享一条总线。"),
        "coc_dat": ("**COC DAT 通道**",
                    "L1.5 全命中，数据根本不下沉到底 die（`haReadsIn = 0`、"
                    "`cocReadBytesOut = 0`），路径上只剩顶 die 环和 COC。"),
        "l2b_rd": ("**L2Buffer 读总线**", "L2 全命中的纯读用例，数据从 L2 读总线出来。"),
        "coc_req": ("**COC 下行 REQ 发射率**",
                    "每个 COC 每周期只能向下发一条 REQ，小请求先撞这堵墙（见 §5.3）。"),
        "top_req": ("**顶 die 环 REQ 高速路**",
                    "REQ 只有 1 个子通道，请求数极多时环上的 REQ 槽位先被占满。"),
    }
    for k, rs in by_bound.items():
        title, why = blurb.get(k, (f"**{LABEL[k]}**", ""))
        w(f"- {title} —— {cases_of(rs)}。{why}该级天花板 **{cap_str(k)}**。")
    w("")
    af01 = next(r for r in rows if r["case"] == "af01")
    w(f"举 `af01` 为例：读写各 {mb(af01['rd'])} MB，但 L2 写总线要搬 "
      f"{mb(af01['work']['l2b_wr'])} MB（{mb(af01['wr'])} MB 核写 + "
      f"{mb(af01['work']['l2b_wr'] - af01['wr'])} MB 回填），"
      f"于是下限 {f(af01['times']['l2b_wr'], 0)} ns，比 HBM 的 "
      f"{f(af01['times']['hbm'], 0)} ns 还紧 —— **冷读用例真正的瓶颈在 L2 回填，不在 HBM**。")
    w("")

    # ------------------------------------------------- 5 bandwidth
    w("## 5. 读写带宽上限")
    w("")
    w("### 5.1 逐用例")
    w("")
    w("| 用例 | 说明 | 读 (MB) | 写 (MB) | 实测读 | **读上限** | 实测写 | **写上限** | "
      "实测合计 | **合计上限** | 已达上限 |")
    w("|------|------|------:|------:|------:|------:|------:|------:|------:|------:|------:|")
    for r in rows:
        rdc = f"{f(r['bw_rd'])} | **{f(r['ub_rd'])}**" if r["rd"] > 0 else "— | —"
        wrc = f"{f(r['bw_wr'])} | **{f(r['ub_wr'])}**" if r["wr"] > 0 else "— | —"
        w(f"| `{r['case']}` | {CASE_NOTE[r['case']]} | "
          f"{mb(r['rd']) if r['rd'] > 0 else '—'} | {mb(r['wr']) if r['wr'] > 0 else '—'} | "
          f"{rdc} | {wrc} | {f(r['bw_tot'])} | **{f(r['ub_tot'])}** | {r['eff']:.0%} |")
    w("")
    w("（单位 GB/s = 1e9 B/s。上限 = 字节数 ÷ makespan 下限，"
      "所以读写上限之比等于用例本身的读写比。）")
    w("")
    w("### 5.2 与用例无关的架构天花板")
    w("")
    w("把用例抽掉，只问“这套硬件最多能跑多少”：")
    w("")
    w("| 访问模式 | 决定性的一级 | **带宽天花板** |")
    w("|----------|--------------|---------------:|")
    w(f"| 纯读，L1.5(COC) 全命中，不下沉底 die | COC DAT 通道 | **{f(PEAK['coc_dat'])} GB/s** |")
    w(f"| 纯读，L2 全命中 | L2Buffer 读总线 | **{f(PEAK['l2b_rd'])} GB/s** |")
    w(f"| 纯读，全部来自 HBM（含回填写 L2） | HBM 数据总线 | **{f(PEAK['hbm'])} GB/s** |")
    w(f"| 纯写，L2 吸收、无脏回写 | L2Buffer 写总线 | **{f(PEAK['l2b_wr'])} GB/s** |")
    w(f"| 纯写，全部落 HBM | HBM 数据总线 | **{f(PEAK['hbm'])} GB/s** |")
    w(f"| 读写各半，全 L2 命中、写不触发回填 | 读写总线各自独立 | "
      f"**{f(PEAK['l2b_rd'] + PEAK['l2b_wr'])} GB/s**"
      f"（读 {f(PEAK['l2b_rd'])} + 写 {f(PEAK['l2b_wr'])}） |")
    w(f"| 读写各半，读未命中要回填 L2 | L2 写总线承担核写 + 回填 | "
      f"**{f(PEAK['l2b_wr'])} GB/s** 合计"
      f"（读 {f(PEAK['l2b_wr'] / 2)} + 写 {f(PEAK['l2b_wr'] / 2)}） |")
    w("")
    w("最后一行值得划重点：**一旦读未命中需要回填 L2，读写各半的总带宽天花板就从 "
      f"{f(PEAK['l2b_rd'] + PEAK['l2b_wr'])} GB/s 腰斩到 {f(PEAK['l2b_wr'])} GB/s**，"
      "因为核写和回填挤在同一条 L2 写总线上。`af01` / `g01` 正是这种形态。")
    w("")
    w("### 5.3 请求粒度决定的另一条天花板")
    w("")
    w("COC 每周期只能向下发一条 REQ、HA 每周期只能收一条 REQ、顶 die 环的 REQ 只有 1 个子通道，"
      "所以**小请求会先撞请求速率墙，再撞带宽墙**：")
    w("")
    w("| 请求粒度 | COC 下行发射 | HA 入口受理 | 顶环 REQ 槽位 | 三者取小 |")
    w("|----------|---------:|---------:|---------:|---------:|")
    for sz in (512, 256, 128, 64):
        a, b, c = RATE["coc_req"] * sz, RATE["ha_req"] * sz, RATE["top_req"] * sz
        w(f"| {sz} B | {f(a)} GB/s | {f(b)} GB/s | {f(c)} GB/s | **{f(min(a, b, c))} GB/s** |")
    w("")
    w(f"512 B / 256 B 时这堵墙在 {f(min(RATE['coc_req'], RATE['top_req']) * 256)} GB/s 以上，"
      f"远高于 L2/HBM 的 {f(PEAK['hbm'])}–{f(PEAK['l2b_rd'])} GB/s，不起作用；"
      f"降到 64 B 就只剩 {f(min(RATE['coc_req'], RATE['top_req']) * 64)} GB/s，"
      "反过来成为瓶颈。表 4 里 `af03`（64 B）的瓶颈从 HBM 变成 COC 发射率、"
      "`bl04`（64 B）的顶环 REQ 时间追平 COC DAT，都是这个效应。")
    w("")

    # ------------------------------------------------- 6 limiters
    w("## 6. 两个配置使能的限速器（主上限中已关闭）")
    w("")
    w("这两个不是物理结构，而是 ESL 配置里打开的发射限速器。按题意主上限里关掉了它们，"
      "但它们在当前配置下**确实在跑**，对部分用例就是真正的瓶颈：")
    w("")
    w("| 限速器 | 配置项 | 速率 | 整芯片等效 |")
    w("|--------|--------|------|-----------:|")
    w(f"| COC 读 REQ 限速 | `p_coalesce_buffer_rd_txreq_limit_bytes_per_cycle=62` | "
      f"62 B/cycle @ {TOP_GHZ} GHz，阈值 4096 B | **{f(LIMITER['coc_rdreq'])} GB/s 读** |")
    w(f"| HA TX DAT 限速 | `p_txdat_limit_byte_per_cycle=44` | "
      f"44 B/cycle/子通道 @ {HA_GHZ} GHz，阈值 1024 B | "
      f"**{f(LIMITER['ha_txdat_lim'])} GB/s 读** |")
    w("")
    w("| 用例 | 结构下限 (ns) | COC 读限速 (ns) | HA TXDAT 限速 (ns) | 含限速器下限 (ns) | "
      "实测 (ns) | 实测/含限速器下限 |")
    w("|------|------:|------:|------:|------:|------:|------:|")
    for r in rows:
        tight = r["with_lim_ns"] > r["bound_ns"] * 1.001
        m = "**" if tight else ""
        w(f"| `{r['case']}` | {f(r['bound_ns'], 0)} | "
          f"{dash(r['lim_times']['coc_rdreq'])} | {dash(r['lim_times']['ha_txdat_lim'])} | "
          f"{m}{f(r['with_lim_ns'], 0)}{m} | {f(r['sim_ns'], 0)} | {r['ratio_lim']:.2f}× |")
    w("")
    tights = [r for r in rows if r["with_lim_ns"] > r["bound_ns"] * 1.001]
    if tights:
        w("加粗的 " + str(len(tights)) + " 个用例里，**限速器比任何物理结构都紧**：" +
          cases_of(tights) + "。它们全是 L2 全命中或 L2 常驻的读用例——"
          "读请求下沉的速率被 62 B/cycle 卡住，L2 读总线根本喂不满。")
        w("")
        o05 = next((r for r in tights if r["case"] == "o05"), None)
        if o05:
            closeness = "几乎分毫不差" if o05["eff_lim"] >= 0.95 else (
                "限速器仍是这一级里最紧的约束，但实测还没贴到这条线上"
            )
            w(f"最直接的证据是 `o05`：结构下限 {f(o05['bound_ns'], 0)} ns，"
              f"加上 COC 读限速后变成 {f(o05['with_lim_ns'], 0)} ns，"
              f"而实测是 {f(o05['sim_ns'], 0)} ns —— **实测达到含限速器下限的 "
              f"{o05['eff_lim']:.0%}**，{closeness}。"
              f"同时 `cocRateLimitStallCycles = "
              f"{o05['stats'].get('cocRateLimitStallCycles', 0):,.0f}`，"
              "说明限速器确实在挡请求。")
            w("")
        w(f"结论：**对 L2 命中的纯读负载，当前配置的真实天花板是 COC 读限速器的 "
          f"{f(LIMITER['coc_rdreq'])} GB/s，而不是 L2 读总线的 {f(PEAK['l2b_rd'])} GB/s。**"
          "想往上走，第一步是调大 `p_coalesce_buffer_rd_txreq_limit_bytes_per_cycle`"
          "（或关掉该限速器），否则任何源端流控优化都顶不破这条线。")
        w("")

    # ------------------------------------------------- 7 little's law
    reads = [r for r in rows if r["rd"] > 0]
    w("## 7. 为什么实测离上限还有一截：读延迟，而不是带宽")
    w("")
    w(f"每核读 outstanding 上限 `read_ostd_64b=512`（{READ_OSTD_BYTES // 1024} KB），"
      f"全芯片在途读数据上限 {CORES} × {READ_OSTD_BYTES // 1024} KB = "
      f"{READ_OSTD_BYTES * CORES / 1048576:.1f} MB。按 Little 定律")
    w("")
    w("```")
    w("读带宽 = 在途字节 / 平均读延迟")
    w("```")
    w("")
    w("把实测平均读延迟代进去，和实测读带宽对照：")
    w("")
    w("| 用例 | 最小读延迟 (ns) | 平均读延迟 (ns) | Little 预测读带宽 | 实测读带宽 | 吻合度 | "
      "**该用例读上限** | 达到上限所需的平均读延迟 (ns) |")
    w("|------|------:|------:|------:|------:|------:|------:|------:|")
    for r in reads:
        w(f"| `{r['case']}` | {f(r['min_lat'], 1)} | {f(r['avg_lat'], 1)} | "
          f"{f(r['little_at_avg'])} | {f(r['bw_rd'])} | "
          f"{r['bw_rd'] / r['little_at_avg']:.0%} | **{f(r['ub_rd'])}** | "
          f"**{f(r['lat_needed'], 0)}** |")
    w("")
    fit = geomean([r["bw_rd"] / r["little_at_avg"] for r in reads])
    lo = min(r["bw_rd"] / r["little_at_avg"] for r in reads)
    hi = max(r["bw_rd"] / r["little_at_avg"] for r in reads)
    w(f"**实测读带宽是 Little 预测值的 {lo:.0%}–{hi:.0%}，几何平均 {fit:.0%}**。"
      f"这 {len(reads)} 个有读流量的用例，实测带宽的大头由"
      "“32 KB/核 的在途窗口 ÷ 平均读延迟”决定；"
      "预测值和实测之间的差额来自窗口没有一直打满，以及各级总线的占用。")
    w("")
    gap = [r for r in reads if r["avg_lat"] > r["lat_needed"] * 1.05]
    w(f"最后一列是“吃满上限所需的平均读延迟”。{len(reads) - len(gap)} 个用例"
      "（延迟已经够低）差距主要来自 Little 预测值本身没跑满；"
      f"另外 {len(gap)} 个必须真正降低延迟，"
      f"几何平均要压到现在的 1/{geomean([r['avg_lat'] / r['lat_needed'] for r in gap]):.1f}，"
      "最极端的是 "
      + cases_of(sorted(gap, key=lambda r: -r["avg_lat"] / r["lat_needed"])[:3])
      + "。")
    w("")
    bl = [r for r in rows if r["case"].startswith("bl")]
    if bl:
        w("`bl00/bl01/bl04` 把这件事演示得最干净：它们 L1.5 全命中，"
          "下游所有阻塞计数器（`cocSchdBufFull`、`cocLockTableFull`、`cocIoStallCycles`、"
          "`cocRateLimitStallCycles`）**全为 0**，COC 读驻留只有 "
          + "、".join(f"{r['stats'].get('cocAvgReadResidencyNs', 0):.1f}" for r in bl)
          + " ns，底 die 完全没被触及。但实测读带宽只有上限的 "
          + "、".join(f"{r['eff']:.0%}" for r in bl)
          + "。原因只能是往返延迟：平均读延迟 "
          + "、".join(f"{r['avg_lat']:.0f}" for r in bl)
          + f" ns，而最小读延迟只有 "
          + "、".join(f"{r['min_lat']:.1f}" for r in bl)
          + " ns —— 延迟全花在环口 NI 的排队上，而不是任何一级的带宽不足。")
        w("")
    w("这正是源端流控的作用域：**它不能提高任何一级的峰值，但可以通过压住排队深度降低往返延迟，"
      "让同样的 32 KB 在途窗口撑起更高的带宽。**")
    w("")

    # ------------------------------------------------- 8 gap table
    w("## 8. 各用例的阻塞证据")
    w("")
    w("| 用例 | 实测/结构下限 | 实测/含限速器下限 | 顶 die 环占用率 | 底 die 环占用率 | "
      "HBM 效率 | 主要阻塞计数器 |")
    w("|------|------:|------:|------:|------:|------:|------|")
    for r in rows:
        s = r["stats"]
        reqs = max(1.0, r["work"]["aic_req"])
        counters = (("COC 锁表满", "cocLockTableFull"),
                    ("COC 调度缓冲满", "cocSchdBufFull"),
                    ("COC IO 窗口满", "cocIoStallCycles"),
                    ("HA 锁表满", "haLockFull"),
                    ("HA 合并缓冲满", "haMergeFull"),
                    ("COC 读限速停顿", "cocRateLimitStallCycles"))
        ev = [f"{n} ×{s.get(k, 0.0) / reqs:.1f}/req"
              for n, k in counters if s.get(k, 0.0) > reqs]
        if not ev:
            ev = ["下游全空闲（计数器全 0）" if all(s.get(k, 0.0) == 0 for _, k in counters)
                  else "无显著阻塞（各计数器 < 1 次/请求）"]
        hb = f"{r['hbm_eff']:.2f}" if r["work"]["hbm"] > 1e7 else "—"
        w(f"| `{r['case']}` | {r['ratio']:.2f}× | {r['ratio_lim']:.2f}× | "
          f"{r['top_util']:.1%} | {r['bot_util']:.1%} | {hb} | {'；'.join(ev)} |")
    w("")
    w("读法：")
    w("")
    w(f"1. **环网不是瓶颈。** 顶 die 环平均高速路占用率最高 "
      f"{max(r['top_util'] for r in rows):.0%}，底 die 最高 "
      f"{max(r['bot_util'] for r in rows):.0%}"
      "（全通道全子通道双向平均）。即便 DAT 单通道占用率是这个数的 3–4 倍，仍有明显余量。")
    w("2. **锁表是被低估的串行点。** 大多数用例每个请求要撞 COC / HA 锁表约 2–5 次。"
      "这不是带宽不足，"
      "而是同一 cache line 的并发窗口被锁表容量限住，表现为延迟升高，"
      "再通过 §7 的 Little 关系压低带宽。")
    w("3. **下游计数器全为 0 的用例**（`bl00` `bl01` `bl04`）说明差距 100% 来自核侧发射与环口排队，"
      "与底 die 无关。")
    w("")

    # ------------------------------------------------- 9 caveats
    w("## 9. 证据边界")
    w("")
    w("- **这是一个下界，不是一个可达目标。** 取 `max` 等于假设各级完全重叠、"
      "零排队、零锁冲突、零 DRAM 行冲突。")
    w("- **底 die 环未建模为硬约束。** 28 个环 + 12 个 H 环的跳数分布无法从配置可靠推导，"
      "只用实测占用率论证余量。若某用例流量高度集中在少数 HA，这个论证会失效。")
    w(f"- **HBM 用数据总线峰值**（{f(HBM_CH_GBPS)} GB/s/通道），未扣 tRCD/tRP/刷新。"
      "表 8 的“HBM 效率”是实测折扣，真实可达值约为峰值 × 该效率；"
      f"例如 `af03` 效率 {next(r for r in rows if r['case'] == 'af03')['hbm_eff']:.2f}，"
      "实际 HBM 可达带宽只有峰值的三分之一多一点。")
    w("- **字节数取自 `off` 组实测**，含该配置下的 L2 命中率、COC 合并率与脏行回写量。"
      "换一种发射顺序这些量会小幅变化，但减少字节只会让下限更低，不会让下限失效。")
    w(f"- **顶 die 环按平均 {AVG_HOPS:.1f} 跳、最短路双向路由估算**，"
      "假设核对 COC 的访问均匀。实际 DAW 映射会让跳数分布偏离均匀；"
      f"该级余量很大（{f(PEAK['top_dat'])} GB/s），结论对这个假设不敏感。")
    w("- **核内流水只按 Cube/MTE1/MTE3/VEC 中最忙的一个算。** "
      "`aic_access` 家族的纯读用例在核模型里不经过 MTE（`mte1Cycles` 仅在有 store 时才计），"
      "核内时间为 0，因此这些用例的核侧计算没有被约束。")
    w("- **`read_ostd_64b` 按 64 B 单元计**，所以不论请求多大，每核在途读数据都是 32 KB；"
      "§7 的 Little 分析基于这一点。")
    w("")
    return "\n".join(o) + "\n"


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--runs", type=Path, default=DEFAULT_RUNS)
    ap.add_argument("--out", type=Path, default=DEFAULT_OUT)
    args = ap.parse_args()
    rows = [analyse(c, args.runs) for c in CASES]
    args.out.write_text(build(rows), encoding="utf-8")
    print(f"wrote {args.out} ({args.out.stat().st_size:,} bytes)")


if __name__ == "__main__":
    main()
