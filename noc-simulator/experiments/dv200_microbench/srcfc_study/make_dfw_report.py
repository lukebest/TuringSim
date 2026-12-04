#!/usr/bin/env python3
"""12top source-flow-control report: open-loop sweep plus dfw at max injection.

Reads the sweep points under runs/sweep_12top and the full-run summaries
runs/off_max_12top and runs/dfwopen_max_12top, and writes one offline HTML page.
The default-injection baseline (runs/off_12top) is included so a gain is only
counted when a case beats both the max-injection off and the published default.
"""

from __future__ import annotations

import csv
import html
import math
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
import analyze_upper_bound as ub  # noqa: E402
import sweep_summary as sw  # noqa: E402

CASES = [c for c in ub.CASES]
SWEEP = [("i4", "每 4 周期"), ("i1", "默认"), ("i0", "不限速"), ("imax", "加深窗口")]


def load_csv(path: Path) -> dict[str, dict[str, str]]:
    if not path.exists():
        return {}
    with path.open() as f:
        return {r["case"]: r for r in csv.DictReader(f)}


def num(v, default=0.0) -> float:
    try:
        return float(v)
    except (TypeError, ValueError):
        return default


def geomean(vals: list[float]) -> float:
    vals = [v for v in vals if v > 0]
    return math.exp(sum(math.log(v) for v in vals) / len(vals)) if vals else 0.0


def sweep_goodput() -> dict[str, list[float]]:
    out: dict[str, list[float]] = {}
    for case in CASES:
        vals = []
        for point, _ in SWEEP:
            r = sw.row_for(point, case)
            vals.append(r["goodput"] if r and r["ok"] else 0.0)
        out[case] = vals
    return out


def sweep_chart(gp: dict[str, list[float]], kinds: dict[str, str]) -> str:
    """One sparkline per case, sharing one vertical scale per row of cases."""
    w, h, pad = 260, 92, 16
    colors = {"overshoot": "#b91c1c", "saturated": "#b45309", "knee-at-1": "#047857"}
    parts = ["<div class='sparks'>"]
    for case in CASES:
        vals = gp[case]
        peak = max(vals) or 1.0
        pts = []
        for i, v in enumerate(vals):
            x = pad + i * (w - 2 * pad) / (len(vals) - 1)
            y = h - pad - (v / peak) * (h - 2 * pad)
            pts.append(f"{x:.1f},{y:.1f}")
        col = colors.get(kinds.get(case, ""), "#64748b")
        dots = "".join(
            f"<circle cx='{p.split(',')[0]}' cy='{p.split(',')[1]}' r='2.5' fill='{col}'/>" for p in pts
        )
        label = "".join(
            f"<text x='{pad + i * (w - 2 * pad) / 3:.0f}' y='{h - 2}' class='ax' text-anchor='middle'>{lab}</text>"
            for i, (_, lab) in enumerate(SWEEP)
        )
        parts.append(
            f"<div class='spark'><div class='sh'>{case}<span class='sk' style='color:{col}'>{html.escape(kinds.get(case, ''))}</span></div>"
            f"<svg viewBox='0 0 {w} {h}' width='100%'><polyline points='{' '.join(pts)}' fill='none' stroke='{col}' stroke-width='2'/>{dots}"
            f"<text x='{pad}' y='12' class='ax'>{peak:,.0f} GB/s</text>{label}</svg></div>"
        )
    parts.append("</div>")
    return "".join(parts)


