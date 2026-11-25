#!/usr/bin/env python3
"""Generate self-contained HTML report (srcfc_report.html) with inline SVG charts."""

from __future__ import annotations

import argparse
import html
import json
import math
import sys
from pathlib import Path

STUDY_DIR = Path(__file__).resolve().parent

CASE_META = {
    "bl00": {"group": "read_l15", "desc": "COC L1.5 命中, 512B, 4KB stride, warmup, 225 MiB rd"},
    "bl01": {"group": "read_l15", "desc": "COC L1.5 命中, 256B, 256B dense, warmup, 225 MiB rd"},
    "bl04": {"group": "read_l15", "desc": "COC L1.5 命中, 64B, 4KB stride, warmup, 225 MiB rd"},
    "b02":  {"group": "read_l2",  "desc": "L2 驻留 (60MB), 256B, 4KB stride, warmup, 225 MiB rd"},
    "b03":  {"group": "read_l2",  "desc": "L2 驻留 (120MB), 128B, 4KB stride, warmup, 225 MiB rd"},
    "o05":  {"group": "read_l2",  "desc": "L2 驻留 (90MB), 256B ndnz_v3, warmup, 360 MiB rd"},
    "m11":  {"group": "read_l2",  "desc": "L2 驻留 (30MB), 128B nz_v2, warmup, 240 MiB rd"},
    "ll17": {"group": "read_l2",  "desc": "冷大跨步 HBM, 128B nz_v2, 无 warmup, 210 MiB rd"},
    "af01": {"group": "rw_mix",   "desc": "冷读+写 HBM, 256B nz, 无 warmup, 103+103 MiB"},
    "af02": {"group": "rw_mix",   "desc": "冷读+写 HBM, 128B nz, 无 warmup, 102+102 MiB"},
    "af03": {"group": "rw_mix",   "desc": "冷读+写 HBM, 64B nz, 无 warmup, 102+102 MiB"},
    "g01":  {"group": "rw_mix",   "desc": "L2 读+写, 256B nz, warmup, 236+236 MiB"},
    "g02":  {"group": "rw_mix",   "desc": "L2 读+写, 128B nz, warmup, 232+232 MiB"},
    "d07":  {"group": "write",    "desc": "纯写密集 256B, 无 warmup, 180 MiB wr"},
    "d08":  {"group": "write",    "desc": "纯写 4KB 跨步 256B, 无 warmup, 180 MiB wr"},
    "e06":  {"group": "write",    "desc": "脏回写压力 256B, 240MB warmup, 120 MiB wr"},
    "e07":  {"group": "write",    "desc": "脏回写压力 128B, 120MB warmup, 60 MiB wr"},
}

GROUPS = [
    ("read_l15", "纯读用例（COC L1.5 命中）", ["bl00", "bl01", "bl04"]),
    ("read_l2",  "纯读用例（无 COC 命中：L2 驻留 / HBM 冷读）", ["b02", "b03", "o05", "m11", "ll17"]),
    ("rw_mix",   "读写混合用例（nz：50% 读 + 50% 写）", ["af01", "af02", "af03", "g01", "g02"]),
    ("write",    "纯写用例（aic_access：纯写 / 脏回写压力）", ["d07", "d08", "e06", "e07"]),
]

ALL_CASE_ORDER = [c for _, _, cs in GROUPS for c in cs]
READ_CASES = ["bl00", "bl01", "bl04", "b02", "b03", "o05", "m11", "ll17", "af01", "af02", "af03", "g01", "g02"]
WRITE_CASES = ["af01", "af02", "af03", "g01", "g02", "d07", "d08", "e06", "e07"]

CFG_ORDER = ["off", "cbusy", "srcfc", "cbusy_srcfc", "dfw_v3"]
CFG_LABEL = {
    "off": "off",
    "cbusy": "cbusy",
    "srcfc": "srcfc",
    "cbusy_srcfc": "cbusy+srcfc",
    "dfw_v3": "dfw_v3",
}
CFG_COLOR = {
    "off": "#64748b",
    "cbusy": "#2563eb",
    "srcfc": "#d97706",
    "cbusy_srcfc": "#7c3aed",
    "dfw_v3": "#059669",
}


def pct_delta(val: float, base: float) -> float:
    if base <= 0:
        return 0.0
    return 100.0 * (val - base) / base


def fmt_delta(d: float, lower_is_better: bool = False) -> tuple[str, str]:
    sign = "+" if d > 0 else ""
    txt = f"{sign}{d:.2f}%"
    if abs(d) < 0.5:
        return txt, "neutral"
    good = (d < 0) if lower_is_better else (d > 0)
    return txt, ("good" if good else "bad")


def geomean(vals: list[float]) -> float:
    pos = [v for v in vals if v > 0]
    if not pos:
        return 1.0
    return math.exp(sum(math.log(v) for v in pos) / len(pos))


def fmt_int(v: object) -> str:
    try:
        return f"{int(round(float(v))):,}"
    except (TypeError, ValueError):
        return "—"


def nice_step(vmax: float, target_ticks: int = 5) -> float:
    raw = max(vmax, 1e-6) / max(1, target_ticks)
    mag = 10.0 ** math.floor(math.log10(raw))
    norm = raw / mag
    if norm <= 1.0:
        return 1.0 * mag
    if norm <= 2.0:
        return 2.0 * mag
    if norm <= 2.5:
        return 2.5 * mag
    if norm <= 5.0:
        return 5.0 * mag
    return 10.0 * mag


