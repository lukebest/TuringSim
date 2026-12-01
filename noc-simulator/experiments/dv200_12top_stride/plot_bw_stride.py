#!/usr/bin/env python3
"""Plot Hit/Miss bandwidth vs stride from run_stride_sweep.py summary.csv.

Pure-SVG output (no matplotlib dependency). Also writes PNG via cairosvg or
rsvg-convert when available; otherwise SVG alone is the deliverable.
"""

from __future__ import annotations

import argparse
import csv
import html
import shutil
import subprocess
import sys
from pathlib import Path


def load_rows(path: Path) -> list[dict]:
    with path.open() as f:
        return list(csv.DictReader(f))


def series(
    rows: list[dict], mode: str, metric: str = "GBps"
) -> tuple[list[int], list[float]]:
    key = metric if any(metric in r and r[metric] not in ("", None) for r in rows) else "GBps"
    pts = []
    for r in rows:
        if r["mode"] != mode or r.get("status", "ok") != "ok":
            continue
        raw = r.get(key, r.get("GBps", ""))
        if raw in ("", None):
            continue
        pts.append((int(r["stride"]), float(raw)))
    pts.sort(key=lambda x: x[0])
    if not pts:
        return [], []
    xs, ys = zip(*pts)
    return list(xs), list(ys)


def nice_max(v: float) -> float:
    if v <= 0:
        return 1.0
    import math

    exp = math.floor(math.log10(v))
    base = 10**exp
    for m in (1, 2, 2.5, 5, 10):
        cand = m * base
        if cand >= v * 1.05:
            return cand
    return 10 * base


def render_svg(xs: list[int], ys: list[float], title: str) -> str:
    width, height = 960, 540
    pad_l, pad_r, pad_t, pad_b = 72, 28, 48, 56
    plot_w = width - pad_l - pad_r
    plot_h = height - pad_t - pad_b
    xmin, xmax = 0, max(xs)
    ymin, ymax = 0.0, nice_max(max(ys) if ys else 1.0)

    def xmap(x: float) -> float:
        return pad_l + plot_w * ((x - xmin) / (xmax - xmin if xmax > xmin else 1))

    def ymap(y: float) -> float:
        return pad_t + plot_h * (1.0 - (y - ymin) / (ymax - ymin if ymax > ymin else 1))

    # grid
    parts = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" '
        f'viewBox="0 0 {width} {height}">',
        '<rect width="100%" height="100%" fill="#ffffff"/>',
        f'<text x="{width / 2:.1f}" y="28" text-anchor="middle" '
        f'font-family="DejaVu Sans, sans-serif" font-size="16" font-weight="600" '
        f'fill="#0f172a">{html.escape(title)}</text>',
    ]

    n_yg = 5
    for i in range(n_yg + 1):
        yv = ymin + (ymax - ymin) * i / n_yg
        y = ymap(yv)
        parts.append(
            f'<line x1="{pad_l}" y1="{y:.1f}" x2="{width - pad_r}" y2="{y:.1f}" '
            f'stroke="#e2e8f0" stroke-width="1"/>'
        )
        parts.append(
            f'<text x="{pad_l - 10}" y="{y + 4:.1f}" text-anchor="end" '
            f'font-family="DejaVu Sans, sans-serif" font-size="11" fill="#475569">'
            f"{yv:.0f}</text>"
        )

    # x ticks: about 8 labels
    n_xg = min(8, max(1, len(xs) - 1))
    for i in range(n_xg + 1):
        xv = xmin + (xmax - xmin) * i / n_xg
        x = xmap(xv)
        parts.append(
            f'<line x1="{x:.1f}" y1="{pad_t}" x2="{x:.1f}" y2="{pad_t + plot_h}" '
            f'stroke="#e2e8f0" stroke-width="1"/>'
        )
        parts.append(
            f'<text x="{x:.1f}" y="{pad_t + plot_h + 20}" text-anchor="middle" '
            f'font-family="DejaVu Sans, sans-serif" font-size="11" fill="#475569">'
            f"{int(round(xv))}</text>"
        )

    parts.append(
        f'<line x1="{pad_l}" y1="{pad_t}" x2="{pad_l}" y2="{pad_t + plot_h}" '
        f'stroke="#94a3b8" stroke-width="1.2"/>'
    )
    parts.append(
        f'<line x1="{pad_l}" y1="{pad_t + plot_h}" x2="{width - pad_r}" '
        f'y2="{pad_t + plot_h}" stroke="#94a3b8" stroke-width="1.2"/>'
    )
    parts.append(
        f'<text x="18" y="{pad_t + plot_h / 2:.1f}" text-anchor="middle" '
        f'font-family="DejaVu Sans, sans-serif" font-size="12" fill="#334155" '
        f'transform="rotate(-90 18 {pad_t + plot_h / 2:.1f})">Bandwidth (GB/s)</text>'
    )
    parts.append(
        f'<text x="{(pad_l + width - pad_r) / 2:.1f}" y="{height - 14}" '
        f'text-anchor="middle" font-family="DejaVu Sans, sans-serif" font-size="12" '
        f'fill="#334155">Stride (Bytes)</text>'
    )

    if len(xs) >= 2:
        pts = " ".join(f"{xmap(x):.2f},{ymap(y):.2f}" for x, y in zip(xs, ys))
        parts.append(
            f'<polyline fill="none" stroke="#1d4ed8" stroke-width="2" points="{pts}"/>'
        )
    for x, y in zip(xs, ys):
        parts.append(
            f'<circle cx="{xmap(x):.2f}" cy="{ymap(y):.2f}" r="2.4" fill="#1d4ed8"/>'
        )

    parts.append("</svg>")
    return "\n".join(parts)


