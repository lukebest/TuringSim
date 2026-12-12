#!/usr/bin/env python3
"""Sanitization and export-size gate for files leaving the internal ESL machine.

Enforces three rules on every artifact before it can be carried out:
  1. File size strictly below --max-bytes (default 900 KiB < 1 MiB limit).
  2. Zero code syntax patterns (; { } :: -> if( for( #include) inside text/JSON values.
  3. Zero source/host paths or file-extension leaks (/home/, /work/, .cpp, .hpp, .h).

Stdlib only (Python 3.8+).
"""

import argparse
import json
import re
import sys
from pathlib import Path
from typing import Any, List, Sequence, Tuple

DEFAULT_MAX_BYTES = 900 * 1024
WARN_BYTES = 512 * 1024

CODE_PATTERNS: Tuple[Tuple[str, re.Pattern], ...] = (
    ("semicolon", re.compile(r";")),
    ("open_brace", re.compile(r"\{")),
    ("close_brace", re.compile(r"\}")),
    ("scope_op", re.compile(r"::")),
    ("arrow_op", re.compile(r"->")),
    ("if_stmt", re.compile(r"\bif\s*\(")),
    ("for_stmt", re.compile(r"\bfor\s*\(")),
    ("while_stmt", re.compile(r"\bwhile\s*\(")),
    ("cpp_include", re.compile(r"#include\b")),
)

PATH_PATTERNS: Tuple[Tuple[str, re.Pattern], ...] = (
    ("unix_abs_path", re.compile(r"(?:^|[\s\"'`(])/(?:home|work|usr|opt|src|Users|data|tmp)/[^\s\"'`)]+")),
    ("win_drive_path", re.compile(r"\b[A-Za-z]:\\")),
    ("esl_tree_ref", re.compile(r"\besl/(?:MODEL|TOP|src|include)\b")),
    ("cpp_filename", re.compile(r"\b[A-Za-z0-9_]+\.(?:cpp|cxx|cc|hpp|hxx|hh)\b")),
)


def _iter_json_strings(obj: Any, prefix: str = "$"):
    if isinstance(obj, dict):
        for k, v in obj.items():
            yield f"{prefix}.key", str(k)
            yield from _iter_json_strings(v, f"{prefix}.{k}")
    elif isinstance(obj, list):
        for i, v in enumerate(obj):
            yield from _iter_json_strings(v, f"{prefix}[{i}]")
    elif isinstance(obj, str):
        yield prefix, obj


def audit_file(
    path: Path,
    max_bytes: int = DEFAULT_MAX_BYTES,
    forbidden: Sequence[str] = (),
) -> Tuple[List[str], List[str]]:
    """Return (errors, warnings) for one file."""
    errors: List[str] = []
    warnings: List[str] = []

    if not path.is_file():
        return [f"{path}: file not found"], warnings

    size = path.stat().st_size
    if size >= max_bytes:
        errors.append(f"{path}: size {size} bytes exceeds export cap {max_bytes}")
    elif size > WARN_BYTES:
        warnings.append(f"{path}: size {size} bytes exceeds soft target {WARN_BYTES}")

    raw = path.read_text(encoding="utf-8", errors="replace")
    extra_pats = [(f"forbidden:{w}", re.compile(re.escape(w))) for w in forbidden if w]

    if path.suffix.lower() == ".json":
        try:
            parsed = json.loads(raw)
        except json.JSONDecodeError as exc:
            errors.append(f"{path}: invalid JSON: {exc}")
            return errors, warnings
        for loc, text in _iter_json_strings(parsed):
            for name, pat in (*CODE_PATTERNS, *PATH_PATTERNS, *extra_pats):
                if pat.search(text):
                    errors.append(f"{path} {loc}: matched {name} in {text[:80]!r}")
                    if len(errors) >= 20:
                        return errors, warnings
    else:
        for lineno, line in enumerate(raw.splitlines(), start=1):
            for name, pat in (*CODE_PATTERNS, *PATH_PATTERNS, *extra_pats):
                if pat.search(line):
                    errors.append(f"{path}:{lineno}: matched {name}")
                    if len(errors) >= 20:
                        return errors, warnings

    return errors, warnings


def main(argv: Sequence[str] = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("files", nargs="+", type=Path, help="artifact file(s) to check before export")
    ap.add_argument("--max-bytes", type=int, default=DEFAULT_MAX_BYTES,
                    help=f"maximum bytes allowed per file (default {DEFAULT_MAX_BYTES})")
    ap.add_argument("--forbidden", action="append", default=[], help="extra forbidden token (repeatable)")
    ap.add_argument("--forbidden-file", type=Path, help="file with one forbidden token per line")
    args = ap.parse_args(argv)

    forbidden = list(args.forbidden)
    if args.forbidden_file and args.forbidden_file.is_file():
        forbidden.extend(
            ln.strip() for ln in args.forbidden_file.read_text(encoding="utf-8").splitlines() if ln.strip()
        )

    all_errors: List[str] = []
    all_warnings: List[str] = []
    for p in args.files:
        errs, warns = audit_file(p, max_bytes=args.max_bytes, forbidden=forbidden)
        all_errors.extend(errs)
        all_warnings.extend(warns)

    for w in all_warnings:
        print(f"[WARN] {w}", file=sys.stderr)
    if all_errors:
        for e in all_errors:
            print(f"[BLOCKED] {e}", file=sys.stderr)
        return 1

    total = sum(p.stat().st_size for p in args.files if p.is_file())
    print(f"[SAFE TO EXPORT] {len(args.files)} file(s), total={total} bytes (< {args.max_bytes})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
