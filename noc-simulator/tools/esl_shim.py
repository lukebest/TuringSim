#!/usr/bin/env python3
"""Map an ESL-native log onto the canonical event CSV used by event_diff.py.

This is the shim that runs on the *internal* machine: it only renames fields, converts
time units and joins ids, so a weak agent can fill in a mapping table without reading code.

Usage
-----
  python3 esl_shim.py --template field_map.json
  python3 esl_shim.py --in raw.log --map field_map.json --out canonical.csv
  python3 esl_shim.py --in logdir/ --pattern '*_debug.txt' --map m.json --out canonical.csv

Mapping schema
--------------
CSV/TSV/JSONL logs name their columns:

  {"format": "csv", "columns": {canonical_field: raw_field, ...},
   "time": {"unit": "ps"|"ns"|"cycle", "ps_per_cycle": 357.142857},
   "event_alias": {"RAW": "INJECT"}, "node_alias": {...}, "defaults": {...}}

Free-form text logs use regex extractors plus ordered event rules:

  {"format": "text",
   "fields": {"cycle": {"regex": "^\\s*(\\d+)"}, ...},
   "event_rules": [{"contains": "TOP RXREQ", "event": "ARRIVE"}, ...],
   "transforms": {"bytes": "pow2"},
   "tx_id_from": ["addr", "channel"]}

`tx_id_from` matters for cross-simulator pairing: the transaction ids allocated by two
different simulators are unrelated, so pairing must key on stimulus-derived values
(address, channel) rather than on either side's internal id.

When `--in` is a directory, `node_role` is prefixed with the host id parsed from the file
name (e.g. HA_0_0_0_63_debug.txt -> HHA63), because these logs are written per HHA.

Stdlib only (Python 3.8+).
"""

import argparse
import csv
import io
import json
import math
import re
import sys
from pathlib import Path
from typing import Any, Dict, List, Optional, Sequence, Tuple

from event_diff import CANONICAL_EVENTS, CANONICAL_FIELDS, CANONICAL_HEADER

DEFAULT_PS_PER_CYCLE = 1000.0 / 2.8  # 2.8 GHz SoC reference
_DEFAULTS = {"node_role": "NA", "channel": "NA", "addr": "0", "bytes": 0, "eject_fail": 0}
_HOST_RE = re.compile(r"HA_(\d+)_(\d+)_(\d+)_(\d+)_")


def load_map(path: Path) -> Dict[str, Any]:
    with Path(path).open("r", encoding="utf-8") as f:
        cfg = json.load(f)
    cfg.setdefault("format", "csv")
    cfg.setdefault("columns", {})
    cfg.setdefault("time", {"unit": "cycle", "ps_per_cycle": DEFAULT_PS_PER_CYCLE})
    cfg.setdefault("event_alias", {})
    cfg.setdefault("node_alias", {})
    cfg.setdefault("defaults", {})
    return cfg


def parse_raw(text: str, mapping: Dict[str, Any],
              node_hint: Optional[str] = None) -> List[Dict[str, str]]:
    fmt = str(mapping.get("format", "csv")).lower()
    if fmt == "jsonl":
        return [json.loads(ln) for ln in text.splitlines() if ln.strip()]
    if fmt == "text":
        return _parse_text(text, mapping, node_hint)
    delimiter = "\t" if fmt == "tsv" else ","
    reader = csv.DictReader(io.StringIO(text), delimiter=delimiter)
    rows = [dict(row) for row in reader]
    if node_hint:
        for row in rows:
            row.setdefault("__node__", node_hint)
    return rows


