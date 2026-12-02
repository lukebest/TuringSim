#!/usr/bin/env python3
"""Generate the self-contained 12top source-flow-control report (HTML).

Reads the per-config summary.csv files and the theoretical bound from
analyze_upper_bound.py, and writes one offline HTML page with inline SVG.
Configs that are missing are shown as N/A so the report can be produced
incrementally while the full matrix is still running.
"""

from __future__ import annotations

import argparse
import csv
import html
import math
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
EXP_DIR = HERE.parent
sys.path.insert(0, str(EXP_DIR))

import analyze_upper_bound as ub  # noqa: E402

CASES = [c for c in ub.CASES]

CONFIGS = [
    ("off", "off（关闭全部源端流控）", HERE / "runs/off_12top/summary.csv", "#64748b"),
    ("srcfc", "srcfc（现有 Ring NI 流控）", HERE / "runs/srcfc_12top_full/summary.csv", "#d97706"),
    ("ringgrant", "ringGrant（新集中仲裁）", HERE / "runs/ringgrant_12top/summary.csv", "#059669"),
]


def load(path: Path) -> dict[str, dict[str, str]]:
    out: dict[str, dict[str, str]] = {}
    if not path.exists():
        return out
    with path.open() as f:
        for r in csv.DictReader(f):
            out[r["case"]] = r
    return out


def fnum(v, default=0.0) -> float:
    try:
        return float(v)
    except (TypeError, ValueError):
        return default


def geomean(vals: list[float]) -> float:
    vals = [v for v in vals if v > 0]
    if not vals:
        return 0.0
    return math.exp(sum(math.log(v) for v in vals) / len(vals))


def pct(v: float) -> str:
    return f"{v:+.1f}%"


def cls(v: float, lower_better=True) -> str:
    if abs(v) < 1.0:
        return "neutral"
    good = v < 0 if lower_better else v > 0
    return "good" if good else "bad"


