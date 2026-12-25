#!/usr/bin/env python3
"""Generate a standalone date-axis alignment milestone timeline SVG for TuringSim.

Displays chronological calibration milestones from the `align` branch history
(2026-12-12 -> 2026-12-25, commits b34c155..2fb970d) on a real calendar-date axis
without plotting a curve.

Run from any directory (Python standard library only):
    python3 docs/generate_alignment_timeline.py --output docs/alignment_timeline.svg
"""

import argparse
from datetime import datetime
from pathlib import Path
import xml.etree.ElementTree as ET


SVG = "http://www.w3.org/2000/svg"
ET.register_namespace("", SVG)

WIDTH, HEIGHT = 1280, 548
MARGIN_X = 40
CARD_W = 282
CARD_GAP = 24
CARD_H = 114

TOP_CARD_Y = 108
TOP_ELBOW_Y = 240
AXIS_Y = 274
BOT_ELBOW_Y = 310
BOT_CARD_Y = 330

AXIS_X0 = 56
AXIS_X1 = 1224
START_DATE = datetime(2026, 12, 12)
END_DATE = datetime(2026, 12, 25)
TOTAL_DAYS = (END_DATE - START_DATE).days

FONT_SANS = "DejaVu Sans, Arial, sans-serif"
FONT_MONO = "DejaVu Sans Mono, monospace"

THEMES = {
    "p01": ("#2563eb", "#eff6ff", "#bfdbfe", "#1d4ed8"),   # Phase 0-1 Static
    "p2":  ("#0d9488", "#f0fdfa", "#99f6e4", "#0f766e"),   # Phase 2 bl00
    "p3":  ("#4f46e5", "#eef2ff", "#c7d2fe", "#4338ca"),   # Phase 3 Multi-Workload
    "ok":  ("#059669", "#ecfdf5", "#6ee7b7", "#047857"),   # R32 Sign-Off
}

MILESTONES = [
    # Top row (4 cards)
    {
        "side": "top",
        "col": 0,
        "dates": ["2026-12-12"],
        "theme": "p01",
        "kicker": "12-12  ·  Phase 0–1",
        "title": "Static Config & Replay",
        "badge": "7/7 cfg = 0 diff",
        "bullets": [
            "Canonical event schema, diff & audit pipeline live",
            "7/7 module configs aligned; first bl00 BIU replay",
        ],
    },
    {
        "side": "top",
        "col": 1,
        "dates": ["2026-12-15"],
        "theme": "p3",
        "kicker": "12-15  ·  Phase 3 · R8–R10",
        "title": "3-Case Stress & Unblock",
        "badge": "Timeout fixed",
        "bullets": [
            "Added ll17 (read), d07 (write), af01 (mixed R/W)",
            "d07 +53.7% → -5.1%; af01 +257% → +4.2%",
        ],
    },
    {
        "side": "top",
        "col": 2,
        "dates": ["2026-12-18"],
        "theme": "p3",
        "kicker": "12-18  ·  R18–R21",
        "title": "HA Pool Split & V-Ring",
        "badge": "ll17 +10.2%",
        "bullets": [
            "Per-pipeline HA queues + txDat=0 default",
            "ll17 cut +42% → +10.2%; af01 down to +6.7%",
        ],
    },
    {
        "side": "top",
        "col": 3,
        "dates": ["2026-12-23", "2026-12-24"],
        "theme": "p3",
        "kicker": "12-23..24  ·  R26–R30",
        "title": "HA/COC & SLLC Fix",
        "badge": "Max 7.7%",
        "bullets": [
            "Direct HBM proxy WB, no 5+12, bypass off",
            "SLLC dual-lane packing: ll17 +24.0% → +7.7%",
        ],
    },
    # Bottom row (4 cards)
    {
        "side": "bot",
        "col": 0,
        "dates": ["2026-12-14"],
        "theme": "p2",
        "kicker": "12-14  ·  Phase 2 · R1–R7",
        "title": "bl00 Full-SoC Aligned",
        "badge": "bl00 ~1%",
        "bullets": [
            "Deadlock-free Proxy HA L2 + exact 3DIO route",
            "1.02M reqs 15,789 ns; bot-ring stall −98.6%",
        ],
    },
    {
        "side": "bot",
        "col": 1,
        "dates": ["2026-12-16"],
        "theme": "p3",
        "kicker": "12-16  ·  R12",
        "title": "First Multi-Case Plateau",
        "badge": "Max 12.6%",
        "bullets": [
            "HHA TX DAT backpressure & miss-buf credits",
            "ll17 +12.6%  ·  d07 -4.6%  ·  af01 +5.7%",
        ],
    },
    {
        "side": "bot",
        "col": 2,
        "dates": ["2026-12-22"],
        "theme": "p3",
        "kicker": "12-22  ·  R22–R24",
        "title": "TagDir & COC Starvation",
        "badge": "Max 11.3%",
        "bullets": [
            "Restored 512-set TagDir hash + PG NIXbar fix",
            "Eliminated COC lockWaiters starvation",
        ],
    },
    {
        "side": "bot",
        "col": 3,
        "dates": ["2026-12-25"],
        "theme": "ok",
        "kicker": "12-25  ·  R32 Sign-Off",
        "title": "Phase 3 Frozen (±5%)",
        "badge": "Sign-Off ±5%",
        "bullets": [
            "SLLC 152b seg (mode 3) + balanced COC subch",
            "ll17 -4.33% · d07 -4.73% · af01 +4.80%",
        ],
    },
]


