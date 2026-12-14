#!/usr/bin/env python3
"""Compare MoonSim dv200_12top static parameters against an ESL export directory.

Extracts numeric/boolean config values only (no source code, comments, or paths)
and writes a sanitized CONFIG_DIFF.json + CONFIG_DIFF.md (< 50 KiB).

Stdlib only (Python 3.8+).
"""

import argparse
import json
import re
import sys
from pathlib import Path
from typing import Dict, List, Optional, Sequence, Tuple

from sanitize_check import CODE_PATTERNS, PATH_PATTERNS, audit_file

KV_EQ_RE = re.compile(r"^\s*([A-Za-z0-9_.]+)\s*=\s*([^#\n]+?)\s*$")
KV_WS_RE = re.compile(r"^\s*([A-Za-z0-9_.]+)\s+([^#\n]+?)\s*$")
_BRACKET_RE = re.compile(r"^[\[\{](.*)[\]\}]$")


def _scrub_cfg_str(s: str) -> str:
    """Redact punctuation/paths forbidden by sanitize_check while preserving parameter meaning."""
    t = str(s).strip()
    t = re.sub(r"[;{}]+", "", t).strip()
    t = t.replace("::", "_").replace("->", "_")
    for _, pat in PATH_PATTERNS:
        t = pat.sub("<PATH>", t)
    for name, pat in CODE_PATTERNS:
        if name in ("semicolon", "open_brace", "close_brace", "scope_op", "arrow_op"):
            continue
        t = pat.sub("<TOK> ", t)
    return re.sub(r"\s+", " ", t).strip()[:120]


def _norm_val(v: str) -> str:
    raw = v.strip()
    in_quote = None
    for idx, ch in enumerate(raw):
        if ch in ('"', "'") and (idx == 0 or raw[idx - 1] != "\\"):
            if in_quote is None:
                in_quote = ch
            elif in_quote == ch:
                in_quote = None
        elif in_quote is None and (ch == "#" or raw[idx : idx + 2] == "//"):
            raw = raw[:idx]
            break
    s = raw.strip().rstrip(";").strip().strip('"').strip("'").strip().rstrip(";").strip()
    m_br = _BRACKET_RE.match(s)
    if m_br:
        s = m_br.group(1).strip()
    if "," in s:
        s = ",".join(part.strip() for part in s.split(","))
    elif re.match(r"^-?\d+(?:\s+-?\d+)+$", s):
        s = ",".join(s.split())
    low = s.lower()
    if low == "true":
        return "1"
    if low == "false":
        return "0"
    try:
        if low.startswith("0x"):
            return str(int(low, 16))
        iv = int(s)
        return str(iv)
    except ValueError:
        pass
    try:
        fv = float(s)
        if fv.is_integer():
            return str(int(fv))
        return f"{fv:.6g}"
    except ValueError:
        return _scrub_cfg_str(s)


