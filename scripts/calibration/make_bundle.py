#!/usr/bin/env python3
"""Package the Phase-0 calibration toolchain into a bundle that can be carried inside.

The bundle is self-describing: MANIFEST.json records the source commit and a SHA-256 per
file, SHA256SUMS.txt is verifiable with the standard `sha256sum -c` on both sides.

Stdlib only. Run from anywhere:
    python3 scripts/calibration/make_bundle.py --out /tmp/bundle --case <dir> [--case ...]
"""

import argparse
import hashlib
import json
import shutil
import subprocess
import sys
from pathlib import Path
from typing import List, Optional, Sequence

REPO = Path(__file__).resolve().parents[2]

# (repo path, bundle path). Scripts that the runner expects at the bundle root go there.
FIXED_FILES = (
    ("noc-simulator/tools/event_diff.py", "noc-simulator/tools/event_diff.py"),
    ("noc-simulator/tools/esl_shim.py", "noc-simulator/tools/esl_shim.py"),
    ("noc-simulator/tools/esl_snapshot.py", "noc-simulator/tools/esl_snapshot.py"),
    ("noc-simulator/tools/flit_to_canonical.py", "noc-simulator/tools/flit_to_canonical.py"),
    ("noc-simulator/tools/soc_calib_diff.py", "noc-simulator/tools/soc_calib_diff.py"),
    ("noc-simulator/tools/cfg_audit.py", "noc-simulator/tools/cfg_audit.py"),
    ("noc-simulator/tools/sanitize_check.py", "noc-simulator/tools/sanitize_check.py"),
    ("noc-simulator/tools/tests/test_calibration.py",
     "noc-simulator/tools/tests/test_calibration.py"),
    ("docs/calibration/esl_flit_map.json", "esl_flit_map.json"),
    ("docs/calibration/esl_field_map.template.json", "esl_field_map.template.json"),
    ("docs/calibration/EVENT_SCHEMA.md", "docs/calibration/EVENT_SCHEMA.md"),
    ("docs/calibration/MIN_CASE.md", "docs/calibration/MIN_CASE.md"),
    ("docs/calibration/PAIR_RUNBOOK.md", "docs/calibration/PAIR_RUNBOOK.md"),
    ("docs/calibration/PHASE0_CAPABILITY_QUESTIONS.md",
     "docs/calibration/PHASE0_CAPABILITY_QUESTIONS.md"),
    ("scripts/calibration/run_both.sh", "run_both.sh"),
)


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def git(*args: str) -> str:
    try:
        return subprocess.run(
            ["git", *args], cwd=REPO, capture_output=True, text=True, check=True
        ).stdout.strip()
    except (OSError, subprocess.CalledProcessError):
        return ""


def main(argv: Optional[Sequence[str]] = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--out", type=Path, required=True, help="bundle directory to create")
    ap.add_argument("--case", type=Path, action="append", default=[],
                    help="probe case directory (repeatable); copied to cases/<name>/")
    ap.add_argument("--force", action="store_true", help="overwrite an existing bundle")
    args = ap.parse_args(argv)

    out: Path = args.out.resolve()
    if out.exists() and any(out.iterdir()):
        if not args.force:
            print(f"[ERR] {out} exists and is not empty; pass --force", file=sys.stderr)
            return 2
        shutil.rmtree(out)
    out.mkdir(parents=True, exist_ok=True)

    copied: List[Path] = []
    for rel, dest in FIXED_FILES:
        src = REPO / rel
        if not src.is_file():
            print(f"[ERR] missing {rel}", file=sys.stderr)
            return 2
        dst = out / dest
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src, dst)
        copied.append(dst)

    for case in args.case:
        case = case.resolve()
        if not case.is_dir():
            print(f"[ERR] case dir not found: {case}", file=sys.stderr)
            return 2
        dst = out / "cases" / case.name
        if dst.exists():
            shutil.rmtree(dst)
        shutil.copytree(case, dst,
                        ignore=shutil.ignore_patterns("trace", "out", "*.o"))
        copied.extend(p for p in dst.rglob("*") if p.is_file())

    manifest = {
        "source_commit": git("rev-parse", "HEAD"),
        "source_branch": git("rev-parse", "--abbrev-ref", "HEAD"),
        "source_dirty": bool(git("status", "--porcelain")),
        "python": ">=3.8, stdlib only",
        "files": {},
    }
    lines = []
    for p in sorted(copied):
        rel = p.relative_to(out).as_posix()
        digest = sha256(p)
        manifest["files"][rel] = digest
        lines.append(f"{digest}  {rel}")

    (out / "MANIFEST.json").write_text(
        json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    (out / "SHA256SUMS.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
    (out / "RUNBOOK.md").write_text(_runbook(), encoding="utf-8")
    stub = out / "esl_run.sh"
    stub.write_text(_esl_run_stub(), encoding="utf-8")
    stub.chmod(0o755)

    print(f"[OK] bundle: {out}")
    print(f"[OK] files: {len(copied)}  commit: {manifest['source_commit'][:12] or 'unknown'}"
          f"{'  (dirty tree)' if manifest['source_dirty'] else ''}")
    return 0


def _esl_run_stub() -> str:
    return """#!/usr/bin/env bash
# Fill in the two lines marked TODO. This file never leaves the internal machine.
#   $1 = case name, $2 = output directory
set -euo pipefail
case_name="$1"
outdir="$2"
mkdir -p "$outdir/logs"
# TODO: run the internal simulator for $case_name
# TODO: write its per-flit log under $outdir/logs/  (any file names; the shim sniffs content)
"""


def _runbook() -> str:
    return """# 双跑 Runbook（内部执行）

1. 解包到不含空白的路径。
2. 自检工具链（不需要网络、不需要第三方库）：
   `python3 noc-simulator/tools/tests/test_calibration.py`
   应全部通过。
3. 先跑内置演示，确认差分器与脱敏审计工作正常：
   `python3 noc-simulator/tools/event_diff.py --demo --out out/demo.md`
   打开 `out/demo.md`，应看到 FAIL、首条偏差事务、以及「脱敏审计」章节。
4. 填一张 `field_map.json`（在 `esl_shim.py --template` 生成）：
   `python3 noc-simulator/tools/esl_shim.py --template out/field_map.json`
5. 准备 `esl_run.sh`：一个可执行脚本，参数为 `(case_name, outdir)`，负责把 ESL 的
   原始日志写到 `$outdir/raw.log`。这是唯一需要按内部实际情况编写的地方，
   不要把它带出。
6. 双跑一个 case：
   `MOON_BIN=<MoonSim 可执行文件> ./run_both.sh <case> out/<case>`
7. 把 `out/<case>/REPORT.md` 带出。若 REPORT.md 的「脱敏审计」不是「未发现」，
   先按提示处理，不要带出。

## 带出前 30 秒自检

- 全文搜索 `;` `{` `}` `::` `->` `if (`：应 0 命中。
- 全文搜索 `/home/`、`/work/`、盘符路径：应 0 命中。
- 报告里不得出现内部类名、函数名、文件名。
- 只带 `REPORT.md`（必要时加 `MANIFEST.json` 里对应 case 的统计摘要），
  不带 `raw.log`、不带 `esl_run.sh`、不带 `field_map.json`。
"""


if __name__ == "__main__":
    sys.exit(main())