def svg_grouped_bars(
    title: str,
    cases: list[str],
    series_cfgs: list[str],
    values: dict[str, dict[str, float]],
    y_label: str,
    ref_line: float | None = None,
    y_min: float = 0.0,
    y_max: float | None = None,
    fmt_val: str = "{:.1f}",
    group_splits: list[tuple[int, str]] | None = None,
    height: int = 360,
) -> str:
    width = 1120
    pad_l, pad_r, pad_t, pad_b = 64, 24, 52, 62
    plot_w = width - pad_l - pad_r
    plot_h = height - pad_t - pad_b

    all_v = [values[c][cfg] for c in cases for cfg in series_cfgs if cfg in values.get(c, {})]
    if not all_v:
        return "<p>无图表数据。</p>"
    raw_max = y_max if y_max is not None else max(all_v) * 1.10
    if ref_line is not None:
        raw_max = max(raw_max, ref_line * 1.08)
    if raw_max <= y_min:
        raw_max = y_min + 1.0
    step = nice_step(raw_max - y_min, target_ticks=5)
    vmax = y_min + math.ceil((raw_max - y_min) / step) * step

    def sy(v: float) -> float:
        frac = (v - y_min) / (vmax - y_min)
        frac = max(0.0, min(1.0, frac))
        return pad_t + plot_h * (1.0 - frac)

    n = len(cases)
    m = len(series_cfgs)
    slot_w = plot_w / max(1, n)
    bar_gap = 2.0
    group_pad = max(6.0, slot_w * 0.14)
    bar_w = max(4.0, (slot_w - 2 * group_pad - (m - 1) * bar_gap) / max(1, m))

    out = [
        f'<svg viewBox="0 0 {width} {height}" width="100%" class="chart-svg" role="img" aria-label="{html.escape(title)}">',
        f'<rect x="0" y="0" width="{width}" height="{height}" fill="#ffffff" rx="8"/>',
        f'<text x="{pad_l}" y="24" font-size="14" font-weight="600" fill="#0f172a">{html.escape(title)}</text>',
    ]

    # Legend top-right
    lx = width - pad_r
    for cfg in reversed(series_cfgs):
        lbl = CFG_LABEL[cfg]
        lw = len(lbl) * 7.5 + 24
        lx -= lw
        out.append(f'<rect x="{lx:.1f}" y="12" width="11" height="11" rx="2" fill="{CFG_COLOR[cfg]}"/>')
        out.append(f'<text x="{lx + 15:.1f}" y="22" font-size="11.5" fill="#334155">{html.escape(lbl)}</text>')

    # Horizontal gridlines (clean rounded steps)
    n_ticks = max(1, int(round((vmax - y_min) / step)))
    for i in range(n_ticks + 1):
        val = y_min + step * i
        y = sy(val)
        out.append(f'<line x1="{pad_l}" y1="{y:.1f}" x2="{width - pad_r}" y2="{y:.1f}" stroke="#e2e8f0" stroke-width="1"/>')
        lbl_txt = f"{val:,.0f}" if step >= 1.0 else f"{val:,.1f}"
        out.append(f'<text x="{pad_l - 8}" y="{y + 4:.1f}" text-anchor="end" font-size="11" fill="#64748b">{lbl_txt}</text>')

    # Y axis label
    out.append(
        f'<text x="16" y="{pad_t + plot_h / 2:.1f}" font-size="11.5" fill="#475569" '
        f'transform="rotate(-90 16 {pad_t + plot_h / 2:.1f})" text-anchor="middle">{html.escape(y_label)}</text>'
    )

    # Group separator lines & headers
    if group_splits:
        for idx, glabel in group_splits:
            if idx > 0:
                gx = pad_l + idx * slot_w
                out.append(f'<line x1="{gx:.1f}" y1="{pad_t}" x2="{gx:.1f}" y2="{pad_t + plot_h}" stroke="#cbd5e1" stroke-dasharray="4 3" stroke-width="1"/>')
            next_idx = n
            for jdx, _ in group_splits:
                if jdx > idx:
                    next_idx = min(next_idx, jdx)
            cx = pad_l + (idx + next_idx) * 0.5 * slot_w
            out.append(f'<text x="{cx:.1f}" y="{pad_t - 6}" text-anchor="middle" font-size="10.5" fill="#64748b">{html.escape(glabel)}</text>')

    # Reference line (e.g. 100%)
    if ref_line is not None:
        ry = sy(ref_line)
        out.append(f'<line x1="{pad_l}" y1="{ry:.1f}" x2="{width - pad_r}" y2="{ry:.1f}" stroke="#475569" stroke-dasharray="5 3" stroke-width="1.3"/>')

    # Bars
    y0 = sy(y_min)
    for i, c in enumerate(cases):
        x_base = pad_l + i * slot_w + group_pad
        for j, cfg in enumerate(series_cfgs):
            v = values.get(c, {}).get(cfg, 0.0)
            bx = x_base + j * (bar_w + bar_gap)
            by = sy(v)
            bh = max(0.5, y0 - by)
            tip = f"{c} | {CFG_LABEL[cfg]}: {fmt_val.format(v)}"
            out.append(
                f'<rect x="{bx:.1f}" y="{by:.1f}" width="{bar_w:.1f}" height="{bh:.1f}" '
                f'fill="{CFG_COLOR[cfg]}" rx="1.5"><title>{html.escape(tip)}</title></rect>'
            )
        cx = pad_l + (i + 0.5) * slot_w
        out.append(f'<text x="{cx:.1f}" y="{pad_t + plot_h + 18}" text-anchor="middle" font-size="11.5" font-weight="500" fill="#1e293b">{html.escape(c)}</text>')

    # X axis baseline
    out.append(f'<line x1="{pad_l}" y1="{y0:.1f}" x2="{width - pad_r}" y2="{y0:.1f}" stroke="#94a3b8" stroke-width="1"/>')
    out.append("</svg>")
    return "\n".join(out)


def svg_dfw_level_stack(cases: list[str], dfw_rows: dict[str, dict[str, object]]) -> str:
    width, height = 1120, 290
    pad_l, pad_r, pad_t, pad_b = 64, 24, 48, 52
    plot_w = width - pad_l - pad_r
    plot_h = height - pad_t - pad_b
    lv_colors = ["#cbd5e1", "#fbbf24", "#f97316", "#dc2626"]
    lv_labels = ["Lv0 (<320)", "Lv1 (320-511)", "Lv2 (512-1023)", "Lv3 (>=1024)"]
    slot_w = plot_w / max(1, len(cases))
    bar_w = max(14.0, slot_w * 0.58)

    out = [
        f'<svg viewBox="0 0 {width} {height}" width="100%" class="chart-svg" role="img" aria-label="dfw_v3 3DIO 水位占比分布">',
        f'<rect x="0" y="0" width="{width}" height="{height}" fill="#ffffff" rx="8"/>',
        f'<text x="{pad_l}" y="24" font-size="14" font-weight="600" fill="#0f172a">dfw_v3 各用例 3DIO 顶侧读 DAT 水位分布（dfwLvHist0..3 占比，%）</text>',
    ]
    lx = width - pad_r
    for lbl, col in reversed(list(zip(lv_labels, lv_colors))):
        lw = len(lbl) * 6.8 + 24
        lx -= lw
        out.append(f'<rect x="{lx:.1f}" y="12" width="11" height="11" rx="2" fill="{col}"/>')
        out.append(f'<text x="{lx + 15:.1f}" y="22" font-size="11" fill="#334155">{html.escape(lbl)}</text>')

    for pct in (0, 25, 50, 75, 100):
        y = pad_t + plot_h * (1.0 - pct / 100.0)
        out.append(f'<line x1="{pad_l}" y1="{y:.1f}" x2="{width - pad_r}" y2="{y:.1f}" stroke="#e2e8f0" stroke-width="1"/>')
        out.append(f'<text x="{pad_l - 8}" y="{y + 4:.1f}" text-anchor="end" font-size="11" fill="#64748b">{pct}%</text>')

    for i, c in enumerate(cases):
        r = dfw_rows.get(c, {})
        counts = [float(r.get(f"dfw_lv{k}", 0)) for k in range(4)]
        tot = sum(counts)
        bx = pad_l + i * slot_w + (slot_w - bar_w) / 2.0
        if tot > 0:
            y_cur = pad_t + plot_h
            for k in range(4):
                frac = counts[k] / tot
                bh = plot_h * frac
                if bh > 0.3:
                    y_cur -= bh
                    tip = f"{c} {lv_labels[k]}: {int(counts[k]):,} ({100 * frac:.2f}%)"
                    out.append(f'<rect x="{bx:.1f}" y="{y_cur:.1f}" width="{bar_w:.1f}" height="{bh:.1f}" fill="{lv_colors[k]}"><title>{html.escape(tip)}</title></rect>')
        else:
            out.append(f'<text x="{bx + bar_w / 2:.1f}" y="{pad_t + plot_h - 6}" text-anchor="middle" font-size="9.5" fill="#94a3b8">无3DIO读</text>')
        cx = pad_l + (i + 0.5) * slot_w
        out.append(f'<text x="{cx:.1f}" y="{pad_t + plot_h + 18}" text-anchor="middle" font-size="11.5" font-weight="500" fill="#1e293b">{html.escape(c)}</text>')

    out.append(f'<line x1="{pad_l}" y1="{pad_t + plot_h}" x2="{width - pad_r}" y2="{pad_t + plot_h}" stroke="#94a3b8" stroke-width="1"/>')
    out.append("</svg>")
    return "\n".join(out)