def parse_kv_file(path: Path) -> Dict[str, str]:
    out: Dict[str, str] = {}
    if not path.is_file():
        return out
    raw_lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
    if path.suffix.lower() == ".csv":
        import csv

        clean_rows = [
            ln.strip() for ln in raw_lines
            if ln.strip() and not ln.strip().startswith(("#", "//"))
        ]
        if clean_rows:
            sample = "\n".join(clean_rows[:10])
            delim = ","
            try:
                dialect = csv.Sniffer().sniff(sample, delimiters=",;\t")
                delim = dialect.delimiter
            except csv.Error:
                if clean_rows[0].count(";") > clean_rows[0].count(","):
                    delim = ";"
                elif clean_rows[0].count("\t") > clean_rows[0].count(","):
                    delim = "\t"
            parsed_rows = list(csv.reader(clean_rows, delimiter=delim))
        else:
            parsed_rows = []
        if parsed_rows:
            first_k = parsed_rows[0][0].strip().lower() if parsed_rows[0] else ""
            has_kv_header = first_k in ("key", "name", "param", "parameter")
            rows_to_scan = parsed_rows[1:] if has_kv_header else parsed_rows
            ident_rows = [
                r for r in rows_to_scan
                if len(r) >= 2 and re.match(r"^[A-Za-z_][A-Za-z0-9_.]{1,}$", r[0].strip())
            ]
            if all(len(r) == 2 for r in parsed_rows) and not has_kv_header:
                for r in parsed_rows:
                    k = _scrub_cfg_str(r[0])
                    if k:
                        out[k] = _norm_val(r[1])
            elif len(parsed_rows) >= 2 and has_kv_header and all(len(r) == 2 for r in parsed_rows[1:]):
                for r in parsed_rows[1:]:
                    k = _scrub_cfg_str(r[0])
                    if k:
                        out[k] = _norm_val(r[1])
            elif ident_rows and (
                has_kv_header or len(ident_rows) >= max(2, (len(rows_to_scan) * 3 + 3) // 4)
            ):
                for r in ident_rows:
                    k = _scrub_cfg_str(r[0])
                    if not k:
                        continue
                    cells = [c.strip() for c in r[1:]]
                    while cells and cells[-1] == "":
                        cells.pop()
                    if not cells:
                        continue
                    if len(cells) == 1:
                        out[k] = _norm_val(cells[0])
                    elif all(re.match(r"^(?:-?\d+(?:\.\d+)?|0x[0-9a-fA-F]+|true|false)$", c, re.IGNORECASE)
                             for c in cells):
                        out[k] = _norm_val(",".join(cells))
                    else:
                        out[k] = _norm_val(cells[0])
            elif len(parsed_rows) >= 2 and len(parsed_rows[0]) > 2:
                hdr, row0 = parsed_rows[0], parsed_rows[1]
                for i, h in enumerate(hdr):
                    if i < len(row0):
                        k = _scrub_cfg_str(h)
                        if k:
                            out[k] = _norm_val(row0[i])
        if out:
            return out

    section = ""
    for line in raw_lines:
        for c in ("#", "//"):
            pos = line.find(c)
            if pos >= 0:
                line = line[:pos]
        line = line.strip().rstrip(";").strip()
        if not line:
            continue
        if line.startswith("[") and line.endswith("]"):
            section = _scrub_cfg_str(line[1:-1])
            continue
        m = KV_EQ_RE.match(line) or KV_WS_RE.match(line)
        if not m:
            continue
        k = _scrub_cfg_str(m.group(1))
        v = _norm_val(m.group(2))
        if not k:
            continue
        full = f"{section}.{k}" if section and "." not in k else k
        out[k] = v
        if full != k:
            out[full] = v
    return out


def find_first(base: Path, patterns: Sequence[str]) -> Optional[Path]:
    if not base.exists():
        return None
    for pat in patterns:
        hits = sorted(base.glob(pat))
        for h in hits:
            if h.is_file():
                return h
    return None


def compare_maps(module: str, moon: Dict[str, str], esl: Dict[str, str]) -> dict:
    diffs = []
    moon_only = []
    matched = 0
    for k in sorted(moon):
        sk = _scrub_cfg_str(k)
        mv = _scrub_cfg_str(moon[k])
        if k in esl:
            ev = _scrub_cfg_str(esl[k])
            if mv == ev:
                matched += 1
            else:
                diffs.append({"key": sk, "moon": mv, "esl": ev})
        else:
            moon_only.append({"key": sk, "moon": mv})
    esl_only = [
        {"key": _scrub_cfg_str(k), "esl": _scrub_cfg_str(esl[k])}
        for k in sorted(esl) if k not in moon
    ][:80]
    return {
        "module": module,
        "matched_count": matched,
        "diff_count": len(diffs),
        "diffs": diffs,
        "moon_only_count": len(moon_only),
        "moon_only": moon_only[:80],
        "esl_only_count": len(esl_only),
        "esl_only": esl_only,
    }


def run_audit(esl_dir: Path, moon_repo: Path, out_dir: Path) -> dict:
    groups: List[Tuple[str, Path, Optional[Path]]] = [
        ("3dio", moon_repo / "noc-simulator/data/dv200/parameter_base/3Dio.cfg",
         find_first(esl_dir, ("parameter_base/3Dio.cfg", "**/3Dio.cfg"))),
        ("sllc", moon_repo / "noc-simulator/data/dv200_12top/sllc_d2d_12top.cfg",
         find_first(esl_dir, ("parameter_base/sllc_d2d*.toml", "parameter_base/sllc_d2d*.cfg", "**/sllc_d2d*.toml"))),
        ("coc", moon_repo / "memory-simulator/data/dv200_12top_coc.cfg",
         find_first(esl_dir, ("parameter_AI_top/coalesce*.cfg", "parameter_base/coalesce*.cfg", "**/coalesce*.cfg"))),
        ("hha", moon_repo / "memory-simulator/data/dv200_12top_hha.cfg",
         find_first(esl_dir, ("parameter_AI_bottom/hha*.conf", "parameter_AI_bottom/hha*.cfg",
                              "parameter_base/hha*.conf", "**/hha*.conf", "**/hha*.cfg"))),
        ("l2buffer", moon_repo / "memory-simulator/data/dv200_12top_l2buffer.cfg",
         find_first(esl_dir, ("parameter_AI_bottom/L2Buf*", "**/L2Buf*"))),
        ("daw", moon_repo / "memory-simulator/data/dv200_12top_daw.cfg",
         find_first(esl_dir, ("parameter_AI_bottom/*daw*.cfg", "parameter_base/*daw*.cfg", "**/*daw*.cfg"))),
    ]

    # HBM merges four ini files on the ESL side.
    moon_hbm = parse_kv_file(moon_repo / "memory-simulator/data/dv200_12top_hbm.cfg")
    esl_hbm: Dict[str, str] = {}
    for pat in ("**/public.ini", "**/pi_tdm.ini", "**/hbmsystem.ini", "**/48BA_*.ini"):
        f = find_first(esl_dir, (pat,))
        if f:
            esl_hbm.update(parse_kv_file(f))

    modules = []
    for name, mpath, epath in groups:
        m_kv = parse_kv_file(mpath)
        e_kv = parse_kv_file(epath) if epath else {}
        entry = compare_maps(name, m_kv, e_kv)
        entry["esl_found"] = epath is not None
        if epath is not None and not e_kv:
            raw_hint = [
                _scrub_cfg_str(ln)
                for ln in epath.read_text(encoding="utf-8", errors="replace").splitlines()
                if ln.strip()
            ][:2]
            entry["unparsed_hint"] = [h for h in raw_hint if h]
        modules.append(entry)
    hbm_entry = compare_maps("hbm", moon_hbm, esl_hbm)
    hbm_entry["esl_found"] = bool(esl_hbm)
    modules.append(hbm_entry)

    out_dir.mkdir(parents=True, exist_ok=True)
    report = {"modules": modules}
    json_p = out_dir / "CONFIG_DIFF.json"
    md_p = out_dir / "CONFIG_DIFF.md"
    json_p.write_text(json.dumps(report, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")

    lines = ["# Static Parameter Config Diff (MoonSim vs Internal)", ""]
    lines.append("| Module | ESL Found | Matched | Diffs | Moon-only | ESL-only |")
    lines.append("| --- | --- | ---: | ---: | ---: | ---: |")
    for m in modules:
        lines.append(
            f"| {m['module']} | {'YES' if m['esl_found'] else 'NO'} | "
            f"{m['matched_count']} | {m['diff_count']} | {m['moon_only_count']} | {m['esl_only_count']} |"
        )
    lines.append("")
    for m in modules:
        if m.get("unparsed_hint"):
            lines.append(f"## Unparsed Hint: {m['module']}")
            lines.append("")
            for hl in m["unparsed_hint"]:
                lines.append(f"- `{hl}`")
            lines.append("")
        if not m["diffs"]:
            continue
        lines.append(f"## Diffs: {m['module']}")
        lines.append("")
        lines.append("| Key | MoonSim | Internal |")
        lines.append("| --- | --- | --- |")
        for d in m["diffs"]:
            lines.append(f"| {d['key']} | {d['moon']} | {d['esl']} |")
        lines.append("")

    md_p.write_text("\n".join(lines), encoding="utf-8")
    for p in (json_p, md_p):
        errs, _ = audit_file(p)
        if errs:
            raise RuntimeError(f"sanitization failed for {p.name}: {errs}")
    return report


def main(argv: Sequence[str] = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--esl-dir", type=Path, required=True, help="ESL export directory (e.g. export_dv200_12top_2bot)")
    ap.add_argument("--moon-repo", type=Path, default=Path(__file__).resolve().parents[2],
                    help="MoonSim repository root")
    ap.add_argument("--out-dir", type=Path, required=True, help="directory to write CONFIG_DIFF.json/.md")
    args = ap.parse_args(argv)
    rep = run_audit(args.esl_dir, args.moon_repo, args.out_dir)
    diffs = sum(m["diff_count"] for m in rep["modules"])
    print(f"[OK] config audit complete: {diffs} value mismatch(es) across {len(rep['modules'])} modules -> {args.out_dir}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