def _parse_text(text: str, mapping: Dict[str, Any],
                node_hint: Optional[str] = None) -> List[Dict[str, str]]:
    """Extract fields by per-field regex, classify each line with ordered event rules.

    Lines matching no event rule are dropped: these logs interleave unrelated chatter and
    only events with a canonical meaning belong in the diff.
    """
    fields = {
        name: re.compile(spec["regex"])
        for name, spec in mapping.get("fields", {}).items()
        if isinstance(spec, dict) and spec.get("regex")
    }
    rules = []
    for rule in mapping.get("event_rules", []):
        ev = str(rule.get("event", "")).strip().upper()
        if not ev:
            continue
        if "regex" in rule:
            rules.append((re.compile(rule["regex"]), ev))
        elif "contains" in rule:
            rules.append((rule["contains"], ev))

    rows: List[Dict[str, str]] = []
    require = tuple(mapping.get("require", ()))
    only = str(mapping.get("only_tgt", "") or "").lower()
    t_lo = mapping.get("t_lo")
    t_hi = mapping.get("t_hi")
    records = text.splitlines()
    splitter = mapping.get("record_split")
    if splitter:
        # Some logs concatenate every record on one physical line; split on the
        # timestamp prefix instead of newlines.
        records = [r for r in re.split(splitter, text) if r.strip()]
    for line in records:
        if not line.strip():
            continue
        event = next((ev for pat, ev in rules
                      if (pat.search(line) if hasattr(pat, "search") else pat in line)), None)
        if event is None:
            continue
        row: Dict[str, str] = {"__event__": event}
        for name, pat in fields.items():
            m = pat.search(line)
            if m:
                row[name] = m.group(1) if m.groups() else m.group(0)
        if require and any(f not in row for f in require):
            continue
        # Early target filter: keeps the canonical CSV (and memory) bounded when the
        # internal log covers the whole chip.
        if only and str(row.get("addr", "")).lower() != only:
            continue
        if t_lo is not None or t_hi is not None:
            try:
                cyc = int(row.get("cycle", "0"))
            except ValueError:
                cyc = 0
            if (t_lo is not None and cyc < t_lo) or (t_hi is not None and cyc > t_hi):
                continue
        if node_hint:
            port = row.get("node_role") or row.get("port")
            row["node_role"] = f"{node_hint}_p{port}" if port else node_hint
        rows.append(row)
    return rows


def _parse_number(value: Any, transform: str) -> int:
    raw = str(value).strip()
    if transform == "pow2":
        return 1 << int(raw, 0)
    if transform == "hex":
        return int(raw, 16) if raw.lower().startswith(("0x", "0X")) else int(raw)
    return int(float(raw))


def to_cycle(value: Any, tm: Dict[str, Any]) -> int:
    unit = str(tm.get("unit", "cycle")).lower()
    raw = float(value)
    if unit == "cycle":
        return int(math.floor(raw + 0.5))
    ps_per_cycle = float(tm.get("ps_per_cycle", DEFAULT_PS_PER_CYCLE))
    if ps_per_cycle <= 0:
        raise ValueError("time.ps_per_cycle must be > 0")
    ps = raw * 1000.0 if unit == "ns" else raw
    return int(math.floor(ps / ps_per_cycle + 0.5))


def convert_rows(
    rows: Sequence[Dict[str, Any]], mapping: Dict[str, Any]
) -> Tuple[List[Dict[str, Any]], List[str]]:
    cols: Dict[str, str] = mapping.get("columns", {})
    is_text = str(mapping.get("format", "csv")).lower() == "text"
    ev_alias: Dict[str, str] = {k.upper(): v.upper() for k, v in mapping.get("event_alias", {}).items()}
    node_alias: Dict[str, str] = mapping.get("node_alias", {})
    transforms: Dict[str, str] = mapping.get("transforms", {})
    tx_id_from: Sequence[str] = mapping.get("tx_id_from", ())
    defaults: Dict[str, Any] = dict(_DEFAULTS)
    defaults.update(mapping.get("defaults", {}))
    tm: Dict[str, Any] = mapping.get("time", {})

    warnings: List[str] = []
    provided = set(cols)
    if is_text:
        provided |= set(mapping.get("fields", {}))
    for field in CANONICAL_FIELDS:
        optional = field in ("cycle", "event") or (field == "tx_id" and tx_id_from)
        if field in provided or optional:
            continue
        if field not in defaults:
            raise ValueError(f"mapping lacks both column and default for {field!r}")

    out: List[Dict[str, Any]] = []
    for lineno, row in enumerate(rows, start=2):
        def raw(field: str) -> Any:
            if field in cols:
                src = cols[field]
                if src not in row:
                    raise ValueError(
                        f"row {lineno}: column {src!r} (for {field}) not in header")
                return row[src]
            if is_text:
                if field == "node_role" and "__node__" in row:
                    return row["__node__"]
                key = "__event__" if field == "event" else field
                if key in row:
                    return row[key]
            if field in defaults:
                return defaults[field]
            raise ValueError(f"row {lineno}: no value or default for {field!r}")

        ev = str(raw("event")).strip().upper()
        ev = ev_alias.get(ev, ev)
        if ev not in CANONICAL_EVENTS:
            raise ValueError(
                f"row {lineno}: event {ev!r} is not canonical; add it to event_alias "
                f"(canonical: {', '.join(CANONICAL_EVENTS)})"
            )

        if tx_id_from:
            parts = []
            for f in tx_id_from:
                try:
                    val = str(raw(f)).strip()
                except ValueError:
                    continue
                if val and val not in ("NA", "0"):
                    parts.append(val)
            tx_id = "_".join(parts) or f"row{lineno}"
        else:
            tx_id = str(raw("tx_id")).strip()

        addr_val = str(raw("addr")).strip()
        if transforms.get("addr") == "low16" and addr_val.lower().startswith("0x"):
            addr_val = f"0x{int(addr_val, 16) & 0xFFFF:x}"
        node = str(raw("node_role")).strip()
        node = node_alias.get(node, node)
        out.append(
            {
                "cycle": to_cycle(raw("cycle"), tm),
                "tx_id": tx_id,
                "event": ev,
                "node_role": node,
                "channel": str(raw("channel")).strip().upper(),
                "addr": addr_val,
                "bytes": _parse_number(raw("bytes") or 0, transforms.get("bytes", "int")),
                "eject_fail": int(raw("eject_fail") or 0),
            }
        )

    out.sort(key=lambda e: e["cycle"])
    return out, warnings