def main() -> int:
    gp = sweep_goodput()
    kinds = {c: sw.classify([sw.row_for(p, c) for p, _ in sw.POINTS])[0] for c in CASES}

    off = load_csv(HERE / "runs/off_max_12top/summary.csv")
    dfw = load_csv(HERE / "runs/dfwopen_max_12top/summary.csv")
    base = load_csv(HERE / "runs/off_12top/summary.csv")

    rows = []
    for c in CASES:
        o, d, b = off.get(c, {}), dfw.get(c, {}), base.get(c, {})
        ons, dns, bns = num(o.get("sim_ns")), num(d.get("sim_ns")), num(b.get("sim_ns"))
        rows.append({
            "case": c, "kind": kinds.get(c, ""),
            "off": ons, "dfw": dns, "base": bns,
            "vs_off": (dns - ons) / ons * 100 if ons and dns else None,
            "vs_base": (dns - bns) / bns * 100 if bns and dns else None,
            "status": d.get("status", "-"),
            "mismatch": num(d.get("dfw_pool_mismatch")),
            "resid": num(d.get("dfw_residual")),
            "owed": num(d.get("dfw_owed_end")),
            "cbusy": num(d.get("cbusy_stalls")) + num(d.get("dio_cbusy_marks")),
            "l15": num(d.get("dfw_l15_issues")),
            "borrow": num(d.get("dfw_rd_borrow")) + num(d.get("dfw_wr_borrow")),
        })

    def counted(r: dict) -> bool:
        return r["vs_off"] is not None and r["vs_base"] is not None and r["vs_off"] < -5 and r["vs_base"] < -5

    valid = [r for r in rows if r["vs_off"] is not None]
    geo = geomean([1 + r["vs_off"] / 100 for r in valid]) * 100 - 100
    wins = [r for r in rows if counted(r)]
    rescued = [r for r in rows if r["vs_off"] is not None and r["vs_off"] < -5 and not counted(r)]
    reg = [r for r in rows if r["vs_off"] is not None and r["vs_off"] > 1]

    def cls(v: float | None) -> str:
        if v is None or abs(v) < 1:
            return "neutral"
        return "good" if v < 0 else "bad"

    def pct(v: float | None) -> str:
        return f"{v:+.1f}%" if v is not None else "-"

    body_rows = []
    for r in rows:
        flag = ""
        if counted(r):
            flag = " ✓"
        elif r in rescued:
            flag = " ⚠"
        body_rows.append(
            f"<tr><td>{r['case']}</td><td>{html.escape(r['kind'])}</td>"
            f"<td class='num'>{r['base']:,.0f}</td><td class='num'>{r['off']:,.0f}</td><td class='num'>{r['dfw']:,.0f}</td>"
            f"<td class='num {cls(r['vs_off'])}'>{pct(r['vs_off'])}</td>"
            f"<td class='num {cls(r['vs_base'])}'>{pct(r['vs_base'])}{flag}</td>"
            f"<td class='num'>{r['l15']:,.0f}</td><td class='num'>{r['borrow']:,.0f}</td>"
            f"<td>{html.escape(r['status'])}</td></tr>"
        )

    checks = all(r["mismatch"] == 0 and r["resid"] == 0 and r["owed"] == 0 and r["cbusy"] == 0 for r in rows if r["dfw"])

    page = f"""<!doctype html>
<html lang="zh-CN"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>DV200 12top 源端流控：开环扫描与 dfw</title>
<style>
:root {{--bg:#f8fafc;--card:#fff;--ink:#0f172a;--muted:#64748b;--line:#e2e8f0;--good:#047857;--bad:#b91c1c;}}
* {{box-sizing:border-box}}
body {{margin:0;background:var(--bg);color:var(--ink);font:15px/1.6 -apple-system,BlinkMacSystemFont,"Segoe UI","Noto Sans SC",sans-serif}}
.wrap {{max-width:1180px;margin:0 auto;padding:28px 20px 60px}}
h1 {{font-size:25px;margin:0 0 6px}} h2 {{font-size:19px;margin:32px 0 10px;border-left:4px solid #2563eb;padding-left:10px}}
.sub {{color:var(--muted);margin:0 0 16px}}
.kpi-grid {{display:grid;grid-template-columns:repeat(auto-fit,minmax(200px,1fr));gap:12px}}
.card {{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:14px 16px}}
.kpi {{font-size:28px;font-weight:700}} .good {{color:var(--good);font-weight:600}} .bad {{color:var(--bad);font-weight:600}} .neutral {{color:var(--muted)}}
.sparks {{display:grid;grid-template-columns:repeat(auto-fit,minmax(240px,1fr));gap:10px}}
.spark {{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:8px 10px}}
.sh {{font-weight:600}} .sk {{float:right;font-weight:500;font-size:12px}}
.ax {{fill:#64748b;font-size:9px}}
.table-wrap {{overflow:auto;background:var(--card);border:1px solid var(--line);border-radius:10px}}
table {{border-collapse:collapse;width:100%;font-size:13px}}
th,td {{padding:6px 9px;border-bottom:1px solid var(--line);white-space:nowrap}}
th {{background:#f1f5f9;text-align:left;position:sticky;top:0}}
td.num {{text-align:right;font-variant-numeric:tabular-nums}}
.note {{background:#fffbeb;border:1px solid #fde68a;border-radius:8px;padding:10px 14px;margin:12px 0}}
code {{background:#f1f5f9;padding:1px 5px;border-radius:4px;font-size:12.5px}}
ul {{margin:6px 0 6px 20px}}
</style></head><body><div class="wrap">
<h1>DV200 12top 源端流控：开环扫描与 srcfc_dfw</h1>
<p class="sub">2 bottom + 12 top，120 核，cbusy 全关。流控配置为 <code>dfw=on dfw.l15open=2</code>，注入打满（间隔 0、512 KB/核在途窗口）。基线是同样打满的无流控。</p>

<h2>1. 结论</h2>
<div class="kpi-grid">
<div class="card"><div class="kpi">{geo:+.1f}%</div><p>makespan 几何平均，相对打满的无流控，{len(valid)} 个用例</p></div>
<div class="card"><div class="kpi good">{len(wins)}</div><p>同时快过打满基线和默认注入基线 5% 以上</p></div>
<div class="card"><div class="kpi">{len(rescued)}</div><p>只抵消了打满的损失，仍慢于默认注入，不计入收益</p></div>
<div class="card"><div class="kpi bad">{len(reg)}</div><p>相对打满基线变慢超过 1%：{html.escape('、'.join(r['case'] for r in reg)) or '无'}</p></div>
</div>
<div class="note">✓ 表示同时快过两个基线；⚠ 表示只救回了打满造成的回归。一致性检查（池计数差、残留、链路未还 beat、cbusy 计数均为 0）：{"全部通过" if checks else "有失败"}。</div>
<div class="note"><b>没有达到“大部分不劣化且超过 8 个用例收益 5% 以上”。</b>按双口径只有 bl00、d07、d08、e06 四个用例同时快过两个基线，g02 和 b03 相对打满基线分别变慢 3.2% 和 2.4%。其余用例的收益大部分是在抵消打满注入自己造成的回归：开环扫描显示 17 个用例里没有一个能从加深在途窗口中获益，6 个反而下降超过 5%。把注入打满再用流控压回来，对这些用例只是回到默认注入附近，不是新的收益。</div>
<div class="note"><b>g02 和 b03 为什么不收益。</b>这两个用例的门控一次都没有关闭：链路欠账峰值只有 150 拍和 128 拍，等级 1 的门限是 320 拍。但每核的读在途仍被压到 384 拍（8 个组各 24 拍的私有窗口再加 192 拍共享池），而无流控时是 992 拍和 1024 拍。延迟确实下降了（g02 读延迟 294 ns 降到 237 ns），完成时间反而更长，因为这两个用例在开环扫描里的最优点就是打满注入本身，压低在途等于压过了吞吐的折点。g01 是同一个机制，只是幅度小到 +0.3%，落在噪声里。</div>
<div class="note"><b>为了让它们也变快而试过、退回的改动。</b>把“从未拥塞”的组的私有窗口放到 128 拍，g02 收到 +0.7%，但 af01 从快 6.4% 变成慢 10%：af01 同样全程没有拥塞等级，两者区分不开，放到 512 拍则仿真时间拉长数倍。写窗口按“该组还有读在途”放宽后 g02 更慢。把发射改成每核周期一笔，d07 和 e06 进一步变快，g02 却和原来逐位相同，说明它的损失来自窗口深度而不是发射节奏。三条都已退回，上表是退回之后的结果。</div>

<h2>2. 开环扫描：goodput 随注入率的变化</h2>
<p>横轴从左到右是每 4 个 AIC 周期一个请求、默认（每周期一个）、不限速、再把每核在途窗口从 32 KB 加深到 512 KB。纵轴按各自的峰值归一。颜色：<span class="bad">过冲</span>、<span style="color:#b45309;font-weight:600">提前饱和</span>、<span class="good">折点在默认注入率</span>。</p>
{sweep_chart(gp, kinds)}
<div class="note">加深在途窗口对全部 17 个用例都没有收益，6 个下降超过 5%（af03、bl00、o05、m11、ll17、d07）。所以没有用例属于“被窗口卡住”，流控不需要为放行某类流量单独开窗口。</div>

<h2>3. dfw 逐用例结果</h2>
<div class="table-wrap"><table>
<thead><tr><th>用例</th><th>扫描判读</th><th>默认注入 ns</th><th>打满无流控 ns</th><th>dfw ns</th>
<th>对打满</th><th>对默认注入</th><th>L1.5 发射</th><th>借用次数</th><th>状态</th></tr></thead>
<tbody>{''.join(body_rows)}</tbody></table></div>

<h2>4. 机制</h2>
<div class="card"><p><code>srcfc_dfw</code> 在每个发请求的核上按 8 个链路组做准入。读请求有每组 24 拍的私有窗口和每核 192 拍的共享池，借用只在该链路的拥塞计数为 0 时允许；写请求有每组 32 拍的窗口。拥塞等级由 3DIO 顶端按链路累计未还的读 beat，写进读数据的 <code>dfwLevel</code>，与 cbusy 无关。COC 命中 L1.5 的数据写 <code>dfwSrc</code>，核用它区分这组读是否真的不出片。</p>
<p><code>dfw.l15open=2</code> 只改一个判据：已被返回数据确认为 L1.5 的链路组上，不超过 2 拍（64 B 或 128 B）的读不再受窗口限制，更大的读和未确认的组仍走原来的窗口。它不加线、不加状态。</p>
<p>这个界限来自两个相反的用例。bl04 是 64 B 的 L1.5 全命中且下游不饱和，32 拍的窗口把它限速了 3.6%，放行后回到与无流控相同。bl00 是 512 B 的 L1.5 全命中，打满注入下本身过冲，窗口把它从 19.8 µs 拉回到 16.2 µs；把放行范围扩到所有请求时这段收益丢掉。所以只放行小请求。</p></div>

<p class="sub">生成：<code>make_dfw_report.py</code> · 扫描数据：<code>runs/sweep_12top</code> · 流控数据：<code>runs/off_max_12top</code>、<code>runs/dfwopen_max_12top</code> · 与 6top 的 dfw 结果不可直接比较</p>
</div></body></html>"""
    out = HERE / "dfw_report_12top.html"
    out.write_text(page, encoding="utf-8")
    print(f"wrote {out} ({out.stat().st_size:,} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