def try_rasterize(svg_path: Path, png_path: Path) -> bool:
    if shutil.which("rsvg-convert"):
        proc = subprocess.run(
            ["rsvg-convert", "-o", str(png_path), str(svg_path)],
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
        )
        return proc.returncode == 0 and png_path.exists()
    if shutil.which("convert"):
        proc = subprocess.run(
            ["convert", str(svg_path), str(png_path)],
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
        )
        return proc.returncode == 0 and png_path.exists()
    try:
        import cairosvg  # type: ignore

        cairosvg.svg2png(url=str(svg_path), write_to=str(png_path))
        return png_path.exists()
    except Exception:
        return False


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument(
        "--summary",
        type=Path,
        default=Path(__file__).resolve().parent / "out" / "sweep_auto_cs" / "summary.csv",
    )
    p.add_argument(
        "--out-dir",
        type=Path,
        default=None,
        help="Defaults to summary.csv parent directory",
    )
    p.add_argument(
        "--metric",
        default="GBps_mid",
        help="CSV column to plot (default GBps_mid; falls back to GBps)",
    )
    p.add_argument(
        "--title-suffix",
        default="steady 20%–80%",
        help="Appended to plot titles",
    )
    args = p.parse_args()

    if not args.summary.exists():
        print(f"missing {args.summary}", file=sys.stderr)
        return 1

    out_dir = (args.out_dir or args.summary.parent).resolve()
    out_dir.mkdir(parents=True, exist_ok=True)
    rows = load_rows(args.summary)
    suffix = f" ({args.title_suffix})" if args.title_suffix else ""

    for mode, title, stem in (
        ("hit", f"Hit (COC + L2Buffer) — Bandwidth vs Stride{suffix}", "bw_vs_stride_hit"),
        ("miss", f"Miss (HBM) — Bandwidth vs Stride{suffix}", "bw_vs_stride_miss"),
    ):
        xs, ys = series(rows, mode, metric=args.metric)
        if not xs:
            print(f"no ok rows for mode={mode}", file=sys.stderr)
            return 2
        svg_path = out_dir / f"{stem}.svg"
        png_path = out_dir / f"{stem}.png"
        svg_path.write_text(render_svg(xs, ys, title))
        print(f"wrote {svg_path} ({len(xs)} points)", flush=True)
        if try_rasterize(svg_path, png_path):
            print(f"wrote {png_path}", flush=True)
        else:
            print(f"note: PNG rasterizer unavailable; SVG is primary at {svg_path}", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