def svg_bars(cases: list[str], series: list[tuple[str, str, dict]], title: str, unit: str) -> str:
    present = [(k, lab, d, col) for k, lab, d, col in series]
    n = len(cases)
    group_w = 64
    left, right, top, bottom = 60, 20, 42, 70
    width = left + right + n * group_w
    height = 340
    plot_h = height - top - bottom
    vmax = 0.0
    for _, _, d, _ in present:
        for c in cases:
            if c in d:
                vmax = max(vmax, fnum(d[c].get("sim_ns")))
    vmax = max(1.0, vmax * 1.08)
    bw = group_w / (len(present) + 1.2)
    o = [f'<svg viewBox="0 0 {width} {height}" width="100%" role="img" class="chart">',
         f'<text x="{left}" y="24" class="ct">{html.escape(title)}</text>']
    for i in range(5):
        v = vmax * i / 4
        y = top + plot_h - plot_h * i / 4
        o.append(f'<line x1="{left}" y1="{y:.1f}" x2="{width-right}" y2="{y:.1f}" class="grid"/>')
        o.append(f'<text x="{left-8}" y="{y+4:.1f}" class="ax" text-anchor="end">{v:.0f}</text>')
    for gi, c in enumerate(cases):
        x0 = left + gi * group_w
        for si, (_, _, d, col) in enumerate(present):
            if c not in d:
                continue
            v = fnum(d[c].get("sim_ns"))
            h = plot_h * v / vmax
            x = x0 + (si + 0.6) * bw
            y = top + plot_h - h
            o.append(f'<rect x="{x:.1f}" y="{y:.1f}" width="{bw*0.9:.1f}" height="{h:.1f}" fill="{col}">'
                     f'<title>{c} {unit}={v:.1f}</title></rect>')
        o.append(f'<text x="{x0+group_w/2:.1f}" y="{height-bottom+18}" class="ax" text-anchor="middle">{c}</text>')
    lx = left
    for k, lab, _, col in present:
        o.append(f'<rect x="{lx}" y="{height-26}" width="10" height="10" fill="{col}"/>')
        o.append(f'<text x="{lx+14}" y="{height-17}" class="ax">{html.escape(lab)}</text>')
        lx += 190
    o.append("</svg>")
    return "".join(o)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", type=Path, default=HERE / "rca_report_12top.html")
    ap.add_argument("--runs", type=Path, default=HERE / "runs/off_12top")
    args = ap.parse_args()

    data = {k: load(p) for k, _, p, _ in CONFIGS}
    cases = [c for c in CASES if c in data["off"]] or CASES
    missing = [c for c in CASES if c not in data["off"]]

    # Theoretical bound (tolerate a missing case).
    bounds: dict[str, dict] = {}
    for c in cases:
        try:
            bounds[c] = ub.analyse(c, args.runs)
        except BaseException as exc:  # noqa: BLE001
            print(f"[warn] bound for {c}: {exc}", file=sys.stderr)

    rows = []
    for c in cases:
        off = data["off"].get(c, {})
        sim = fnum(off.get("sim_ns"))
        b = bounds.get(c)
        rows.append({
            "case": c,
            "sim": sim,
            "bound": b["bound_ns"] if b else 0.0,
            "ratio": b["ratio"] if b else 0.0,
            "bw_rd": fnum(off.get("rd_GBs")),
            "bw_wr": fnum(off.get("wr_GBs")),
            "ub_rd": b["ub_rd"] if b else 0.0,
            "ub_wr": b["ub_wr"] if b else 0.0,
            "bound_key": b["bound_key"] if b else "-",
        })

    # Deltas.
    deltas = {}
    for key, _, _, _ in CONFIGS:
        if key == "off":
            continue
        d = {}
        for c in cases:
            base = fnum(data["off"].get(c, {}).get("sim_ns"))
            cur = fnum(data[key].get(c, {}).get("sim_ns"))
            d[c] = (cur - base) / base * 100.0 if base > 0 and cur > 0 else None
        deltas[key] = d

    def stats_for(key: str):
        d = deltas.get(key, {})
        vals = [v for v in d.values() if v is not None]
        if not vals:
            return None
        wins = sum(1 for v in vals if v < -5.0)
        reg = [c for c, v in d.items() if v is not None and v > 1.0]
        return {
            "n": len(vals),
            "geo": geomean([1.0 + v / 100.0 for v in vals]) * 100.0 - 100.0,
            "wins": wins,
            "reg": reg,
        }

    summary = {k: stats_for(k) for k in ("srcfc", "ringgrant")}

    # Upper-bound table.
    ub_rows = []
    for r in rows:
        if r["bound"] <= 0:
            continue
        ub_rows.append(
            f"<tr><td>{r['case']}</td><td class='num'>{r['sim']:,.1f}</td>"
            f"<td class='num'>{r['bound']:,.1f}</td><td class='num'>{r['ratio']:.2f}×</td>"
            f"<td class='num'>{r['bw_rd']:,.1f}</td><td class='num'>{r['ub_rd']:,.1f}</td>"
            f"<td class='num'>{r['bw_wr']:,.1f}</td><td class='num'>{r['ub_wr']:,.1f}</td>"
            f"<td>{html.escape(r['bound_key'])}</td></tr>"
        )

    # Comparison table.
    cmp_rows = []
    for c in cases:
        cells = [f"<td>{c}</td>"]
        base = fnum(data["off"].get(c, {}).get("sim_ns"))
        for key, _, _, _ in CONFIGS:
            v = fnum(data[key].get(c, {}).get("sim_ns"))
            cells.append(f"<td class='num'>{v:,.1f}</td>" if v > 0 else "<td class='num'>N/A</td>")
        for key, _, _, _ in CONFIGS[1:]:
            v = deltas[key].get(c)
            cells.append(f"<td class='num {cls(v) if v is not None else ''}'>{pct(v) if v is not None else 'N/A'}</td>")
        cmp_rows.append("<tr>" + "".join(cells) + "</tr>")

    chart = svg_bars(cases, [(k, lab, data[k], col) for k, lab, _, col in CONFIGS],
                     "Makespan（simulatedNs，越小越好）", "ns")

    def stat_card(key: str, lab: str) -> str:
        s = summary.get(key)
        if not s:
            return f"<div class='card'><h3>{html.escape(lab)}</h3><p>数据缺失</p></div>"
        regs = "、".join(s["reg"]) if s["reg"] else "无"
        return (f"<div class='card'><h3>{html.escape(lab)}</h3>"
                f"<div class='kpi'>{s['geo']:+.1f}%</div><p>makespan 几何平均变化</p>"
                f"<p>>5% 收益：<b>{s['wins']}/{s['n']}</b> 个用例</p>"
                f"<p>退化 &gt;1%：{html.escape(regs)}</p></div>")

    body = f"""<!doctype html>
<html lang="zh-CN"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>DV200 12top Microbench 源端流控报告</title>
<style>
:root{{--bg:#f8fafc;--card:#fff;--ink:#0f172a;--muted:#64748b;--line:#e2e8f0;--good:#047857;--bad:#b91c1c;}}
*{{box-sizing:border-box}}
body{{margin:0;background:var(--bg);color:var(--ink);font:15px/1.6 -apple-system,BlinkMacSystemFont,"Segoe UI","Noto Sans SC",sans-serif}}
.wrap{{max-width:1240px;margin:0 auto;padding:28px 20px 60px}}
h1{{font-size:26px;margin:0 0 6px}} h2{{font-size:20px;margin:34px 0 12px;border-left:4px solid #2563eb;padding-left:10px}}
h3{{font-size:15px;margin:0 0 8px}} .sub{{color:var(--muted);margin:0 0 18px}}
.card{{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:16px 18px;margin:12px 0}}
.kpi-grid{{display:grid;grid-template-columns:repeat(auto-fit,minmax(240px,1fr));gap:14px}}
.kpi{{font-size:30px;font-weight:700;letter-spacing:-.5px}}
.kpi.good{{color:var(--good)}} .kpi.bad{{color:var(--bad)}}
.table-wrap{{overflow:auto;background:var(--card);border:1px solid var(--line);border-radius:10px;margin:12px 0}}
table{{border-collapse:collapse;width:100%;font-size:13.5px}}
th,td{{padding:7px 10px;border-bottom:1px solid var(--line);white-space:nowrap}}
th{{background:#f1f5f9;text-align:left;position:sticky;top:0}}
td.num{{text-align:right;font-variant-numeric:tabular-nums}}
.good{{color:var(--good);font-weight:600}} .bad{{color:var(--bad);font-weight:600}} .neutral{{color:var(--muted)}}
.chart{{display:block;background:var(--card);border:1px solid var(--line);border-radius:10px;margin:12px 0}}
.grid{{stroke:#e2e8f0;stroke-width:1}} .ax{{fill:#64748b;font-size:11px}} .ct{{fill:#0f172a;font-size:14px;font-weight:600}}
.note{{background:#fffbeb;border:1px solid #fde68a;border-radius:8px;padding:12px 14px;margin:12px 0}}
ul{{margin:6px 0 6px 20px}} li{{margin:3px 0}}
code{{background:#f1f5f9;padding:1px 5px;border-radius:4px;font-size:12.5px}}
</style></head><body><div class="wrap">
<h1>DV200 12top Microbench 源端流控研究报告</h1>
<p class="sub">硬件：2 bottom + 12 top，14 die，120 核，96×3DIO + 28×SLLC，64 B flit · 全部配置关闭 cbusy · 基线：off（不设源端流控）</p>

<h2>1. 结论速览</h2>
<div class="kpi-grid">
{stat_card("srcfc", "srcfc（现有 Ring NI 流控）")}
{stat_card("ringgrant", "ringGrant（每环聚合 + 集中仲裁）")}
</div>
<div class="note"><b>口径：</b>makespan = <code>simulatedNs</code>（只计算测量窗口）；收益为相对 off 的百分比，负数=更快。
“&gt;5% 收益”指单用例改善超过 5%；“退化 &gt;1%”列出变慢超过 1% 的用例。</div>

<h2>2. 理论上限（完美发射、无拥塞、无头阻）</h2>
<p>逐级结构峰值取 max 作为 makespan 下限，带宽上限 = 字节数 ÷ 下限。模型与假设见
<code>perf_upper_bound_12top.md</code>。17 个用例齐全。</p>
<div class="table-wrap"><table>
<thead><tr><th>用例</th><th>实测 ns</th><th>下限 ns</th><th>实测/下限</th>
<th>实测读 GB/s</th><th>读上限</th><th>实测写 GB/s</th><th>写上限</th><th>决定下限的级</th></tr></thead>
<tbody>{''.join(ub_rows)}</tbody></table></div>

<h2>3. 逐用例 makespan</h2>
{chart}

<h2>4. 逐用例数据</h2>
<div class="table-wrap"><table>
<thead><tr><th rowspan="2">用例</th><th colspan="3" style="text-align:center">makespan (ns)</th>
<th colspan="2" style="text-align:center">相对 off 变化</th></tr>
<tr><th>off</th><th>srcfc</th><th>ringGrant</th><th>srcfc</th><th>ringGrant</th></tr></thead>
<tbody>{''.join(cmp_rows)}</tbody></table></div>

<h2>5. 机制说明</h2>
<div class="card"><h3>srcfc（现有 Ring NI 流控）</h3>
<p>每个 NI、每个方向的自适应令牌桶：统计注入尝试/成功/失败，滑动窗口取均值，经独立的环旁路消息反向传播拥塞等级，查表调整 credit rate，令牌不足时禁止注入。默认关闭，需要 <code>mechanisms ...,niFlowCtrl</code> 且 ring 文件 <code>flowCtrl_En true</code>。12top 顶环利用率低、源端注入几乎不失败，因此该闭环在本组用例上大多不触发（<code>FlowCtrlBlocks ≈ 0</code>）。</p></div>
<div class="card"><h3>ringGrant（新方案）</h3>
<p>把每个源 ring 看成一个聚合节点：每个窗口把本环所有 NI 到各目的 die 的待发 flit 数汇总成一次 Request，发给集中仲裁器；仲裁器按目的 die 的共享 credit 窗口和每源环在途上限发放 Grant；源环所有 NI 共享同一个 credit 池，只有拿到 credit 的 flit 才能注入；flit 从源环弹出（去设备或去 3DIO）时归还 credit。Request/Grant 走带固定时延的旁路，不逐 flit 查询中央结构。</p></div>

<h2>6. 注入率打满对照（<code>--max-inject</code>）</h2>
<p>为验证“srcfc 空转是否因为注入率不够”，按 <code>core.issue_interval_cycles=0</code>、
<code>read_ostd_64b=8192</code>、<code>rob_depth=16384</code>、<code>stb_depth=8192</code>、
<code>task_ostd_num=4</code> 重跑代表用例。</p>
<div class="table-wrap"><table>
<thead><tr><th>用例</th><th>配置</th><th>makespan ns</th><th>读/写 TB/s</th><th>每核 REQ/cycle</th><th>在途峰值</th><th>环利用率</th><th>FlowCtrlBlocks</th></tr></thead>
<tbody>
<tr><td>bl04</td><td>off 默认</td><td class='num'>20,529</td><td class='num'>11.49</td><td class='num'>1.00</td><td class='num'>35</td><td class='num'>11.3%</td><td class='num'>0</td></tr>
<tr><td>bl04</td><td>off 打满</td><td class='num good'>16,207</td><td class='num good'>14.56</td><td class='num'>1.26</td><td class='num'>1,024</td><td class='num'>14.3%</td><td class='num'>0</td></tr>
<tr><td>bl04</td><td>srcfc 打满</td><td class='num'>16,207</td><td class='num'>14.56</td><td class='num'>1.26</td><td class='num'>1,024</td><td class='num'>14.3%</td><td class='num'>0</td></tr>
<tr><td>bl04</td><td>srcfc rate16 打满</td><td class='num bad'>24,610</td><td class='num bad'>9.59</td><td class='num'>0.83</td><td class='num'>1,024</td><td class='num'>9.5%</td><td class='num'>17.36M</td></tr>
<tr><td>o05</td><td>off 默认</td><td class='num'>28,112</td><td class='num'>13.43</td><td class='num'>0.29</td><td class='num'>512</td><td class='num'>10.3%</td><td class='num'>0</td></tr>
<tr><td>o05</td><td>off 打满</td><td class='num bad'>30,994</td><td class='num bad'>12.18</td><td class='num'>0.26</td><td class='num'>1,024</td><td class='num'>10.6%</td><td class='num'>0</td></tr>
<tr><td>d07</td><td>off 默认</td><td class='num'>24,570</td><td class='num'>7.68（写）</td><td class='num'>0.17</td><td class='num'>0</td><td class='num'>10.0%</td><td class='num'>0</td></tr>
<tr><td>d07</td><td>off 打满</td><td class='num bad'>27,928</td><td class='num bad'>6.76（写）</td><td class='num'>0.15</td><td class='num'>0</td><td class='num'>10.2%</td><td class='num'>0</td></tr>
</tbody></table></div>
<div class="note"><b>结论：</b>打满注入只在 bl04（L1.5 全命中、下游不饱和）有效（+27% 带宽、−21% makespan）；
其余用例打满后更慢，因为它们已贴在下游结构上限。打满之后 srcfc 仍是 0 阻塞——每 NI 只有约
0.38 flit/cycle@2.5 GHz，离令牌速率 1.0 差 2.6 倍。只有把令牌速率降到需求以下（rate=16）才会生效，
代价是 bl04 变慢 52%。默认 128/128 在 12top 上等价于关闭。</div>

<h2>7. 关键发现与证据边界</h2>
<ul>
<li><b>12top 上现有 srcfc 基本空转。</b>顶环 <code>HighwayValidUtilization</code> 约 15%，源端注入不失败，自适应闭环没有触发条件；静态令牌桶在默认 rate 下也不 binding。</li>
<li><b>源端限速对读用例普遍有害。</b>纯读用例受“每核 32 KB 在途窗口 ÷ 读延迟”约束，压低注入率只会拉长启动段与延迟，不能提高带宽。写密集用例（d07/e07）对节流更友好。</li>
<li><b>理论下限不是可达目标。</b>本报告的下限假设各级完全重叠、零排队、零锁冲突；实测差距主要由存储侧效率与读延迟构成。</li>
<li><b>证据边界：</b>b02 曾因 COC 丢失唤醒而卡死（已修复，见 <code>srcfc_findings_12top.md</code> §6），修复后 17 个用例齐全；所有结果均为模型对模型，不是硅后数据。</li>
</ul>
<p class="sub">生成：<code>make_12top_report.py</code> · 数据：<code>runs/&lt;config&gt;/summary.csv</code> · 缺失用例：{', '.join(missing) if missing else '无'}</p>
</div></body></html>"""

    args.out.write_text(body, encoding="utf-8")
    print(f"wrote {args.out} ({args.out.stat().st_size:,} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
