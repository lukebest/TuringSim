#!/usr/bin/env python3
"""Cycle-accurate event-level differential diagnoser for MoonSim vs the internal ESL.

Reads two canonical event CSVs (see docs/calibration/EVENT_SCHEMA.md), pairs events by
(tx_id, event, occurrence) and reports the chronologically earliest divergence. The report
is sanitised before it leaves the machine: no code syntax, no paths, no internal symbols.

Exit codes: 0 = PASS (0-cycle diff), 1 = FAIL (divergences found), 2 = usage/input error.

Stdlib only (Python 3.8+).
"""

import argparse
import math
import re
import statistics
import sys
from collections import Counter, defaultdict
from dataclasses import dataclass, field
from pathlib import Path
from typing import Dict, List, Optional, Sequence, Tuple

CANONICAL_FIELDS = (
    "cycle",
    "tx_id",
    "event",
    "node_role",
    "channel",
    "addr",
    "bytes",
    "eject_fail",
)
CANONICAL_HEADER = ",".join(CANONICAL_FIELDS)

# Fixed event vocabulary. Anything else means the shim mistranslated a field.
CANONICAL_EVENTS = (
    "INJECT",
    "ARRIVE",
    "EJECT",
    "COMPLETE",
    "BLOCK",
    "RETRY",
    "DROP",
)

# (tx_id, event, occurrence) is the pairing key.
Key = Tuple[str, str, int]


@dataclass
class Event:
    cycle: int
    tx_id: str
    event: str
    node_role: str
    channel: str
    addr: str
    bytes: int
    eject_fail: int
    occurrence: int = 0


@dataclass
class Divergence:
    kind: str  # CYCLE_SHIFT | EJECT_MISMATCH | MISSING_IN_EXT | EXTRA_IN_EXT
    sort_cycle: int
    tx_id: str
    event: str
    occurrence: int
    ref_cycle: Optional[int]
    ext_cycle: Optional[int]
    ref_eject: Optional[int]
    ext_eject: Optional[int]
    ref_node: str
    ext_node: str
    detail: str


@dataclass
class TxKpi:
    tx_id: str
    channel: str = "NA"
    t_inject: Optional[int] = None
    t_complete: Optional[int] = None
    max_eject: int = 0
    milestones: Dict[str, int] = field(default_factory=dict)

    @property
    def latency(self) -> Optional[int]:
        if self.t_inject is not None and self.t_complete is not None:
            return self.t_complete - self.t_inject
        return None


def load_canonical_csv(path: Path) -> List[Event]:
    """Parse a canonical event CSV, validating the header and every field."""
    text = Path(path).read_text(encoding="utf-8")
    lines = [ln for ln in text.splitlines() if ln.strip()]
    if not lines:
        raise ValueError(f"{path}: empty event log")
    header = [h.strip() for h in lines[0].split(",")]
    missing = set(CANONICAL_FIELDS) - set(header)
    extra = set(header) - set(CANONICAL_FIELDS)
    if missing or extra:
        raise ValueError(
            f"{path}: header must be exactly the canonical fields; "
            f"missing={sorted(missing)} extra={sorted(extra)}"
        )
    idx = {name: header.index(name) for name in CANONICAL_FIELDS}

    events: List[Event] = []
    for lineno, line in enumerate(lines[1:], start=2):
        parts = line.split(",")
        if len(parts) != len(header):
            raise ValueError(f"{path}:{lineno}: expected {len(header)} fields, got {len(parts)}")
        try:
            cycle = int(parts[idx["cycle"]])
            nbytes = int(parts[idx["bytes"]])
            eject = int(parts[idx["eject_fail"]])
        except ValueError as exc:
            raise ValueError(f"{path}:{lineno}: non-integer numeric field: {exc}") from exc
        event = parts[idx["event"]].strip().upper()
        if event not in CANONICAL_EVENTS:
            raise ValueError(
                f"{path}:{lineno}: unknown event {event!r}; canonical=({', '.join(CANONICAL_EVENTS)})"
            )
        events.append(
            Event(
                cycle=cycle,
                tx_id=parts[idx["tx_id"]].strip(),
                event=event,
                node_role=parts[idx["node_role"]].strip(),
                channel=parts[idx["channel"]].strip().upper(),
                addr=parts[idx["addr"]].strip(),
                bytes=nbytes,
                eject_fail=eject,
            )
        )

    # Stable sort by cycle so occurrence indices are deterministic across the two logs.
    events.sort(key=lambda e: e.cycle)
    seen: Counter = Counter()
    for ev in events:
        key = (ev.tx_id, ev.event)
        ev.occurrence = seen[key]
        seen[key] += 1
    return events


