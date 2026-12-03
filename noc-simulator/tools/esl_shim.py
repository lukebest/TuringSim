#!/usr/bin/env python3
"""Map an ESL-native log onto the canonical event CSV used by event_diff.py.

This is the shim that runs on the *internal* machine: it only renames fields and converts
time units, so a weak agent can fill in the mapping table without reading any source.

Usage
-----
  # 1. emit a starter mapping (all fields blank, one per canonical column)
  python3 esl_shim.py --template field_map.json

  # 2. fill in the mapping, then convert a real log
  python3 esl_shim.py --in raw.log --map field_map.json --out canonical.csv

Mapping schema
--------------
  {
    "format": "csv" | "tsv" | "jsonl" | "text",
    "columns":  {canonical_field: raw_field, ...},   # omit a field to use its default
    "time":     {"unit": "ps"|"ns"|"cycle", "ps_per_cycle": 357.142857},
    "event_alias":  {"RAW_OPCODE": "INJECT", ...},
    "node_alias":   {"raw_component": "SRC0", ...},
    "defaults": {"channel": "NA", "bytes": 0, "eject_fail": 0}
  }

Text logs (free-form lines with multi-word event phrases) use regex extractors instead of
column names, so column order and spacing do not matter:

  {
    "format": "text",
    "fields": {                       # regex searched per line; group 1 is the value
      "cycle":  {"regex": "^\\s*(\\d+)"},
      "tx_id":  {"regex": "\\btask[=: ]+(\\d+)"},
      "channel":{"regex": "\\b(REQ|RSP|SNP|DAT)\\b"}
    },
    "event_rules": [                  # first match wins, in order
      {"contains": "TOP RXREQ", "event": "ARRIVE"},
      {"regex": "TX(REQ|SNP|RSP|DAT) succ", "event": "INJECT"},
      {"contains": "no credit", "event": "BLOCK"}
    ],
    "transforms": {"bytes": "pow2"}   # bytes = 2**raw
  }

Stdlib only (Python 3.8+).
"""

import argparse
import csv
import io
import json
import math
import sys
from pathlib import Path
from typing import Any, Dict, List, Optional, Sequence, Tuple

from event_diff import CANONICAL_EVENTS, CANONICAL_FIELDS, CANONICAL_HEADER

DEFAULT_PS_PER_CYCLE = 1000.0 / 2.8  # 2.8 GHz SoC reference
_DEFAULTS = {"node_role": "NA", "channel": "NA", "addr": "0", "bytes": 0, "eject_fail": 0}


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


def parse_raw(text: str, mapping: Dict[str, Any]) -> List[Dict[str, str]]:
    fmt = str(mapping.get("format", "csv")).lower()
    if fmt == "jsonl":
        return [json.loads(ln) for ln in text.splitlines() if ln.strip()]
    if fmt == "text":
        return _parse_text(text, mapping)
    delimiter = "\t" if fmt == "tsv" else ","
    reader = csv.DictReader(io.StringIO(text), delimiter=delimiter)
    return [dict(row) for row in reader]


def _parse_text(text: str, mapping: Dict[str, Any]) -> List[Dict[str, str]]:
    """Extract fields from free-form lines by per-field regex plus ordered event rules.

    Lines matching no event rule are dropped: ESL logs interleave unrelated chatter, and
    only events that carry a canonical meaning belong in the diff.
    """
    import re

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
    for line in text.splitlines():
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
    defaults: Dict[str, Any] = dict(_DEFAULTS)
    defaults.update(mapping.get("defaults", {}))
    tm: Dict[str, Any] = mapping.get("time", {})

    warnings: List[str] = []
    for field in CANONICAL_FIELDS:
        if field not in cols and field not in ("cycle", "tx_id", "event"):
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
        node = str(raw("node_role")).strip()
        node = node_alias.get(node, node)
        out.append(
            {
                "cycle": to_cycle(raw("cycle"), tm),
                "tx_id": str(raw("tx_id")).strip(),
                "event": ev,
                "node_role": node,
                "channel": str(raw("channel")).strip().upper(),
                "addr": str(raw("addr")).strip(),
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
        "format": "csv",
        "columns": {f: "" for f in CANONICAL_FIELDS},
        "time": {"unit": "ps", "ps_per_cycle": round(DEFAULT_PS_PER_CYCLE, 6)},
        "event_alias": {},
        "node_alias": {},
        "defaults": dict(_DEFAULTS),
    }
    json.dump(tmpl, stream, ensure_ascii=False, indent=2)
    stream.write("\n")


def main(argv: Optional[Sequence[str]] = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--in", dest="inp", type=Path, help="ESL-native log")
    ap.add_argument("--map", type=Path, help="field mapping JSON")
    ap.add_argument("--out", type=Path, help="canonical CSV to write")
    ap.add_argument("--template", type=Path, help="write a starter mapping and exit")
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
    rows = parse_raw(args.inp.read_text(encoding="utf-8"), mapping)
    events, warns = convert_rows(rows, mapping)
    write_canonical(events, args.out)
    print(f"[OK] {len(events)} events -> {args.out}")
    for w in warns:
        print(f"[WARN] {w}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