def el(parent, tag, **attrs):
    return ET.SubElement(
        parent,
        f"{{{SVG}}}{tag}",
        {k.rstrip("_").replace("_", "-"): str(v) for k, v in attrs.items()},
    )


def txt(parent, x, y, content, *, size=11, color="#0f172a", weight=400, anchor="start", mono=False):
    node = el(
        parent,
        "text",
        x=f"{x:.1f}",
        y=f"{y:.1f}",
        fill=color,
        font_size=size,
        font_weight=weight,
        text_anchor=anchor,
        font_family=FONT_MONO if mono else FONT_SANS,
    )
    node.text = content
    return node


def date_x(date_str: str) -> float:
    dt = datetime.strptime(date_str, "%Y-%m-%d")
    return AXIS_X0 + ((dt - START_DATE).days / TOTAL_DAYS) * (AXIS_X1 - AXIS_X0)


def card_x(col: int) -> float:
    return MARGIN_X + col * (CARD_W + CARD_GAP)


def build_svg() -> ET.Element:
    root = ET.Element(
        f"{{{SVG}}}svg",
        {
            "viewBox": f"0 0 {WIDTH} {HEIGHT}",
            "width": str(WIDTH),
            "height": str(HEIGHT),
            "role": "img",
            "aria-label": "TuringSim DV2xx SoC internal ESL alignment milestones timeline (2026-12-12 to 2026-12-25)",
        },
    )

    # Outer card
    el(root, "rect", x=0, y=0, width=WIDTH, height=HEIGHT, rx=12, fill="#ffffff", stroke="#e2e8f0", stroke_width=1.5)

    # Header
    txt(root, MARGIN_X, 38, "TuringSim DV2xx SoC — Internal ESL Alignment Milestones (align Branch)", size=19, weight=700, color="#0f172a")
    txt(
        root,
        MARGIN_X,
        60,
        "Calendar-date milestone timeline (2026-12-12 → 2026-12-25)  ·  Phase 0–1 Static Config  →  Phase 2 bl00  →  Phase 3 Multi-Workload Sign-Off",
        size=11.5,
        color="#475569",
    )

    # Legend
    leg_y = 83
    lx = MARGIN_X
    legend_items = [
        ("p01", "Phase 0–1 Static Config"),
        ("p2", "Phase 2 bl00 Full-SoC"),
        ("p3", "Phase 3 Multi-Workload"),
        ("ok", "R32 Sign-Off (±5%)"),
    ]
    for key, label in legend_items:
        accent, fill, edge, _ = THEMES[key]
        el(root, "rect", x=lx, y=leg_y - 9, width=12, height=12, rx=3, fill=fill, stroke=accent, stroke_width=1.6)
        txt(root, lx + 18, leg_y + 1, label, size=10.5, color="#334155", weight=500)
        lx += len(label) * 6.5 + 48

    # Record which dates belong to top / bottom milestones so date labels never cross stems
    top_dates = {}
    bot_dates = {}
    for m in MILESTONES:
        target = top_dates if m["side"] == "top" else bot_dates
        for d in m["dates"]:
            target[d] = m["theme"]

    # Draw phase-colored timeline spine along AXIS_Y
    spine_segments = [
        ("2026-12-12", "2026-12-14", THEMES["p2"][0]),
        ("2026-12-14", "2026-12-24", THEMES["p3"][0]),
        ("2026-12-24", "2026-12-25", THEMES["ok"][0]),
    ]
    for d0, d1, col in spine_segments:
        el(
            root,
            "line",
            x1=f"{date_x(d0):.1f}",
            y1=f"{AXIS_Y:.1f}",
            x2=f"{date_x(d1):.1f}",
            y2=f"{AXIS_Y:.1f}",
            stroke=col,
            stroke_width=4.5,
            stroke_linecap="round",
        )

    # Connectors first (behind dots and cards)
    for m in MILESTONES:
        accent = THEMES[m["theme"]][0]
        cx = card_x(m["col"]) + CARD_W / 2.0
        ds = [date_x(d) for d in m["dates"]]
        if m["side"] == "top":
            card_edge_y = TOP_CARD_Y + CARD_H
            elbow_y = TOP_ELBOW_Y
            for dx in ds:
                el(root, "line", x1=f"{dx:.1f}", y1=f"{AXIS_Y:.1f}", x2=f"{dx:.1f}", y2=f"{elbow_y:.1f}", stroke=accent, stroke_width=1.8)
            min_x = min(ds + [cx])
            max_x = max(ds + [cx])
            el(root, "line", x1=f"{min_x:.1f}", y1=f"{elbow_y:.1f}", x2=f"{max_x:.1f}", y2=f"{elbow_y:.1f}", stroke=accent, stroke_width=1.8)
            el(root, "line", x1=f"{cx:.1f}", y1=f"{elbow_y:.1f}", x2=f"{cx:.1f}", y2=f"{card_edge_y:.1f}", stroke=accent, stroke_width=1.8)
        else:
            card_edge_y = BOT_CARD_Y
            elbow_y = BOT_ELBOW_Y
            for dx in ds:
                el(root, "line", x1=f"{dx:.1f}", y1=f"{AXIS_Y:.1f}", x2=f"{dx:.1f}", y2=f"{elbow_y:.1f}", stroke=accent, stroke_width=1.8)
            min_x = min(ds + [cx])
            max_x = max(ds + [cx])
            el(root, "line", x1=f"{min_x:.1f}", y1=f"{elbow_y:.1f}", x2=f"{max_x:.1f}", y2=f"{elbow_y:.1f}", stroke=accent, stroke_width=1.8)
            el(root, "line", x1=f"{cx:.1f}", y1=f"{elbow_y:.1f}", x2=f"{cx:.1f}", y2=f"{card_edge_y:.1f}", stroke=accent, stroke_width=1.8)

    # All 14 daily ticks + non-overlapping date labels
    for day in range(12, 26):
        dstr = f"2026-12-{day:02d}"
        dx = date_x(dstr)
        if dstr in top_dates:
            accent = THEMES[top_dates[dstr]][0]
            el(root, "circle", cx=f"{dx:.1f}", cy=f"{AXIS_Y:.1f}", r=6.5, fill="#ffffff", stroke=accent, stroke_width=2.6)
            el(root, "circle", cx=f"{dx:.1f}", cy=f"{AXIS_Y:.1f}", r=2.6, fill=accent)
            txt(root, dx, AXIS_Y + 21, f"12-{day:02d}", size=10.5, color=accent, weight=700, anchor="middle", mono=True)
        elif dstr in bot_dates:
            accent = THEMES[bot_dates[dstr]][0]
            r = 7.5 if dstr == "2026-12-25" else 6.5
            el(root, "circle", cx=f"{dx:.1f}", cy=f"{AXIS_Y:.1f}", r=r, fill=accent if dstr == "2026-12-25" else "#ffffff", stroke=accent, stroke_width=2.6)
            if dstr != "2026-12-25":
                el(root, "circle", cx=f"{dx:.1f}", cy=f"{AXIS_Y:.1f}", r=2.6, fill=accent)
            txt(root, dx, AXIS_Y - 14, f"12-{day:02d}", size=10.5, color=accent, weight=700, anchor="middle", mono=True)
        else:
            el(root, "line", x1=f"{dx:.1f}", y1=f"{AXIS_Y - 4:.1f}", x2=f"{dx:.1f}", y2=f"{AXIS_Y + 4:.1f}", stroke="#94a3b8", stroke_width=1.4)
            txt(root, dx, AXIS_Y + 21, f"12-{day:02d}", size=9.5, color="#94a3b8", weight=400, anchor="middle", mono=True)

    # Milestone cards
    for m in MILESTONES:
        accent, tint, edge, badge_ink = THEMES[m["theme"]]
        x = card_x(m["col"])
        y = TOP_CARD_Y if m["side"] == "top" else BOT_CARD_Y
        is_final = m["theme"] == "ok"

        # Card container + colored left/top accent bar
        el(
            root,
            "rect",
            x=f"{x:.1f}",
            y=f"{y:.1f}",
            width=CARD_W,
            height=CARD_H,
            rx=8,
            fill=tint if is_final else "#f8fafc",
            stroke=accent if is_final else "#cbd5e1",
            stroke_width=2.0 if is_final else 1.2,
        )
        el(root, "rect", x=f"{x:.1f}", y=f"{y:.1f}", width=CARD_W, height=4.5, rx=2, fill=accent)

        # Kicker (date & round)
        txt(root, x + 13, y + 23, m["kicker"], size=10, color=accent, weight=700, mono=True)

        # Outcome pill badge (top-right)
        bw = max(72, len(m["badge"]) * 5.9 + 14)
        bx = x + CARD_W - bw - 11
        el(root, "rect", x=f"{bx:.1f}", y=f"{y + 11:.1f}", width=f"{bw:.1f}", height=18, rx=9, fill=tint if not is_final else "#d1fae5", stroke=edge, stroke_width=1)
        txt(root, bx + bw / 2.0, y + 23.3, m["badge"], size=9.2, color=badge_ink, weight=700, anchor="middle")

        # Title
        txt(root, x + 13, y + 47, m["title"], size=13.2, color="#0f172a", weight=700)

        # Divider
        el(root, "line", x1=f"{x + 13:.1f}", y1=f"{y + 56:.1f}", x2=f"{x + CARD_W - 13:.1f}", y2=f"{y + 56:.1f}", stroke=edge if is_final else "#e2e8f0", stroke_width=1)

        # Two crisp bullet lines
        for i, line in enumerate(m["bullets"]):
            by = y + 76 + i * 20
            el(root, "circle", cx=f"{x + 17:.1f}", cy=f"{by - 3.5:.1f}", r=2.2, fill=accent)
            txt(root, x + 25, by, line, size=10.3, color="#334155", weight=400)

    # Bottom summary strip
    strip_y = 468
    el(root, "rect", x=MARGIN_X, y=strip_y, width=WIDTH - 2 * MARGIN_X, height=40, rx=8, fill="#f1f5f9", stroke="#e2e8f0", stroke_width=1)
    txt(
        root,
        MARGIN_X + 16,
        strip_y + 24,
        "R32 Frozen Sign-Off (SoC-only BIU replay, excl. Core epilogue):",
        size=10.8,
        color="#0f172a",
        weight=700,
    )
    badges = [
        ("ll17 -4.33%", "#2563eb", "#eff6ff", "#bfdbfe"),
        ("d07 -4.73%", "#059669", "#ecfdf5", "#a7f3d0"),
        ("af01 +4.80%", "#d97706", "#fffbeb", "#fde68a"),
        ("drained=1 / inFlight=0 / leaked=0", "#047857", "#d1fae5", "#6ee7b7"),
    ]
    px = MARGIN_X + 438
    for text_val, ink, bg, border in badges:
        pw = len(text_val) * 6.5 + 18
        el(root, "rect", x=f"{px:.1f}", y=f"{strip_y + 9:.1f}", width=f"{pw:.1f}", height=22, rx=11, fill=bg, stroke=border, stroke_width=1)
        txt(root, px + pw / 2.0, strip_y + 23.5, text_val, size=10, color=ink, weight=700, anchor="middle", mono=True)
        px += pw + 10

    # Footer
    txt(
        root,
        MARGIN_X,
        HEIGHT - 16,
        "Source: git branch align (b34c155..2fb970d, 2026-12-12 → 2026-12-25)  ·  Zero static *.cfg edits  ·  Optional R32 af01:hbm_q512: +2.41%",
        size=9.5,
        color="#64748b",
    )

    return root


def main():
    parser = argparse.ArgumentParser(description="Generate TuringSim DV2xx alignment milestone timeline SVG.")
    parser.add_argument(
        "--output",
        type=Path,
        default=Path(__file__).resolve().parent / "alignment_timeline.svg",
        help="Output SVG path.",
    )
    args = parser.parse_args()
    root = build_svg()
    ET.indent(root, space="  ")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(ET.tostring(root, encoding="unicode") + "\n", encoding="utf-8")
    print(f"Wrote {args.output}")


if __name__ == "__main__":
    main()