def index_events(events: Sequence[Event], mode: str = "tx_id") -> Dict[Key, Event]:
    """Index events under the pairing mode.

    ``tx_id``  uses the simulator's own transaction id — correct within one log, useless
    across two simulators (their id allocators are unrelated).
    ``addr``   uses the stimulus (address + channel + event) — the only key both sides can
    reproduce from the same input. Events without a real address are excluded.
    """
    out: Dict[Key, Event] = {}
    seen: Counter = Counter()
    for e in events:
        if mode == "addr":
            if e.addr in ("", "0"):
                continue
            base = (e.addr, e.channel, e.event)
        else:
            base = (e.tx_id, e.event)
        occ = seen[base]
        seen[base] += 1
        out[base + (occ,)] = e
    return out


def align_to_first(events: Sequence[Event]) -> List[Event]:
    """Rebase each log so its earliest event sits at cycle 0.

    Two simulators started independently do not share a time origin, so absolute cycles
    are not comparable across them; only within-log deltas are.
    """
    if not events:
        return []
    base = min(e.cycle for e in events)
    out = []
    for e in events:
        out.append(Event(e.cycle - base, e.tx_id, e.event, e.node_role, e.channel,
                         e.addr, e.bytes, e.eject_fail, e.occurrence))
    out.sort(key=lambda e: e.cycle)
    return out


def find_divergences(
    ref: Sequence[Event], ext: Sequence[Event], tol: int = 0, key: str = "tx_id"
) -> List[Divergence]:
    """Match events under the chosen key; return all divergences, earliest first."""
    ref_map = index_events(ref, key)
    ext_map = index_events(ext, key)
    out: List[Divergence] = []

    def label(k: Key) -> Tuple[str, str, int]:
        if key == "addr":
            addr, channel, event, occ = k
            return f"{addr}/{channel}", event, occ
        tx_id, event, occ = k
        return tx_id, event, occ

    for k in set(ref_map) | set(ext_map):
        tx_id, event, occ = label(k)
        r = ref_map.get(k)
        e = ext_map.get(k)

        if r is not None and e is None:
            out.append(
                Divergence(
                    "MISSING_IN_EXT", r.cycle, tx_id, event, occ,
                    r.cycle, None, r.eject_fail, None, r.node_role, "NONE",
                    f"内部第 {r.cycle} 拍触发 {event}（第 {occ + 1} 次），外部无对应事件",
                )
            )
            continue
        if r is None and e is not None:
            out.append(
                Divergence(
                    "EXTRA_IN_EXT", e.cycle, tx_id, event, occ,
                    None, e.cycle, None, e.eject_fail, "NONE", e.node_role,
                    f"外部第 {e.cycle} 拍多出 {event}（第 {occ + 1} 次），内部未触发",
                )
            )
            continue

        assert r is not None and e is not None
        delta = e.cycle - r.cycle
        if abs(delta) > tol:
            side = f"慢 {delta} 拍" if delta > 0 else f"快 {-delta} 拍"
            out.append(
                Divergence(
                    "CYCLE_SHIFT", min(r.cycle, e.cycle), tx_id, event, occ,
                    r.cycle, e.cycle, r.eject_fail, e.eject_fail,
                    r.node_role, e.node_role,
                    f"{event}（第 {occ + 1} 次）周期偏移：内部 {r.cycle} / 外部 {e.cycle}"
                    f"（外部{side}）；eject 内部 {r.eject_fail} / 外部 {e.eject_fail}",
                )
            )
        elif r.eject_fail != e.eject_fail:
            out.append(
                Divergence(
                    "EJECT_MISMATCH", min(r.cycle, e.cycle), tx_id, event, occ,
                    r.cycle, e.cycle, r.eject_fail, e.eject_fail,
                    r.node_role, e.node_role,
                    f"{event} 同在第 {r.cycle} 拍，但 eject 次数内部 {r.eject_fail}"
                    f" / 外部 {e.eject_fail}",
                )
            )

    out.sort(key=lambda d: (d.sort_cycle, d.tx_id, d.event, d.occurrence))
    return out