def build_group_table(group_title: str, cases: list[str], results: dict[str, dict[str, dict[str, object]]], show_rd: bool, show_wr: bool) -> str:
    rows_html = []
    for c in cases:
        off_r = results["off"][c]
        off_ns = float(off_r["sim_ns"])
        warm_ns = float(off_r.get("warmup_ns", 0.0))
        off_rd = float(off_r["rd_GBs"])
        off_wr = float(off_r["wr_GBs"])
        desc = CASE_META[c]["desc"]

        cells = [
            f'<td class="case-col"><strong>{c}</strong><div class="sub">{html.escape(desc)}</div></td>',
            f'<td class="num">{warm_ns:,.1f}</td>' if warm_ns > 0 else '<td class="num muted">0</td>',
        ]
        # Makespan columns
        for cfg in CFG_ORDER:
            r = results[cfg][c]
            ns = float(r["sim_ns"])
            if cfg == "off":
                cells.append(f'<td class="num base-col">{ns:,.1f}</td>')
            else:
                d = pct_delta(ns, off_ns)
                dt, cls = fmt_delta(d, lower_is_better=True)
                cells.append(f'<td class="num">{ns:,.1f}<div class="delta {cls}">{dt}</div></td>')
        # Read BW columns
        if show_rd:
            for cfg in CFG_ORDER:
                r = results[cfg][c]
                bw = float(r["rd_GBs"])
                if cfg == "off":
                    cells.append(f'<td class="num base-col">{bw:,.1f}</td>')
                else:
                    d = pct_delta(bw, off_rd)
                    dt, cls = fmt_delta(d, lower_is_better=False)
                    cells.append(f'<td class="num">{bw:,.1f}<div class="delta {cls}">{dt}</div></td>')
        # Write BW columns
        if show_wr:
            for cfg in CFG_ORDER:
                r = results[cfg][c]
                bw = float(r["wr_GBs"])
                if cfg == "off":
                    cells.append(f'<td class="num base-col">{bw:,.1f}</td>')
                else:
                    d = pct_delta(bw, off_wr)
                    dt, cls = fmt_delta(d, lower_is_better=False)
                    cells.append(f'<td class="num">{bw:,.1f}<div class="delta {cls}">{dt}</div></td>')
        rows_html.append("<tr>" + "".join(cells) + "</tr>")

    # Group geometric mean row
    gm_cells = ['<td class="case-col"><strong>本组几何均值 / 比值</strong></td>', '<td class="num muted">—</td>']
    for cfg in CFG_ORDER:
        if cfg == "off":
            gm_cells.append('<td class="num base-col">100.0%</td>')
        else:
            ratios = [float(results[cfg][c]["sim_ns"]) / float(results["off"][c]["sim_ns"]) for c in cases if float(results["off"][c]["sim_ns"]) > 0]
            gm = 100.0 * (geomean(ratios) - 1.0)
            dt, cls = fmt_delta(gm, lower_is_better=True)
            gm_cells.append(f'<td class="num"><strong>{100.0 * geomean(ratios):.2f}%</strong><div class="delta {cls}">{dt}</div></td>')
    if show_rd:
        for cfg in CFG_ORDER:
            if cfg == "off":
                gm_cells.append('<td class="num base-col">100.0%</td>')
            else:
                ratios = [float(results[cfg][c]["rd_GBs"]) / float(results["off"][c]["rd_GBs"]) for c in cases if float(results["off"][c]["rd_GBs"]) > 0]
                gm = 100.0 * (geomean(ratios) - 1.0)
                dt, cls = fmt_delta(gm, lower_is_better=False)
                gm_cells.append(f'<td class="num"><strong>{100.0 * geomean(ratios):.2f}%</strong><div class="delta {cls}">{dt}</div></td>')
    if show_wr:
        for cfg in CFG_ORDER:
            if cfg == "off":
                gm_cells.append('<td class="num base-col">100.0%</td>')
            else:
                ratios = [float(results[cfg][c]["wr_GBs"]) / float(results["off"][c]["wr_GBs"]) for c in cases if float(results["off"][c]["wr_GBs"]) > 0]
                gm = 100.0 * (geomean(ratios) - 1.0)
                dt, cls = fmt_delta(gm, lower_is_better=False)
                gm_cells.append(f'<td class="num"><strong>{100.0 * geomean(ratios):.2f}%</strong><div class="delta {cls}">{dt}</div></td>')
    rows_html.append('<tr class="summary-row">' + "".join(gm_cells) + "</tr>")

    top_headers = ['<th rowspan="2">用例与说明</th>', '<th rowspan="2">warmup<br/>(ns)</th>', '<th colspan="5" class="grp-hdr">Makespan — simulatedNs (ns，越低越好)</th>']
    if show_rd:
        top_headers.append('<th colspan="5" class="grp-hdr">读带宽 (GB/s，越高越好)</th>')
    if show_wr:
        top_headers.append('<th colspan="5" class="grp-hdr">写带宽 (GB/s，越高越好)</th>')

    sub_headers = []
    n_metric_groups = 1 + int(show_rd) + int(show_wr)
    for _ in range(n_metric_groups):
        for cfg in CFG_ORDER:
            sub_headers.append(f'<th class="num">{CFG_LABEL[cfg]}</th>')

    return f"""
    <div class="card">
      <h3>{html.escape(group_title)}</h3>
      <div class="table-wrap">
        <table>
          <thead>
            <tr>{''.join(top_headers)}</tr>
            <tr>{''.join(sub_headers)}</tr>
          </thead>
          <tbody>
            {''.join(rows_html)}
          </tbody>
        </table>
      </div>
    </div>
    """


