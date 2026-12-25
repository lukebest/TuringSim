#!/usr/bin/env python3
"""Generate a standalone SVG showing DV2xx SoC ESL calibration convergence.

Data is extracted from the `align` branch history (4e98ff0..70a3765, R8-R32)
comparing MoonSim simulatedNs against internal ESL exit time for ll17, d07,
and af01.

Run from any directory (Python standard library only):
    python3 docs/generate_alignment_convergence.py --output docs/alignment_convergence.svg
"""

import argparse
from datetime import datetime
from pathlib import Path
import xml.etree.ElementTree as ET


SVG = "http://www.w3.org/2000/svg"
ET.register_namespace("", SVG)

WIDTH, HEIGHT = 1120, 656
LEFT, RIGHT = 76, 148
PLOT_W = WIDTH - LEFT - RIGHT

P1_TOP, P1_H = 114, 270
P1_BOT = P1_TOP + P1_H
P1_YMIN, P1_YMAX = -14.0, 72.0

P2_TOP, P2_H = 434, 152
P2_BOT = P2_TOP + P2_H
P2_YMIN, P2_YMAX = 0.0, 40.0

X_START = datetime(2026, 12, 15, 0, 0)
X_END = datetime(2026, 12, 26, 0, 0)
X_SPAN = (X_END - X_START).total_seconds()

FONT_SANS = "DejaVu Sans, Arial, sans-serif"
FONT_MONO = "DejaVu Sans Mono, monospace"

COLORS = {
    "bg": "#ffffff",
    "panel_bg": "#f8fafc",
    "ink": "#0f172a",
    "muted": "#475569",
    "subtle": "#94a3b8",
    "grid": "#e2e8f0",
    "border": "#cbd5e1",
    "band": "#dcfce7",
    "band_edge": "#86efac",
    "ll17": "#2563eb",
    "d07": "#059669",
    "af01": "#d97706",
    "mean": "#4f46e5",
    "best": "#0f766e",
}

# (timestamp, round_label, ll17_err_pct, d07_err_pct, af01_err_pct)
DATA = [
    ("2026-12-15 09:03", "R8", None, 53.66, None),
    ("2026-12-15 15:09", "R9", 16.06, -4.77, 257.14),
    ("2026-12-15 16:37", "R10", 34.02, -5.06, 4.20),
    ("2026-12-15 18:07", "R11", 28.90, -4.90, 20.98),
    ("2026-12-16 08:11", "R12", 12.61, -4.64, 5.72),
    ("2026-12-16 13:52", "R13", 29.62, -5.87, 14.37),
    ("2026-12-16 16:51", "R14", 41.97, -5.92, 11.11),
    ("2026-12-17 10:18", "R15", 34.09, -5.92, 15.49),
    ("2026-12-17 12:08", "R16", 38.49, -5.85, 15.49),
    ("2026-12-17 14:14", "R17", 34.08, -5.85, 13.44),
    ("2026-12-18 10:48", "R19", 10.24, -5.89, 11.95),
    ("2026-12-18 14:40", "R20", 12.78, -4.15, 9.03),
    ("2026-12-18 18:31", "R21", 13.28, -6.25, 6.68),
    ("2026-12-19 14:13", "R22", 12.61, -4.92, 8.42),
    ("2026-12-22 10:47", "R24", 10.34, -4.90, 11.30),
    ("2026-12-23 09:22", "R26", 10.36, -4.90, -1.02),
    ("2026-12-23 13:39", "R27", 59.03, -6.49, 6.29),
    ("2026-12-23 16:53", "R28", 21.32, -1.56, 3.71),
    ("2026-12-24 11:01", "R29", 24.03, -4.92, 8.93),
    ("2026-12-24 20:23", "R30", 7.72, -4.71, 7.44),
    ("2026-12-25 11:44", "R31", -4.17, -3.88, 61.55),
    ("2026-12-25 14:46", "R32", -4.33, -4.73, 4.80),
]


def el(parent, tag, **attrs):
    return ET.SubElement(
        parent,
        f"{{{SVG}}}{tag}",
        {k.rstrip("_").replace("_", "-"): str(v) for k, v in attrs.items()},
    )