def build_tx_kpis(events: Sequence[Event]) -> Dict[str, TxKpi]:
    kpis: Dict[str, TxKpi] = {}
    for ev in events:
        k = kpis.get(ev.tx_id)
        if k is None:
            k = kpis[ev.tx_id] = TxKpi(ev.tx_id)
        if ev.channel != "NA":
            k.channel = ev.channel
        if ev.event == "INJECT" and k.t_inject is None:
            k.t_inject = ev.cycle
        if ev.event == "COMPLETE":
            k.t_complete = ev.cycle
        k.max_eject = max(k.max_eject, ev.eject_fail)
        k.milestones.setdefault(ev.event, ev.cycle)
    return kpis


def percentile(values: Sequence[float], p: float) -> float:
    if not values:
        return 0.0
    s = sorted(values)
    idx = (len(s) - 1) * p / 100.0
    lo, hi = math.floor(idx), math.ceil(idx)
    if lo == hi:
        return float(s[lo])
    return s[lo] + (s[hi] - s[lo]) * (idx - lo)


def channel_kpis(kpis: Dict[str, TxKpi]) -> Dict[str, Dict[str, float]]:
    grouped: Dict[str, List[TxKpi]] = defaultdict(list)
    for k in kpis.values():
        grouped["ALL"].append(k)
        grouped[k.channel].append(k)
    out: Dict[str, Dict[str, float]] = {}
    for name, items in grouped.items():
        lat = [k.latency for k in items if k.latency is not None]
        out[name] = {
            "tx": float(len(items)),
            "done": float(len(lat)),
            "avg_lat": round(statistics.mean(lat), 2) if lat else 0.0,
            "p99_lat": round(percentile(lat, 99), 2) if lat else 0.0,
            "max_eject": float(max((k.max_eject for k in items), default=0)),
        }
    return out


_SANITIZER = (
    (re.compile(r"::"), "C++ 作用域符"),
    (re.compile(r"->"), "指针运算符"),
    (re.compile(r";\s*$", re.MULTILINE), "行尾代码分号"),
    (
        re.compile(
            r"^\s*(?:if|else|while|for|switch|return|class|struct|namespace|template|void|include)\b.*[\(\{]",
            re.MULTILINE,
        ),
        "代码关键字",
    ),
    (re.compile(r"/(?:home|work|usr|opt|src|rtl|sim|mnt|data)/[\w\-./]+"), "本地文件路径"),
    (re.compile(r"[A-Za-z]:\\[\\\w\-. ]+"), "本地文件路径"),
    (re.compile(r"#\s*include\b"), "代码预处理指令"),
)


def sanitize(text: str, extra_forbidden: Sequence[str] = ()) -> Tuple[str, List[str]]:
    """Strip anything that looks like code, a path, or a named internal symbol."""
    warnings: List[str] = []
    cleaned = text
    for pattern, label in _SANITIZER:
        if pattern.search(cleaned):
            cleaned = pattern.sub("[REDACTED]", cleaned)
            warnings.append(f"已脱敏：{label}")
    for term in extra_forbidden:
        if term and term in cleaned:
            cleaned = cleaned.replace(term, "[REDACTED_TERM]")
            warnings.append("已脱敏：自定义禁用词")
    return cleaned, warnings