def generate_html(data: dict[str, object]) -> str:
    results: dict[str, dict[str, dict[str, object]]] = data["results"]  # type: ignore[assignment]
    verify: dict[str, object] = data.get("verification", {})  # type: ignore[assignment]

    # Overall KPI metrics vs off
    kpi_cards = []
    for cfg in CFG_ORDER[1:]:
        ms_ratios = [float(results[cfg][c]["sim_ns"]) / float(results["off"][c]["sim_ns"]) for c in ALL_CASE_ORDER]
        rd_ratios = [float(results[cfg][c]["rd_GBs"]) / float(results["off"][c]["rd_GBs"]) for c in READ_CASES]
        wr_ratios = [float(results[cfg][c]["wr_GBs"]) / float(results["off"][c]["wr_GBs"]) for c in WRITE_CASES]
        ms_gm = 100.0 * (geomean(ms_ratios) - 1.0)
        rd_gm = 100.0 * (geomean(rd_ratios) - 1.0)
        wr_gm = 100.0 * (geomean(wr_ratios) - 1.0)
        faster = sum(1 for r in ms_ratios if r < 0.995)
        slower = sum(1 for r in ms_ratios if r > 1.005)
        flat = len(ms_ratios) - faster - slower
        ms_txt, ms_cls = fmt_delta(ms_gm, lower_is_better=True)
        rd_txt, rd_cls = fmt_delta(rd_gm, lower_is_better=False)
        wr_txt, wr_cls = fmt_delta(wr_gm, lower_is_better=False)
        kpi_cards.append(f"""
        <div class="kpi" style="border-top: 4px solid {CFG_COLOR[cfg]}">
          <div class="kpi-title">{CFG_LABEL[cfg]} <span class="muted">vs off</span></div>
          <div class="kpi-main {ms_cls}">{ms_txt} <span class="kpi-unit">Makespan 几何均值</span></div>
          <div class="kpi-sub">读带宽几何均值：<span class="{rd_cls}"><strong>{rd_txt}</strong></span>（13 读用例）</div>
          <div class="kpi-sub">写带宽几何均值：<span class="{wr_cls}"><strong>{wr_txt}</strong></span>（9 写用例）</div>
          <div class="kpi-sub">用例分布：<span class="good">{faster} 加速</span> · <span class="neutral">{flat} 持平</span> · <span class="bad">{slower} 变慢</span></div>
        </div>
        """)

    # SVG Chart 1: Relative Makespan (% of off)
    rel_ms: dict[str, dict[str, float]] = {}
    for c in ALL_CASE_ORDER:
        base = float(results["off"][c]["sim_ns"])
        rel_ms[c] = {cfg: 100.0 * float(results[cfg][c]["sim_ns"]) / base for cfg in CFG_ORDER[1:]}
    chart_ms = svg_grouped_bars(
        "图 1：17 个 microbench 用例相对 Makespan 对比（off = 100%，越低越好）",
        ALL_CASE_ORDER,
        CFG_ORDER[1:],
        rel_ms,
        "相对 Makespan (% of off)",
        ref_line=100.0,
        y_min=0.0,
        fmt_val="{:.2f}%",
        group_splits=[(0, "L1.5 读"), (3, "L2/HBM 读"), (8, "读写混合"), (13, "纯写")],
        height=370,
    )

    # SVG Chart 2: Read Bandwidth (GB/s)
    rd_bw_map = {c: {cfg: float(results[cfg][c]["rd_GBs"]) for cfg in CFG_ORDER} for c in READ_CASES}
    chart_rd = svg_grouped_bars(
        "图 2：13 个含读流量用例的读带宽对比（GB/s，越高越好）",
        READ_CASES,
        CFG_ORDER,
        rd_bw_map,
        "读带宽 (GB/s)",
        group_splits=[(0, "L1.5 读"), (3, "L2/HBM 读"), (8, "读写混合")],
        height=350,
    )

    # SVG Chart 3: Write Bandwidth (GB/s)
    wr_bw_map = {c: {cfg: float(results[cfg][c]["wr_GBs"]) for cfg in CFG_ORDER} for c in WRITE_CASES}
    chart_wr = svg_grouped_bars(
        "图 3：9 个含写流量用例的写带宽对比（GB/s，越高越好）",
        WRITE_CASES,
        CFG_ORDER,
        wr_bw_map,
        "写带宽 (GB/s)",
        group_splits=[(0, "读写混合"), (5, "纯写")],
        height=340,
    )

    # SVG Chart 4: dfw_v3 3DIO level histogram
    chart_lv = svg_dfw_level_stack(ALL_CASE_ORDER, results["dfw_v3"])

    # Four group tables
    tables_html = [
        build_group_table("表 1：纯读用例 — COC L1.5 命中（coc.p_tag_always_hit=1）", GROUPS[0][2], results, show_rd=True, show_wr=False),
        build_group_table("表 2：纯读用例 — 无 COC 命中（L2 驻留 / HBM 冷读）", GROUPS[1][2], results, show_rd=True, show_wr=False),
        build_group_table("表 3：读写混合用例（nz，读 + 写双指标）", GROUPS[2][2], results, show_rd=True, show_wr=True),
        build_group_table("表 4：纯写用例（aic_access，写指标）", GROUPS[3][2], results, show_rd=False, show_wr=True),
    ]

    # DFW diagnostics table
    dfw_diag_rows = []
    for c in ALL_CASE_ORDER:
        r = results["dfw_v3"][c]
        inv_ok = all(int(r.get(k, -1)) == 0 for k in ("dfw_pool_mismatch", "dfw_txn_residual", "dfw_residual", "dfw_owed_end"))
        badge = '<span class="badge pass">PASS (0/0/0/0)</span>' if inv_ok else '<span class="badge fail">FAIL</span>'
        lv_tot = sum(int(r.get(f"dfw_lv{k}", 0)) for k in range(4))
        lv_busy_pct = (100.0 * sum(int(r.get(f"dfw_lv{k}", 0)) for k in range(1, 4)) / lv_tot) if lv_tot > 0 else 0.0
        dfw_diag_rows.append(f"""
        <tr>
          <td><strong>{c}</strong></td>
          <td class="num">{badge}</td>
          <td class="num">{fmt_int(r.get('dfw_mark_flips', 0))}</td>
          <td class="num">{fmt_int(r.get('dfw_l15_timeouts', 0))}</td>
          <td class="num">{fmt_int(r.get('dfw_mispredict', 0))}</td>
          <td class="num">{fmt_int(r.get('dfw_l15_issues', 0))}</td>
          <td class="num">{fmt_int(r.get('dfw_l15_marked', 0))}</td>
          <td class="num">{fmt_int(r.get('dfw_rd_borrow', 0))}</td>
          <td class="num">{fmt_int(r.get('dfw_wr_borrow', 0))}</td>
          <td class="num">{fmt_int(r.get('dfw_closed_cyc', 0))}</td>
          <td class="num">{fmt_int(r.get('dfw_owed_max', 0))}</td>
          <td class="num">{lv_busy_pct:.2f}%</td>
          <td class="num">{fmt_int(r.get('dfw_wq_max', 0))}</td>
          <td class="num">{float(r.get('dfw_first_busy_ns', 0.0)):,.1f}</td>
        </tr>
        """)

    # Existing mechanisms activation table (cbusy / srcfc / cbusy+srcfc)
    act_rows = []
    for c in ALL_CASE_ORDER:
        rc = results["cbusy"][c]
        rs = results["srcfc"][c]
        rcs = results["cbusy_srcfc"][c]
        ro = results["off"][c]
        rd_dfw = results["dfw_v3"][c]
        act_rows.append(f"""
        <tr>
          <td><strong>{c}</strong></td>
          <td class="num">{fmt_int(rc.get('dio_cbusy_marks', 0))}</td>
          <td class="num">{fmt_int(rc.get('cbusy_updates', 0))}</td>
          <td class="num">{fmt_int(rc.get('cbusy_stalls', 0))}</td>
          <td class="num">{fmt_int(rs.get('flowctrl_blocks', 0))}</td>
          <td class="num">{fmt_int(rcs.get('flowctrl_blocks', 0))}</td>
          <td class="num">{float(ro.get('rd_lat_ns', 0)):,.1f} / {float(rd_dfw.get('rd_lat_ns', 0)):,.1f}</td>
          <td class="num">{float(ro.get('wr_lat_ns', 0)):,.1f} / {float(rd_dfw.get('wr_lat_ns', 0)):,.1f}</td>
        </tr>
        """)

    # Verification banner pills
    off_bit_ok = verify.get("off_bit_identical", False)
    dfw_inv_ok = verify.get("dfw_invariants_ok", False)
    srcfc_nz = verify.get("srcfc_nonzero_cases", 0)
    cb_srcfc_nz = verify.get("cbusy_srcfc_nonzero_cases", 0)

    # Auto-generated quantitative findings
    def group_geomean_pct(cfg: str, cs: list[str], key: str) -> float:
        ratios = [float(results[cfg][c][key]) / float(results["off"][c][key]) for c in cs if float(results["off"][c][key]) > 0]
        return 100.0 * (geomean(ratios) - 1.0)

    findings = []
    for cfg in CFG_ORDER[1:]:
        parts = []
        for gid, gname, cs in GROUPS:
            g_ms = group_geomean_pct(cfg, cs, "sim_ns")
            parts.append(f"{gname.split('（')[0]}({gid}) {g_ms:+.2f}%")
        best_c = min(ALL_CASE_ORDER, key=lambda c: float(results[cfg][c]["sim_ns"]) / float(results["off"][c]["sim_ns"]))
        worst_c = max(ALL_CASE_ORDER, key=lambda c: float(results[cfg][c]["sim_ns"]) / float(results["off"][c]["sim_ns"]))
        best_d = pct_delta(float(results[cfg][best_c]["sim_ns"]), float(results["off"][best_c]["sim_ns"]))
        worst_d = pct_delta(float(results[cfg][worst_c]["sim_ns"]), float(results["off"][worst_c]["sim_ns"]))
        findings.append(
            f"<li><strong>{CFG_LABEL[cfg]}</strong>：分场景 Makespan 几何均值变化 — "
            + "；".join(parts)
            + f"。最优用例 <code>{best_c}</code>（{best_d:+.2f}%），最差用例 <code>{worst_c}</code>（{worst_d:+.2f}%）。</li>"
        )

    return f"""<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="utf-8"/>
<meta name="viewport" content="width=device-width, initial-scale=1"/>
<title>DV200 Microbench 源端流控研究报告</title>
<style>
  :root {{
    --bg: #f8fafc; --card: #ffffff; --text: #0f172a; --muted: #64748b;
    --border: #e2e8f0; --good: #047857; --bad: #b91c1c; --neutral: #64748b;
  }}
  * {{ box-sizing: border-box; }}
  body {{
    margin: 0; padding: 24px 28px 60px; background: var(--bg); color: var(--text);
    font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", "PingFang SC", "Noto Sans CJK SC", sans-serif;
    line-height: 1.55; font-size: 14px;
  }}
  .container {{ max-width: 1260px; margin: 0 auto; }}
  h1 {{ margin: 0 0 6px; font-size: 24px; letter-spacing: -0.01em; }}
  h2 {{ margin: 28px 0 12px; font-size: 18px; border-bottom: 2px solid #cbd5e1; padding-bottom: 6px; }}
  h3 {{ margin: 0 0 10px; font-size: 15px; color: #1e293b; }}
  .subtitle {{ color: var(--muted); margin-bottom: 16px; }}
  .pills {{ display: flex; flex-wrap: wrap; gap: 8px; margin-bottom: 18px; }}
  .pill {{ padding: 4px 10px; border-radius: 999px; font-size: 12px; font-weight: 600; background: #e2e8f0; color: #334155; }}
  .pill.pass {{ background: #dcfce7; color: #166534; }}
  .pill.fail {{ background: #fee2e2; color: #991b1b; }}
  .kpi-grid {{ display: grid; grid-template-columns: repeat(auto-fit, minmax(250px, 1fr)); gap: 14px; margin-bottom: 18px; }}
  .kpi {{ background: var(--card); border: 1px solid var(--border); border-radius: 8px; padding: 14px 16px; box-shadow: 0 1px 2px rgba(15,23,42,.04); }}
  .kpi-title {{ font-size: 13px; font-weight: 600; color: #334155; margin-bottom: 4px; }}
  .kpi-main {{ font-size: 22px; font-weight: 700; margin-bottom: 6px; }}
  .kpi-unit {{ font-size: 12px; font-weight: 500; color: var(--muted); }}
  .kpi-sub {{ font-size: 12.5px; color: #475569; margin: 2px 0; }}
  .card {{ background: var(--card); border: 1px solid var(--border); border-radius: 8px; padding: 16px 18px; margin-bottom: 16px; box-shadow: 0 1px 2px rgba(15,23,42,.04); }}
  .grid-2 {{ display: grid; grid-template-columns: repeat(auto-fit, minmax(460px, 1fr)); gap: 16px; }}
  .table-wrap {{ overflow-x: auto; }}
  table {{ width: 100%; border-collapse: collapse; font-size: 12.5px; }}
  th, td {{ padding: 6px 8px; border-bottom: 1px solid var(--border); white-space: nowrap; }}
  th {{ background: #f1f5f9; color: #334155; font-weight: 600; text-align: left; }}
  th.grp-hdr {{ text-align: center; border-left: 1px solid #cbd5e1; }}
  th.num, td.num {{ text-align: right; font-variant-numeric: tabular-nums; }}
  td.base-col {{ background: #f8fafc; border-left: 1px solid #e2e8f0; }}
  td.case-col {{ min-width: 210px; white-space: normal; }}
  .sub {{ font-size: 11px; color: var(--muted); }}
  .delta {{ font-size: 11px; font-weight: 600; }}
  .good {{ color: var(--good); }}
  .bad {{ color: var(--bad); }}
  .neutral, .muted {{ color: var(--neutral); }}
  tr.summary-row td {{ background: #f1f5f9; border-top: 2px solid #cbd5e1; font-weight: 600; }}
  .badge {{ display: inline-block; padding: 2px 7px; border-radius: 4px; font-size: 11px; font-weight: 600; }}
  .badge.pass {{ background: #dcfce7; color: #166534; }}
  .badge.fail {{ background: #fee2e2; color: #991b1b; }}
  .chart-svg {{ display: block; border: 1px solid var(--border); border-radius: 8px; margin-bottom: 16px; background: #fff; }}
  code {{ background: #f1f5f9; padding: 1px 5px; border-radius: 4px; font-size: 12px; font-family: ui-monospace, SFMono-Regular, Menlo, monospace; }}
  ul {{ margin: 6px 0 6px 20px; padding: 0; }}
  li {{ margin: 4px 0; }}
  .note {{ background: #fffbeb; border-left: 4px solid #d97706; padding: 10px 14px; border-radius: 4px; font-size: 13px; color: #78350f; margin-top: 10px; }}
</style>
</head>
<body>
<div class="container">
  <h1>DV200 Microbench 源端流控对比研究报告</h1>
  <div class="subtitle">
    实验平台：MoonSim DV200（60 AIC @ 1.5 GHz、6 Top Die @ 2.5 GHz、48×3DIO 链路、48 COC、1 Bottom Die @ 1.8 GHz、96 HA + L2 + HBM）｜
    用例集：17 个 DV200 Microbench｜配置：5 组确定性单次仿真（<code>off</code> / <code>cbusy</code> / <code>srcfc</code> / <code>cbusy+srcfc</code> / <code>dfw_v3</code>）
  </div>

  <div class="pills">
    <span class="pill {'pass' if off_bit_ok else 'fail'}">关闭逐位不变性 (off vs 改动前二进制): {'17/17 PASS' if off_bit_ok else 'CHECK'}</span>
    <span class="pill {'pass' if dfw_inv_ok else 'fail'}">dfw_v3 守恒不变式 (pool/txn/res/owed = 0): {'17/17 PASS' if dfw_inv_ok else 'CHECK'}</span>
    <span class="pill {'pass' if srcfc_nz > 0 else 'fail'}">srcfc 令牌桶触发 (FlowCtrlBlocks &gt; 0): {srcfc_nz}/17 用例</span>
    <span class="pill {'pass' if cb_srcfc_nz > 0 else 'fail'}">cbusy+srcfc 令牌桶触发: {cb_srcfc_nz}/17 用例</span>
    <span class="pill">Makespan 仅计 measured 段（剔除 warmupNs）</span>
  </div>

  <div class="kpi-grid">
    {''.join(kpi_cards)}
  </div>

  <h2>1. 流控机制与移植说明</h2>
  <div class="grid-2">
    <div class="card">
      <h3>现有源端流控机制（MoonSim 内建）</h3>
      <ul>
        <li><strong><code>off</code>（对照基线）</strong>：microbench 默认配置，可配流控全关；仅保留硬件结构性上限（读在途 <code>read_ostd_64b=512</code>、ROB 720、STB 720、NI 输入信用）。</li>
        <li><strong><code>cbusy</code>（AIC CBusy 读水线）</strong>：<code>CbusyThrottle</code>（<code>core-simulator/src/Biu.cpp</code>），开关 <code>core.cbusy_en=1</code>。每 64 个核周期按返回 DAT 上的 <code>cbusy</code>（0–3，由 3DIO/环路标记）滚动调整读在途上限：<code>512 / 384 / 256 / 128</code> 个 64 B 单元（步长 <code>128/88/88/164</code>），仅作用于读请求。</li>
        <li><strong><code>srcfc</code>（顶层环 NI 静态 REQ 令牌桶）</strong>：<code>ring::FlowCtrlState</code>（<code>FlowCtrl.h</code>）。在变体配置目录 <code>dv200_srcfc</code> 的两份 <code>parameter_AI_top/ring_cfg/Network_parameter{{0,1}}.csv_Req</code> 中启用 <code>flowCtrl_En true</code>，保持 <code>flowCtrl_Static_Rate 72</code>（72/128 = 0.5625 令牌/2.5 GHz 拍）与 <code>flowCtrl_Credit 4</code>，并将 <code>flowCtrl_Static_CS</code> 由 <code>0x55555 0</code> 修正为 <code>0xAA955 0</code>。<br/>
        <span class="muted">修正原因：顶层环 CS 9/10 为 RBIST/MN，导致 CS 11–19 的奇偶翻转；原掩码 <code>0x55555</code> 漏掉 5 个 AIC 注入站（11/13/15/17/19）并误伤 4 个 COC 站（12/14/16/18）；<code>0xAA955</code> 精确覆盖全部 10 个 AIC UP 站（0,2,4,6,8,11,13,15,17,19）且零覆盖 COC。</span></li>
        <li><strong><code>cbusy+srcfc</code></strong>：同时开启 <code>core.cbusy_en=1</code> 与上述顶层环 REQ 令牌桶。</li>
      </ul>
    </div>
    <div class="card">
      <h3><code>srcfc_dfw v3</code> 移植架构（与现有机制完全独立）</h3>
      <ul>
        <li><strong>独立旁路信号</strong>：在 <code>Transaction</code> / <code>LinkFlit</code> / ring <code>Flit</code> 新增独立字段 <code>dfwLevel</code> 与 <code>dfwSrc</code>，不复用现有 <code>cbusy</code>，底座保持 <code>off</code>（<code>cbusy_en=0</code>、令牌桶关闭）。</li>
        <li><strong>3DIO 顶侧监控（<code>Dio3d.cpp</code>）</strong>：每条 3DIO 链路挂一个 <code>DioMonitor</code>。E1：读 REQ 确认下行时 <code>cnt += beats</code>；E2：读 DAT 交到顶侧时先按阈值 <code>t1/t2/t3 = 40/64/128</code>（单位 8 beats，即 320/512/1024 beats）写 <code>dfwLevel</code>，再按 64 B 拍递减 <code>cnt</code>。</li>
        <li><strong>COC 标记与透传（<code>Coc.cpp</code>）</strong>：L1.5 always-hit 分支写 <code>dfwSrc = kDfwSrcCocL15 (3)</code>；miss 转发（<code>fromHome</code>）将 <code>dfwLevel</code> 复制到全部合并成员且清零 <code>dfwSrc</code>。</li>
        <li><strong>AIC/BIU 窗口准入（<code>SrcfcDfw.h</code> / <code>Biu.cpp</code> / <code>AiCore.cpp</code>）</strong>：注册 1.5 GHz <code>Clocked</code> tick，每拍执行 <code>end_cycle</code>(锁存上一拍水位) → <code>begin_cycle</code>(prescaler <code>hold_div=48</code> 递减 <code>hold=4</code>) → v3 定时器超时 → 写数据出口计数 → 读/写队列前瞻 16 发射。链路组 <code>G = (haPort + 7*die) % 8</code>，与 <code>DieEngine::localTarget</code> Interleave 一致。</li>
        <li><strong>v3 定稿参数</strong>：3DIO 读 <code>priv=24, pool=192, gate=1, hold=4, hold_div=48</code>；写 <code>wwin=32, wtot=384, wbusy=64, wq_at_dbid=true</code>；L1.5 读 <code>lwin=32, lfloor=3, lpool=36, lpred=2</code>（复位 L1.5 + <code>confirmed[G]</code> 确认位 + <code>ltmo=64ns / ltmode=1</code> 定时器 + <code>lsize=2</code> 尺寸门限）。</li>
      </ul>
    </div>
  </div>

  <div class="card">
    <h3>MoonSim 既有 <code>Bridge</code> CHI 通道隔离修复说明</h3>
    <p>在 60 核全量基准测试中发现，MoonSim 既有实现里 <code>Bridge::ready_</code> 与 <code>Bridge::toLink_</code>（容量 <code>kOutCap=2</code>）跨 <code>REQ/RSP/SNP/DAT</code> 四通道共用同一队列与 <code>deviceCredits</code>（与已按通道隔离的 <code>LinkGateway</code>、<code>Dio3d</code>、<code>HomeAgent</code>、<code>Coc</code> 不一致）。当 60 核 × 720 STB 写洪泛填满 <code>HomeAgent</code> 锁表（192）与 <code>rxReq</code>（16）时，<code>REQ</code> 队头阻塞并将 <code>DAT</code> 的 <code>deviceCredits</code> 压为 0，导致 <code>NCBWrData</code> 无法送达 <code>HomeAgent</code>，引发 <code>d07/d08/e06/e07/af02/g02</code> 六个写密集用例的 CHI 协议死锁。本研究已先将 <code>Bridge::ready_</code> / <code>Bridge::toLink_</code> 修复为按 CHI 通道独立队列与独立信用（并在 <code>fabric_tests</code> 新增回归测试 <code>srcfc_dfw_bridge_per_channel_no_req_dat_deadlock</code>），再以修复后的无 <code>dfw</code> 代码二进制作为逐位对比基线完成全部 5 × 17 实验。</p>
  </div>

  <div class="card">
    <h3>移植到 MoonSim 时与参考实现（<code>bufferless-ring-noc</code>）的结构性差异</h3>
    <ul>
      <li><strong>TLM 事务级响应交付</strong>：MoonSim 的 AIC 为事务级模型，<code>CompData</code> 整笔送达 <code>Biu::onResponse</code>，因此按事务一次性循环调用 <code>on_read_beat</code> 共 <code>beats</code> 次，而非逐 64 B 拍在不同周期分别送达（水位为该事务所有 flit 的最大值 <code>max</code>）。</li>
      <li><strong>读写双队列各自前瞻 16</strong>：MoonSim 中读请求由 MTE2 进入 <code>readQ_</code>，写请求由 MTE3 经 store buffer 进入 <code>writeQ_</code>，两队列各自做深度 16 的前瞻（<code>writeQ_</code> 内禁止跨同 64 B cache line 写越序），而非参考实现中的单一读写混合指令序列。</li>
      <li><strong>发射点为无界适配器提交</strong>：一旦通过窗口准入，请求提交到 <code>TlmEndpoint::submit → Bridge::stage_</code> 即计入已发射，而不是在 NI 输入队列反压点阻塞。</li>
      <li><strong>写流程采用 <code>wq_at_dbid=true</code></strong>：MoonSim 的 CHI 写需先等 <code>DBIDResp</code> 才发 <code>NCBWrData</code>，因此在 <code>DBIDResp</code> 到达时累加 <code>wq += beats</code>，并在 <code>Bridge::inject</code> 实际将写数据 flit 注入 NI 时通过回调逐拍递减 <code>wq</code>；写窗口在 <code>Comp</code> 到达时释放。该 <code>wq_at_dbid=true</code> 路径在参考仓库中未曾实测验证。</li>
    </ul>
  </div>

  <h2>2. 性能对比图表（Inline SVG）</h2>
  {chart_ms}
  {chart_rd}
  {chart_wr}
  {chart_lv}

  <h2>3. 分场景详细性能数据（17 用例 × 5 配置）</h2>
  {''.join(tables_html)}

  <h2>4. 流控诊断与不变式核查</h2>
  <div class="card">
    <h3>表 5：<code>dfw_v3</code> 诊断指标与不变式检查</h3>
    <div class="table-wrap">
      <table>
        <thead>
          <tr>
            <th>用例</th>
            <th class="num">不变式<br/>(pm/txn/res/owed)</th>
            <th class="num">markFlips</th>
            <th class="num">l15Timeouts</th>
            <th class="num">mispredict</th>
            <th class="num">l15Issues</th>
            <th class="num">l15Marked</th>
            <th class="num">rdBorrow</th>
            <th class="num">wrBorrow</th>
            <th class="num">closedLinkCyc</th>
            <th class="num">owedMax</th>
            <th class="num">DAT lv≥1%</th>
            <th class="num">wqMax</th>
            <th class="num">firstBusyNs</th>
          </tr>
        </thead>
        <tbody>
          {''.join(dfw_diag_rows)}
        </tbody>
      </table>
    </div>
    <div class="note">
      <strong>v3（<code>lpred=2</code>）标记翻转行为说明</strong>：v3 将 <code>mark[G]</code> 复位为 L1.5 且 <code>confirmed[G]=0</code>。
      ① 对<strong>无 warmup 且请求 ≥128 B</strong> 的非 COC 读用例（<code>af01</code>、<code>af02</code>、<code>ll17</code>），因 <code>beats ≥ lsize(2)</code> 且未确认，首笔读走 3DIO 窗口（<code>l15Issues=0</code>、<code>mispredict=0</code>、<code>l15Timeouts=0</code>），首个未标记 DAT 返回时将每核 8 组 <code>mark[G]</code> 各翻转一次（60×8 = 480 次），随后全程走 3DIO；
      ② 对<strong>有 warmup</strong> 的非 COC 读用例（<code>b02</code>、<code>b03</code>、<code>o05</code>、<code>m11</code>、<code>g01</code>、<code>g02</code>），上述一次性翻转已在 warmup 阶段完成，measured 阶段 <code>markFlips=0</code>；
      ③ 对<strong>无 warmup 且 64 B</strong> 的 <code>af03</code>，<code>beats=1 &lt; lsize(2)</code> 导致初始 64 B 读暂归 L1.5 并启动 64 ns 定时器，64 ns 超时后自动翻回 3DIO；
      ④ 纯写用例（<code>d07</code>、<code>d08</code>、<code>e06</code>、<code>e07</code>）无读请求，所有 L1.5 诊断项均为 0；
      ⑤ L1.5 命中用例（<code>bl00</code>、<code>bl01</code>、<code>bl04</code>）在 warmup 内经 COC 标记 <code>dfwSrc=3</code> 确认 <code>confirmed[G]=1</code>，measured 阶段 100% 走独立 L1.5 窗口，零翻转、零误预测。
    </div>
  </div>

  <div class="card">
    <h3>表 6：现有机制激活诊断（<code>cbusy</code> / <code>srcfc</code> / <code>cbusy+srcfc</code>）与读写延迟对比</h3>
    <div class="table-wrap">
      <table>
        <thead>
          <tr>
            <th>用例</th>
            <th class="num">cbusy: dio3dCbusyMarks</th>
            <th class="num">cbusy: windowUpdates</th>
            <th class="num">cbusy: throttleStalls</th>
            <th class="num">srcfc: FlowCtrlBlocks</th>
            <th class="num">cbusy+srcfc: FlowCtrlBlocks</th>
            <th class="num">读平均延迟 ns<br/>(off / dfw_v3)</th>
            <th class="num">写平均延迟 ns<br/>(off / dfw_v3)</th>
          </tr>
        </thead>
        <tbody>
          {''.join(act_rows)}
        </tbody>
      </table>
    </div>
  </div>

  <h2>5. 关键发现、机制归因与证据边界</h2>
  <div class="grid-2">
    <div class="card">
      <h3>各配置整体表现摘要（几何均值 vs <code>off</code>）</h3>
      <ul>
        {''.join(findings)}
      </ul>
      <h3 style="margin-top:14px;">关键现象的微架构归因</h3>
      <ul>
        <li><strong>L1.5 命中与 L2 读（<code>dfw_v3</code> 显著领先）</strong>：<code>dfw_v3</code> 在 L1.5 组几何均值提速 <strong>7.40%</strong>（<code>bl01</code> 达 <strong>-14.67%</strong>，读带宽 <code>7,205 → 8,444 GB/s</code>），在 <code>b02</code> 提速 <strong>9.99%</strong>、<code>b03</code> 提速 <strong>3.35%</strong>。即便 3DIO 尚未触发 <code>lv ≥ 1</code>，独立 L1.5 窗口与分链路 <code>priv+pool</code> 窗口已有效抑制顶层环与 COC 过度注入：<code>bl01</code> 顶层环下环失败下降 61.6%（<code>162.8k → 62.5k</code>）、读延迟接近减半（<code>173.1 → 91.6 ns</code>）；<code>b02</code> 下环失败下降 59.2%、COC 锁表满下降 73.6%。</li>
        <li><strong>脏回写压力 <code>e06</code>（<code>dfw_v3</code> 提速 8.78%）</strong>：<code>off</code> 下 60 核写洪泛叠加 266,824 次脏回写，导致底层环 L1Swap 高达 <code>1,102,015</code> 拍、<code>haMergeFull = 478,413</code>、<code>dio3dTxBlocked = 193,238</code>、平均写延迟 <code>1,451 ns</code>；<code>dfw_v3</code> 写窗口控速后三者几乎归零（<code>4 / 0 / 0</code>），HBM 效率由 <code>0.552</code> 升至 <code>0.592</code>，写延迟降至 <code>199 ns</code>（下降 7.3 倍）。</li>
        <li><strong>无脏回写纯写 <code>d07/d08</code> 与读写混合 <code>af01–g02</code>（<code>dfw_v3</code> 偏保守）</strong>：在 <code>d07/d08</code>（L2 纯吸收写，无底层瓶颈）中，<code>wtot=384</code> 拍（仅 96 笔 256 B 写）配合 <code>wbusy=64</code> 提前截流，虽然把写延迟压低 5.3 倍（<code>869 → 165 ns</code>），但使单核在途写低于带宽时延积，导致 makespan 增加 12.0%–12.6%。在冷 HBM 读 <code>af01/af02/ll17</code> 中，较长的 HBM RTT 使 <code>dfwOwedBeats</code> 频繁越过未重调的 <code>t1=40</code>（320 beats）阈值（<code>af01</code> 45.2% DAT 处于 <code>lv≥1</code>，闭环 <code>10.3M</code> 核·链路拍），压低了 HBM 并行效率（<code>0.810 → 0.751</code>）。</li>
        <li><strong>现有机制 <code>cbusy</code> / <code>srcfc</code> / <code>cbusy+srcfc</code></strong>：单开 <code>cbusy</code> 仅作用于读，在无 3DIO 读的 L1.5 与纯写用例上与 <code>off</code> 逐位一致，全集略慢（<code>+0.45%</code>）；修正掩码 <code>0xAA955</code> 后的 <code>srcfc</code> 令牌桶在 16/17 用例上有效触发（仅 <code>o05</code> 注入率未及桶限），在 <code>bl01</code>（<code>-5.32%</code>）与 <code>e06</code>（<code>-1.48%</code>）获益；二者叠加 <code>cbusy+srcfc</code> 取得全 17 用例最优综合几何均值（<strong>-0.60%</strong>，其中 <code>bl01 -5.32%</code>、<code>b02 -4.50%</code>、<code>ll17 -3.79%</code>、<code>g01 -1.92%</code>）。</li>
      </ul>
    </div>
    <div class="card">
      <h3>证据边界与局限</h3>
      <ul>
        <li><strong>单次确定性仿真</strong>：每个（配置 × 用例）点为单次确定性运行（无随机扰动/多种子置信区间），结果反映确定性微架构行为。</li>
        <li><strong>参数未针对 MoonSim 重调</strong>：<code>dfw_v3</code> 的阈值（<code>t1/t2/t3 = 40/64/128</code>、<code>priv=24</code>、<code>pool=192</code>、<code>hold_div=48</code>、<code>wtot=384</code>、<code>wbusy=64</code> 等）直接沿用参考仓库 <code>bufferless-ring-noc</code> 定稿值，未按 MoonSim DV200 的实际 3DIO/L2/HBM RTT 与缓存深度重新寻优。<code>af01/ll17</code> 的 HBM 效率下降与 <code>d07/d08</code> 的写窗口偏紧均指向针对 MoonSim 参数重调的明确空间。</li>
        <li><strong>场景集结构差异</strong>：参考仓库 v3 调优基于多类混合/热点/长尾突发与 L1.5+3DIO 共存干扰场景；而 DV200 17 个 microbench 均为 60 核同步、DAW 高度均匀打散（<code>ha_cv ≈ 0.00–0.05</code>）且 L1.5 命中与 3DIO 流量分离的规则微基准，对多源头热点争抢与 L1.5/3DIO 混跑干扰的覆盖有限。</li>
        <li><strong>写退避与 TLM 近似</strong>：AIC 采用 TLM 事务级响应交付及 <code>wq_at_dbid=true</code> 写计数方式，在写密集与短突发场景下的瞬时排队动态可能与逐拍 RTL/cycle-accurate 生成器存在偏差。</li>
      </ul>
    </div>
  </div>
</div>
</body>
</html>
"""


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--input", type=Path, default=STUDY_DIR / "runs" / "study_results.json")
    p.add_argument("--output", type=Path, default=STUDY_DIR / "srcfc_report.html")
    args = p.parse_args()

    if not args.input.exists():
        print(f"ERROR: input JSON not found: {args.input}", file=sys.stderr)
        return 1
    data = json.loads(args.input.read_text())
    html_text = generate_html(data)
    args.output.write_text(html_text, encoding="utf-8")
    print(f"[report] Generated {args.output} ({len(html_text):,} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