def txt(parent, x, y, content, *, size=11, color=None, weight=400, anchor="start", mono=False):
    node = el(
        parent,
        "text",
        x=f"{x:.1f}",
        y=f"{y:.1f}",
        fill=color or COLORS["ink"],
        font_size=size,
        font_weight=weight,
        text_anchor=anchor,
        font_family=FONT_MONO if mono else FONT_SANS,
    )
    node.text = content
    return node


def ts_to_x(ts_str: str) -> float:
    dt = datetime.strptime(ts_str, "%Y-%m-%d %H:%M")
    return LEFT + ((dt - X_START).total_seconds() / X_SPAN) * PLOT_W


def p1_y(val: float) -> float:
    return P1_TOP + (P1_YMAX - val) / (P1_YMAX - P1_YMIN) * P1_H


def p2_y(val: float) -> float:
    return P2_TOP + (P2_YMAX - val) / (P2_YMAX - P2_YMIN) * P2_H


def pts_str(coords):
    return " ".join(f"{x:.1f},{y:.1f}" for x, y in coords)


def arrow_up(parent, x, y, color):
    el(
        parent,
        "polygon",
        points=f"{x:.1f},{y - 6:.1f} {x - 4.5:.1f},{y + 1.5:.1f} {x + 4.5:.1f},{y + 1.5:.1f}",
        fill=color,
        stroke="#ffffff",
        stroke_width=1,
    )


def callout(parent, tx, ty, lx, ly, label, color, anchor="start"):
    el(
        parent,
        "line",
        x1=f"{tx:.1f}",
        y1=f"{ty:.1f}",
        x2=f"{lx:.1f}",
        y2=f"{ly:.1f}",
        stroke=color,
        stroke_width=1,
        stroke_dasharray="3,2",
        opacity=0.85,
    )
    # Small white halo box behind text so labels stay crisp over gridlines.
    t = txt(parent, lx + (4 if anchor == "start" else -4), ly + 3.5, label, size=10, color=color, weight=600, anchor=anchor)
    t.set("paint-order", "stroke")
    t.set("stroke", "#ffffff")
    t.set("stroke-width", "3.5")
    t.set("stroke-linejoin", "round")