def delta_signature(divs: Sequence[Divergence], ref_kpi: Dict[str, TxKpi],
                    ext_kpi: Dict[str, TxKpi]) -> str:
    if not divs:
        return "全部事件与周期一致，偏差 0 拍。"
    first = divs[0]
    aligned = sum(
        1 for k in ref_kpi.values()
        if k.t_complete is not None and k.t_complete < first.sort_cycle
    )
    shifts = []
    for tid, r in ref_kpi.items():
        e = ext_kpi.get(tid)
        if e and r.latency is not None and e.latency is not None:
            shifts.append(e.latency - r.latency)
    nonzero = [s for s in shifts if s != 0]
    pattern = ""
    if nonzero:
        avg = statistics.mean(nonzero)
        side = f"慢 {avg:.1f} 拍" if avg > 0 else f"快 {-avg:.1f} 拍"
        pattern = (f"共 {len(nonzero)}/{len(shifts)} 条完成事务存在延迟偏移"
                   f"（外部平均{side}，范围 {min(nonzero)}..{max(nonzero)} 拍）。")
    return (
        f"第 {first.sort_cycle} 拍之前已有 {aligned} 条事务完全对齐；"
        f"首条偏差在第 {first.sort_cycle} 拍的事务 {first.tx_id}"
        f"（事件 {first.event}）：{first.detail}。{pattern}"
    )


def build_report(
    probe_id: str,
    ref: Sequence[Event],
    ext: Sequence[Event],
    divs: Sequence[Divergence],
    forbidden: Sequence[str] = (),
) -> Tuple[str, List[str]]:
    ref_kpi = build_tx_kpis(ref)
    ext_kpi = build_tx_kpis(ext)
    status = "PASS (0-cycle diff)" if not divs else f"FAIL ({len(divs)} 处事件偏差)"
    sig = delta_signature(divs, ref_kpi, ext_kpi)

    lines: List[str] = []
    lines.append(f"# 同机差分诊断报告：{probe_id}")
    lines.append("")
    lines.append(f"- 验收状态：{status}")
    lines.append(f"- 事件规模：内部 {len(ref)} 条 / 外部 {len(ext)} 条")
    lines.append(f"- 偏差特征：{sig}")
    lines.append("")

    lines.append("## 一、故障摘要（可直接粘贴给内部弱 agent）")
    lines.append("")
    if divs:
        first = divs[0]
        lines.append("```text")
        lines.append(f"探针编号：{probe_id}")
        lines.append(f"偏差现象：{sig}")
        lines.append(f"首条偏差事务：{first.tx_id} / 事件 {first.event}")
        lines.append(f"涉及节点：内部 {first.ref_node} / 外部 {first.ext_node}")
        lines.append("```")
    else:
        lines.append("本探针已周期对齐，无需向内部发起查询。")
    lines.append("")

    if divs:
        lines.append("## 二、最早的 10 条事件级偏差")
        lines.append("")
        lines.append("| 序号 | 周期(内/外) | 事务 | 事件 | 节点(内/外) | 类型 | eject(内/外) |")
        lines.append("| --- | --- | --- | --- | --- | --- | --- |")
        for i, d in enumerate(divs[:10], start=1):
            rc = "-" if d.ref_cycle is None else str(d.ref_cycle)
            ec = "-" if d.ext_cycle is None else str(d.ext_cycle)
            re_ = "-" if d.ref_eject is None else str(d.ref_eject)
            ee = "-" if d.ext_eject is None else str(d.ext_eject)
            lines.append(
                f"| {i} | {rc} / {ec} | {d.tx_id} | {d.event} | "
                f"{d.ref_node} / {d.ext_node} | {d.kind} | {re_} / {ee} |"
            )
        lines.append("")

        first_tx = divs[0].tx_id
        r_ms = ref_kpi.get(first_tx, TxKpi(first_tx)).milestones
        e_ms = ext_kpi.get(first_tx, TxKpi(first_tx)).milestones
        keys = sorted(set(r_ms) | set(e_ms),
                      key=lambda k: min(r_ms.get(k, 10**12), e_ms.get(k, 10**12)))
        lines.append(f"### 首条偏差事务 {first_tx} 的里程碑对比")
        lines.append("")
        lines.append("| 事件 | 内部周期 | 外部周期 | 差(外-内) |")
        lines.append("| --- | --- | --- | --- |")
        for k in keys:
            rc, ec = r_ms.get(k), e_ms.get(k)
            diff = f"{ec - rc:+d}" if rc is not None and ec is not None else "缺失"
            lines.append(f"| {k} | {rc if rc is not None else '-'} | "
                         f"{ec if ec is not None else '-'} | {diff} |")
        lines.append("")

    lines.append("## 三、分通道宏观指标对比")
    lines.append("")
    rk = channel_kpis(ref_kpi)
    ek = channel_kpis(ext_kpi)
    lines.append("| 通道 | 指标 | 内部 | 外部 | 差(外-内) |")
    lines.append("| --- | --- | --- | --- | --- |")
    labels = (("tx", "事务数"), ("done", "完成数"), ("avg_lat", "平均延迟"),
              ("p99_lat", "P99 延迟"), ("max_eject", "最大 eject 次数"))
    for ch in sorted(set(rk) | set(ek), key=lambda x: (x != "ALL", x)):
        for key, label in labels:
            rv = rk.get(ch, {}).get(key, 0.0)
            ev = ek.get(ch, {}).get(key, 0.0)
            lines.append(f"| {ch} | {label} | {rv} | {ev} | {round(ev - rv, 3):+} |")
    lines.append("")

    raw = "\n".join(lines)
    cleaned, warns = sanitize(raw, forbidden)
    lines = [cleaned, "", "## 四、脱敏审计", ""]
    if warns:
        lines.extend(f"- {w}" for w in warns)
    else:
        lines.append("- 未发现代码语法、路径或内部符号。")
    return "\n".join(lines) + "\n", warns


