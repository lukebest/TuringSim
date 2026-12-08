#!/usr/bin/env bash
# 内部侧双跑入口：跑一次内部 ESL，把逐 flit 环网日志放进 $outdir/logs/。
#
# 用法：
#   ./esl_run.sh <case_name> <outdir>
#
# 环境变量：
#   ESL_DIR     内部 ESL 导出目录
#               （默认 ~/NPU_model/esl/TOP/top_Davinci/export_dv200_12top_2bot）
#   ESL_CYCLES  传给 ./sim 的周期上限（默认 5000；任务提前结束时 sim 会自己退出）
#
# ESL 的输入由 ESL_DIR/case/top.toml 决定。一次运行同时覆盖两个探针地址
# （0x8880000000 与 0x8020000000），case_name 只用于标记本次为哪个 case 服务。
set -euo pipefail

case_name="${1:?usage: esl_run.sh <case_name> <outdir>}"
outdir="${2:?usage: esl_run.sh <case_name> <outdir>}"

esl_dir="${ESL_DIR:-$HOME/NPU_model/esl/TOP/top_Davinci/export_dv200_12top_2bot}"
cycles="${ESL_CYCLES:-5000}"

[ -x "$esl_dir/sim" ] || { echo "[ERR] simulator not found: $esl_dir/sim" >&2; exit 2; }

mkdir -p "$outdir/logs"
outdir="$(cd "$outdir" && pwd)"
rm -rf "$outdir/logs"
mkdir -p "$outdir/logs"

cd "$esl_dir"
export LD_LIBRARY_PATH="$esl_dir/../lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

# 只收集本次运行写过的日志：先用 marker 记下时间，跑完按 mtime 过滤。
marker="$(mktemp)"
trap 'rm -f "$marker"' EXIT

echo "[esl] case=$case_name cycles=$cycles"
./sim "$cycles"

# RingDebug 是逐 flit 日志（pushFlitToIn / sendFlit / pushFlitToOutputBuffer）。
# 统一改成小写 _debug.txt，让 esl_shim.py 的默认 --pattern '*_debug.txt' 能匹配。
copied=0
while IFS= read -r -d '' f; do
    base="$(basename "$f")"
    cp -f "$f" "$outdir/logs/${base%_Debug.txt}_debug.txt"
    copied=$((copied + 1))
done < <(find log/RingLog -maxdepth 1 -type f -name '*_Debug.txt' \
              -newer "$marker" -size +0 -print0)

if [ "$copied" -eq 0 ]; then
    echo "[ERR] no per-flit logs produced under $esl_dir/log/RingLog" >&2
    exit 2
fi

echo "[OK] $copied per-flit log(s) -> $outdir/logs"