def build_svg() -> ET.Element:
    root = ET.Element(
        f"{{{SVG}}}svg",
        {
            "viewBox": f"0 0 {WIDTH} {HEIGHT}",
            "width": str(WIDTH),
            "height": str(HEIGHT),
            "role": "img",
            "aria-label": "DV2xx SoC calibration convergence vs internal ESL (align branch, R8 to R32)",
        },
    )

    defs = el(root, "defs")
    cp1 = el(defs, "clipPath", id="clipP1")
    el(cp1, "rect", x=LEFT, y=P1_TOP, width=PLOT_W, height=P1_H)
    cp2 = el(defs, "clipPath", id="clipP2")
    el(cp2, "rect", x=LEFT, y=P2_TOP, width=PLOT_W, height=P2_H)

    # Outer card
    el(root, "rect", x=0, y=0, width=WIDTH, height=HEIGHT, rx=10, fill=COLORS["bg"], stroke=COLORS["grid"], stroke_width=1.5)

    # Header
    txt(root, LEFT, 34, "DV2xx SoC Calibration Convergence vs. Internal ESL (align, R8–R32)", size=18, weight=700)
    txt(root, LEFT, 54, "MoonSim vs. internal ESL exit-time delta over wall-clock date  ·  2026-12-15 → 2026-12-25  ·  BIU stimulus replay (SoC-only)", size=11.5, color=COLORS["muted"])

    # Legend in header right / below title
    leg_y = 78
    leg_items = [
        ("line", COLORS["ll17"], "ll17 (read-heavy)"),
        ("line", COLORS["d07"], "d07 (write-heavy)"),
        ("line", COLORS["af01"], "af01 (mixed R/W)"),
        ("band", COLORS["band"], "±5% target band"),
        ("line", COLORS["mean"], "3-case mean |Δ%|"),
        ("dash", COLORS["best"], "Running-best max |Δ%|"),
    ]
    lx = LEFT
    for kind, col, label in leg_items:
        if kind == "line":
            el(root, "line", x1=lx, y1=leg_y - 3.5, x2=lx + 20, y2=leg_y - 3.5, stroke=col, stroke_width=2.5, stroke_linecap="round")
            el(root, "circle", cx=lx + 10, cy=leg_y - 3.5, r=3, fill=col)
            lx += 26
        elif kind == "dash":
            el(root, "line", x1=lx, y1=leg_y - 3.5, x2=lx + 22, y2=leg_y - 3.5, stroke=col, stroke_width=2.2, stroke_dasharray="5,3")
            lx += 28
        else:
            el(root, "rect", x=lx, y=leg_y - 9, width=16, height=11, rx=2, fill=col, stroke=COLORS["band_edge"], stroke_width=1)
            lx += 22
        txt(root, lx, leg_y, label, size=10.5, color=COLORS["muted"])
        lx += len(label) * 6.4 + 26

    # Panel backgrounds
    el(root, "rect", x=LEFT, y=P1_TOP, width=PLOT_W, height=P1_H, fill=COLORS["panel_bg"], stroke=COLORS["border"], stroke_width=1)
    el(root, "rect", x=LEFT, y=P2_TOP, width=PLOT_W, height=P2_H, fill=COLORS["panel_bg"], stroke=COLORS["border"], stroke_width=1)

    # Target bands
    b1_top, b1_bot = p1_y(5.0), p1_y(-5.0)
    el(root, "rect", x=LEFT + 0.5, y=b1_top, width=PLOT_W - 1, height=b1_bot - b1_top, fill=COLORS["band"], opacity=0.8)
    el(root, "line", x1=LEFT, y1=b1_top, x2=LEFT + PLOT_W, y2=b1_top, stroke=COLORS["band_edge"], stroke_width=1, stroke_dasharray="4,3")
    el(root, "line", x1=LEFT, y1=b1_bot, x2=LEFT + PLOT_W, y2=b1_bot, stroke=COLORS["band_edge"], stroke_width=1, stroke_dasharray="4,3")

    b2_top = p2_y(5.0)
    el(root, "rect", x=LEFT + 0.5, y=b2_top, width=PLOT_W - 1, height=P2_BOT - b2_top - 0.5, fill=COLORS["band"], opacity=0.8)
    el(root, "line", x1=LEFT, y1=b2_top, x2=LEFT + PLOT_W, y2=b2_top, stroke=COLORS["band_edge"], stroke_width=1, stroke_dasharray="4,3")

    # Vertical date gridlines (12-15 .. 12-26)
    for day in range(15, 27):
        gx = ts_to_x(f"2026-12-{day:02d} 00:00")
        if 15 < day < 26:
            el(root, "line", x1=f"{gx:.1f}", y1=P1_TOP, x2=f"{gx:.1f}", y2=P1_BOT, stroke=COLORS["grid"], stroke_width=1, stroke_dasharray="3,4")
            el(root, "line", x1=f"{gx:.1f}", y1=P2_TOP, x2=f"{gx:.1f}", y2=P2_BOT, stroke=COLORS["grid"], stroke_width=1, stroke_dasharray="3,4")
        if day <= 25:
            tick_x = ts_to_x(f"2026-12-{day:02d} 12:00")
            el(root, "line", x1=f"{gx:.1f}", y1=P2_BOT, x2=f"{gx:.1f}", y2=P2_BOT + 5, stroke=COLORS["border"], stroke_width=1)
            txt(root, tick_x, P2_BOT + 19, f"12-{day:02d}", size=10.5, color=COLORS["muted"], anchor="middle", mono=True)

    # Panel 1 horizontal grid + Y labels
    for yv in (-10, 0, 5, 20, 40, 60):
        gy = p1_y(yv)
        if yv == 0:
            el(root, "line", x1=LEFT, y1=f"{gy:.1f}", x2=LEFT + PLOT_W, y2=f"{gy:.1f}", stroke="#64748b", stroke_width=1.1)
        elif yv != 5:
            el(root, "line", x1=LEFT, y1=f"{gy:.1f}", x2=LEFT + PLOT_W, y2=f"{gy:.1f}", stroke=COLORS["grid"], stroke_width=1)
        if yv == 5:
            txt(root, LEFT - 8, gy + 3, "+5%", size=9.5, color="#15803d", anchor="end", mono=True)
        else:
            txt(root, LEFT - 8, gy + 3.5, f"{yv:+d}%" if yv != 0 else "0%", size=10, color=COLORS["muted"], anchor="end", mono=True)
    txt(root, LEFT - 8, p1_y(-5.0) + 3.5, "-5%", size=9.5, color="#15803d", anchor="end", mono=True)

    # Panel 1 y-axis title
    p1_yt = txt(root, 20, P1_TOP + P1_H / 2, "Signed Error Δ%", size=11, color=COLORS["muted"], weight=600, anchor="middle")
    p1_yt.set("transform", f"rotate(-90 20 {P1_TOP + P1_H / 2:.1f})")

    # Panel 2 horizontal grid + Y labels
    for yv in (0, 5, 10, 20, 30, 40):
        gy = p2_y(yv)
        if 0 < yv < 40 and yv != 5:
            el(root, "line", x1=LEFT, y1=f"{gy:.1f}", x2=LEFT + PLOT_W, y2=f"{gy:.1f}", stroke=COLORS["grid"], stroke_width=1)
        col = "#15803d" if yv == 5 else COLORS["muted"]
        txt(root, LEFT - 8, gy + 3.5, f"{yv}%", size=10, color=col, anchor="end", mono=True)

    p2_yt = txt(root, 20, P2_TOP + P2_H / 2, "Aggregate |Δ%|", size=11, color=COLORS["muted"], weight=600, anchor="middle")
    p2_yt.set("transform", f"rotate(-90 20 {P2_TOP + P2_H / 2:.1f})")

    # Panel captions (above panel boxes so they never collide with data or clipped markers)
    txt(root, LEFT, P1_TOP - 8, "A. Per-Workload Signed Timing Delta (MoonSim − ESL) / ESL", size=11, weight=700, color=COLORS["ink"])
    txt(root, LEFT, P2_TOP - 8, "B. 3-Case Mean |Δ%| & Running-Best Simultaneous Max |Δ%| Envelope", size=11, weight=700, color=COLORS["ink"])

    # Lookup map for annotations
    by_round = {}
    for ts, r, l_v, d_v, a_v in DATA:
        by_round[r] = (ts_to_x(ts), l_v, d_v, a_v)

    # Panel 1 series
    g1 = el(root, "g", clip_path="url(#clipP1)")
    series_defs = [
        ("ll17", 2, COLORS["ll17"]),
        ("d07", 3, COLORS["d07"]),
        ("af01", 4, COLORS["af01"]),
    ]
    for name, idx, col in series_defs:
        # Handle af01 R9 (+257.14%) separately so it clips cleanly with a dashed connector to R10
        coords = []
        for row in DATA:
            val = row[idx]
            if val is None:
                continue
            x = ts_to_x(row[0])
            if name == "af01" and row[1] == "R9":
                continue
            coords.append((x, p1_y(val)))
        if name == "af01":
            x_r9 = ts_to_x(DATA[1][0])
            y_clip = p1_y(68.0)
            x_r10, y_r10 = coords[0]
            el(g1, "line", x1=f"{x_r9:.1f}", y1=f"{y_clip:.1f}", x2=f"{x_r10:.1f}", y2=f"{y_r10:.1f}", stroke=col, stroke_width=1.8, stroke_dasharray="4,3", opacity=0.9)
        el(g1, "polyline", points=pts_str(coords), fill="none", stroke=col, stroke_width=2.1, stroke_linejoin="round", stroke_linecap="round")
        for x, y in coords:
            el(g1, "circle", cx=f"{x:.1f}", cy=f"{y:.1f}", r=3.1, fill=col, stroke="#ffffff", stroke_width=1)

    # Clipped marker for R9 af01 (+257.14%)
    r9_x = by_round["R9"][0]
    r9_clip_y = p1_y(68.0)
    arrow_up(root, r9_x, r9_clip_y + 1, COLORS["af01"])
    callout(root, r9_x + 5, r9_clip_y - 1, r9_x + 34, p1_y(65.5), "R9 af01: +257% (timeout)", COLORS["af01"], anchor="start")

    # Milestone annotations (carefully placed in open whitespace)
    r8_x, _, r8_d07, _ = by_round["R8"]
    callout(root, r8_x + 3, p1_y(r8_d07), r8_x + 30, p1_y(r8_d07) + 2, "R8 d07: +53.7%", COLORS["d07"], anchor="start")

    r19_x, r19_ll, _, _ = by_round["R19"]
    callout(root, r19_x, p1_y(13.0), r19_x - 2, p1_y(25.5), "R19: HA pool split", COLORS["ll17"], anchor="middle")

    r27_x, r27_ll, _, _ = by_round["R27"]
    callout(root, r27_x - 4, p1_y(r27_ll), r27_x - 36, p1_y(58.5), "R27: 3-slice test (+59.0%)", COLORS["ll17"], anchor="end")

    r31_x, _, _, r31_af = by_round["R31"]
    callout(root, r31_x - 4, p1_y(r31_af), r31_x - 38, p1_y(61.5), "R31: COC subch reg. (+61.6%)", COLORS["af01"], anchor="end")

    # Panel 1 right-margin R32 sign-off readout
    r32_x, r32_ll, r32_d07, r32_af = by_round["R32"]
    rx = LEFT + PLOT_W + 10
    txt(root, rx, p1_y(23), "R32 Sign-Off", size=10.5, weight=700, color=COLORS["ink"])
    el(root, "line", x1=rx, y1=p1_y(20.5), x2=WIDTH - 16, y2=p1_y(20.5), stroke=COLORS["grid"], stroke_width=1)
    sign_rows = [
        ("af01", r32_af, COLORS["af01"], p1_y(13.0)),
        ("ll17", r32_ll, COLORS["ll17"], p1_y(4.0)),
        ("d07", r32_d07, COLORS["d07"], p1_y(-5.5)),
    ]
    for label, val, col, ry in sign_rows:
        el(root, "circle", cx=rx + 4, cy=ry - 3.5, r=3.2, fill=col)
        txt(root, rx + 12, ry, f"{label:<4} {val:+.2f}%", size=10.5, weight=600, color=col, mono=True)
    # Subtle connector ticks from R32 dots to margin block
    el(root, "line", x1=f"{r32_x + 4:.1f}", y1=f"{p1_y(r32_af):.1f}", x2=f"{rx - 2:.1f}", y2=f"{p1_y(13.0) - 3.5:.1f}", stroke=COLORS["af01"], stroke_width=0.9, opacity=0.55)
    el(root, "line", x1=f"{r32_x + 4:.1f}", y1=f"{p1_y(r32_ll):.1f}", x2=f"{rx - 2:.1f}", y2=f"{p1_y(4.0) - 3.5:.1f}", stroke=COLORS["ll17"], stroke_width=0.9, opacity=0.55)
    el(root, "line", x1=f"{r32_x + 4:.1f}", y1=f"{p1_y(r32_d07):.1f}", x2=f"{rx - 2:.1f}", y2=f"{p1_y(-5.5) - 3.5:.1f}", stroke=COLORS["d07"], stroke_width=0.9, opacity=0.55)

    # Panel 2: 3-case mean |Δ%| and running-best simultaneous max |Δ%| step envelope
    mean_pts = []
    best_step_pts = []
    best_milestones = []
    running_best = float("inf")
    prev_x = None
    r9_mean = None

    for ts, r, l_v, d_v, a_v in DATA:
        if l_v is None or d_v is None or a_v is None:
            continue
        x = ts_to_x(ts)
        mean_abs = (abs(l_v) + abs(d_v) + abs(a_v)) / 3.0
        max_abs = max(abs(l_v), abs(d_v), abs(a_v))
        if r == "R9":
            r9_mean = (x, mean_abs)
        else:
            mean_pts.append((x, p2_y(mean_abs)))

        if max_abs < running_best:
            if prev_x is not None:
                best_step_pts.append((x, p2_y(min(running_best, 39.2))))
            running_best = max_abs
            best_step_pts.append((x, p2_y(min(running_best, 39.2))))
            best_milestones.append((r, x, running_best))
        else:
            best_step_pts.append((x, p2_y(min(running_best, 39.2))))
        prev_x = x

    g2 = el(root, "g", clip_path="url(#clipP2)")
    # Running-best step envelope (teal dashed)
    el(g2, "polyline", points=pts_str(best_step_pts), fill="none", stroke=COLORS["best"], stroke_width=2.2, stroke_dasharray="6,3.5", stroke_linejoin="miter")
    # Mean |Δ%| (indigo solid) with clipped segment from R9
    if r9_mean is not None:
        el(g2, "line", x1=f"{r9_mean[0]:.1f}", y1=f"{p2_y(38.0):.1f}", x2=f"{mean_pts[0][0]:.1f}", y2=f"{mean_pts[0][1]:.1f}", stroke=COLORS["mean"], stroke_width=1.8, stroke_dasharray="4,3")
    el(g2, "polyline", points=pts_str(mean_pts), fill="none", stroke=COLORS["mean"], stroke_width=2.1, stroke_linejoin="round", stroke_linecap="round")
    for x, y in mean_pts:
        el(g2, "circle", cx=f"{x:.1f}", cy=f"{y:.1f}", r=2.9, fill=COLORS["mean"], stroke="#ffffff", stroke_width=1)
    for r, x, val in best_milestones:
        if r == "R9":
            continue
        el(g2, "rect", x=f"{x - 2.6:.1f}", y=f"{p2_y(val) - 2.6:.1f}", width=5.2, height=5.2, fill=COLORS["best"], stroke="#ffffff", stroke_width=0.9)

    # Clipped R9 mean & max labels (placed cleanly in open space right of R11 drop)
    if r9_mean is not None:
        arrow_up(root, r9_mean[0], p2_y(38.0) + 1, COLORS["mean"])
        callout(root, r9_mean[0] + 5, p2_y(38.0), ts_to_x("2026-12-16 03:00"), p2_y(37.4), "R9 mean: 92.7%  (max 257%)", COLORS["mean"], anchor="start")

    # Step-drop annotations on Panel 2
    step_labels = {
        "R10": (10, 10, "34.0%", "start"),
        "R12": (68, -6, "12.6%", "middle"),
        "R26": (-4, -8, "10.4%", "end"),
        "R30": (-6, 15, "7.7%", "end"),
    }
    for r, x, val in best_milestones:
        if r not in step_labels:
            continue
        dx, dy, lab, anch = step_labels[r]
        t = txt(root, x + dx, p2_y(val) + dy, lab, size=9.5, color=COLORS["best"], weight=700, anchor=anch, mono=True)
        t.set("paint-order", "stroke")
        t.set("stroke", "#ffffff")
        t.set("stroke-width", "3")

    # Panel 2 right-margin final values
    final_mean = (abs(r32_ll) + abs(r32_d07) + abs(r32_af)) / 3.0
    final_max = running_best
    txt(root, rx, p2_y(24.0), "R32 Final", size=10.5, weight=700, color=COLORS["ink"])
    el(root, "line", x1=rx, y1=p2_y(20.5), x2=WIDTH - 16, y2=p2_y(20.5), stroke=COLORS["grid"], stroke_width=1)
    el(root, "rect", x=rx + 1, y=p2_y(13.0) - 6.5, width=6.5, height=6.5, fill=COLORS["best"])
    txt(root, rx + 12, p2_y(13.0), f"Max  {final_max:.2f}%", size=10.5, weight=600, color=COLORS["best"], mono=True)
    el(root, "circle", cx=rx + 4, cy=p2_y(5.0) - 3.5, r=3.2, fill=COLORS["mean"])
    txt(root, rx + 12, p2_y(5.0), f"Mean {final_mean:.2f}%", size=10.5, weight=600, color=COLORS["mean"], mono=True)

    # Footer
    txt(
        root,
        LEFT,
        HEIGHT - 16,
        "Source: git branch align (4e98ff0..70a3765, out_calib_phase3/SUMMARY_phase3.md).  All R32 cases drained=1 / inFlight=0 / leaked=0.  Optional af01:hbm_q512: +2.41%.",
        size=9.5,
        color=COLORS["subtle"],
    )

    return root


def main():
    parser = argparse.ArgumentParser(description="Generate DV2xx SoC alignment convergence SVG.")
    parser.add_argument(
        "--output",
        type=Path,
        default=Path(__file__).resolve().parent / "alignment_convergence.svg",
        help="Output SVG file path.",
    )
    args = parser.parse_args()
    root = build_svg()
    ET.indent(root, space="  ")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(ET.tostring(root, encoding="unicode") + "\n", encoding="utf-8")
    print(f"Wrote {args.output}")


if __name__ == "__main__":
    main()