def _demo_dir(out: Path) -> Tuple[Path, Path]:
    """Synthetic pair: one aligned tx, one tx that ejects once more and lands 3 cycles late."""
    out.parent.mkdir(parents=True, exist_ok=True)
    ref_rows = [
        (10, "TX1", "INJECT", "SRC0", "REQ", "0x1000", 64, 0),
        (22, "TX1", "COMPLETE", "SRC0", "DAT", "0x1000", 64, 0),
        (30, "TX2", "INJECT", "SRC1", "REQ", "0x2000", 64, 0),
        (40, "TX2", "ARRIVE", "RING0", "REQ", "0x2000", 64, 0),
        (58, "TX2", "COMPLETE", "SRC1", "DAT", "0x2000", 64, 0),
    ]
    ext_rows = [
        (10, "TX1", "INJECT", "SRC0", "REQ", "0x1000", 64, 0),
        (22, "TX1", "COMPLETE", "SRC0", "DAT", "0x1000", 64, 0),
        (30, "TX2", "INJECT", "SRC1", "REQ", "0x2000", 64, 0),
        (40, "TX2", "ARRIVE", "RING0", "REQ", "0x2000", 64, 1),
        (61, "TX2", "COMPLETE", "SRC1", "DAT", "0x2000", 64, 1),
    ]
    paths = []
    for name, rows in (("_demo_ref.csv", ref_rows), ("_demo_ext.csv", ext_rows)):
        p = out.parent / name
        body = "\n".join(",".join(str(c) for c in r) for r in rows)
        p.write_text(CANONICAL_HEADER + "\n" + body + "\n", encoding="utf-8")
        paths.append(p)
    return paths[0], paths[1]