def write_canonical(events: Sequence[Dict[str, Any]], path: Path) -> Path:
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    lines = [CANONICAL_HEADER]
    for e in events:
        lines.append(",".join(str(e[f]) for f in CANONICAL_FIELDS))
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")
    return path


def write_template(stream) -> None:
    tmpl = {
        "format": "text",
        "fields": {f: {"regex": ""} for f in CANONICAL_FIELDS},
        "event_rules": [],
        "time": {"unit": "ns", "ps_per_cycle": round(DEFAULT_PS_PER_CYCLE, 6)},
        "transforms": {"bytes": "pow2"},
        "tx_id_from": [],
        "node_alias": {},
        "defaults": dict(_DEFAULTS),
    }
    json.dump(tmpl, stream, ensure_ascii=False, indent=2)
    stream.write("\n")


def _node_hint(path: Path) -> Optional[str]:
    m = _HOST_RE.search(path.name)
    return f"HHA{m.group(4)}" if m else None


def main(argv: Optional[Sequence[str]] = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--in", dest="inp", type=Path, help="ESL-native log file or directory")
    ap.add_argument("--pattern", default="*_debug.txt", help="glob used when --in is a directory")
    ap.add_argument("--map", type=Path, help="field mapping JSON")
    ap.add_argument("--out", type=Path, help="canonical CSV to write")
    ap.add_argument("--template", type=Path, help="write a starter mapping and exit")
    ap.add_argument("--only-tgt", default=None,
                    help="keep only records whose target id matches (bounds memory)")
    ap.add_argument("--time-window", default=None,
                    help="t0:t1 absolute cycles; records outside are dropped during parsing")
    args = ap.parse_args(argv)

    if args.template:
        buf = io.StringIO()
        write_template(buf)
        args.template.write_text(buf.getvalue(), encoding="utf-8")
        print(f"[OK] template written to {args.template}")
        return 0

    if not (args.inp and args.map and args.out):
        ap.error("--in, --map and --out are required (or use --template)")

    mapping = load_map(args.map)
    if args.only_tgt:
        mapping["only_tgt"] = args.only_tgt
    if args.time_window:
        lo, hi = args.time_window.split(":")
        mapping["t_lo"] = int(lo)
        mapping["t_hi"] = int(hi)
    if args.inp.is_dir():
        files = sorted(args.inp.glob(args.pattern))
        if not files:
            print(f"[ERR] no files matching {args.pattern} in {args.inp}", file=sys.stderr)
            return 2
    else:
        files = [args.inp]

    events: List[Dict[str, Any]] = []
    warns: List[str] = []
    for path in files:
        text = path.read_text(encoding="utf-8", errors="replace")
        rows = parse_raw(text, mapping, _node_hint(path))
        conv, w = convert_rows(rows, mapping)
        events.extend(conv)
        warns.extend(w)

    events.sort(key=lambda e: e["cycle"])
    write_canonical(events, args.out)
    print(f"[OK] {len(events)} events from {len(files)} file(s) -> {args.out}")
    for w in warns:
        print(f"[WARN] {w}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