def main(argv: Optional[Sequence[str]] = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--probe", default="UNKNOWN")
    ap.add_argument("--ref", type=Path, help="internal (reference) canonical CSV")
    ap.add_argument("--ext", type=Path, help="external (replica) canonical CSV")
    ap.add_argument("--out", type=Path, default=Path("diff_report.md"))
    ap.add_argument("--tol", type=int, default=0, help="allowed cycle tolerance (default 0)")
    ap.add_argument("--only-addr", default=None,
                    help="keep only events whose addr matches (one probe target)")
    ap.add_argument("--only-bytes", type=int, default=None,
                    help="keep only events of this size (needs a log that carries size)")
    ap.add_argument("--limit", type=int, default=None,
                    help="keep only the first N events per side (bounded slice after filtering)")
    ap.add_argument("--window", default=None,
                    help="t0:t1 absolute cycles kept on both sides (same stimulus clock)")
    ap.add_argument("--ref-since", type=int, default=None,
                    help="drop reference events before this absolute cycle (skips startup traffic)")
    ap.add_argument("--only-tx-file", default=None,
                    help="CSV whose column --tx-col lists the transaction ids to compare")
    ap.add_argument("--tx-col", type=int, default=5, help="0-based column of the id (default 5)")
    ap.add_argument("--only-channel", action="append", default=None,
                    help="keep only this CHI channel (REQ/RSP/SNP/DAT); repeat for a set")
    ap.add_argument("--only-node", default=None,
                    help="keep only events whose node_role matches this regex (same die both sides)")
    ap.add_argument("--key", choices=("tx_id", "addr"), default="tx_id",
                    help="pairing key: local transaction id, or stimulus address+channel")
    ap.add_argument("--align", choices=("none", "first"), default="none",
                    help="rebase each log to its first event (cross-simulator runs do not "
                         "share a time origin)")
    ap.add_argument("--forbidden", action="append", default=[],
                    help="extra term to redact (repeatable)")
    ap.add_argument("--forbidden-file", type=Path,
                    help="file with one forbidden term per line")
    ap.add_argument("--demo", action="store_true", help="run on a synthetic pair")
    args = ap.parse_args(argv)

    forbidden = list(args.forbidden)
    if args.forbidden_file:
        forbidden += [ln.strip() for ln in
                      args.forbidden_file.read_text(encoding="utf-8").splitlines()
                      if ln.strip()]

    if args.demo:
        ref_p, ext_p = _demo_dir(args.out)
    else:
        if not args.ref or not args.ext:
            ap.error("--ref and --ext are required unless --demo is given")
        ref_p, ext_p = args.ref, args.ext

    ref = load_canonical_csv(ref_p)
    ext = load_canonical_csv(ext_p)
    if args.only_tx_file:
        keep = set()
        with open(args.only_tx_file, "r", encoding="utf-8") as f:
            for line in f:
                line = line.strip()
                if not line or line.startswith("#"):
                    continue
                parts = line.split(",")
                if len(parts) > args.tx_col:
                    keep.add(parts[args.tx_col].strip())
        ref = [e for e in ref if e.tx_id in keep]
        ext = [e for e in ext if e.tx_id in keep]
    if args.only_channel:
        want = {c.upper() for c in args.only_channel}
        ref = [e for e in ref if e.channel.upper() in want]
        ext = [e for e in ext if e.channel.upper() in want]
    if args.only_node:
        pat = re.compile(args.only_node)
        ref = [e for e in ref if pat.search(e.node_role)]
        ext = [e for e in ext if pat.search(e.node_role)]
    if args.limit is not None:
        # limit 0 = compare only as far as the shorter side goes; any other value caps both.
        n = min(len(ref), len(ext)) if args.limit == 0 else args.limit
        ref = sorted(ref, key=lambda e: e.cycle)[:n]
        ext = sorted(ext, key=lambda e: e.cycle)[:n]
    if args.window:
        lo, hi = (int(x) for x in args.window.split(":"))
        ref = [e for e in ref if lo <= e.cycle <= hi]
        ext = [e for e in ext if lo <= e.cycle <= hi]
    if args.ref_since is not None:
        ref = [e for e in ref if e.cycle >= args.ref_since]
    if args.only_bytes is not None:
        ref = [e for e in ref if e.bytes == args.only_bytes]
        ext = [e for e in ext if e.bytes == args.only_bytes]
    if args.only_addr:
        want = args.only_addr.lower()
        ref = [e for e in ref if e.addr.lower() == want]
        ext = [e for e in ext if e.addr.lower() == want]
    if args.align == "first":
        ref = align_to_first(ref)
        ext = align_to_first(ext)
    divs = find_divergences(ref, ext, args.tol, args.key)
    md, warns = build_report(args.probe, ref, ext, divs, forbidden)
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(md, encoding="utf-8")

    print(f"[{'PASS' if not divs else 'FAIL'}] probe={args.probe} "
          f"divergences={len(divs)} out={args.out}")
    if warns:
        print("[SANITIZED] " + "; ".join(warns))
    return 0 if not divs else 1


if __name__ == "__main__":
    sys.exit(main())
