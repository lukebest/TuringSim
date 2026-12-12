#!/usr/bin/env bash
# 内部侧双跑入口：跑一次内部 ESL，把逐 flit 环网日志放进 $outdir/logs/。
#
# 用法：
#   ./esl_run.sh <case_name> <outdir>
#
# 环境变量：
#   ESL_DIR     内部 ESL 导出目录
#               （默认 ~/NPU_model/esl/TOP/top_Davinci/export_dv200_12top_2bot）
#   ESL_CYCLES  传给 ./sim 的周期上限（默认按用例给：n2one 20000，其余 5000；
#               任务提前结束时 sim 会自己退出）
#
# 仿真器只读 ESL_DIR/case/top.toml；这里按 case_name 切到对应的内部用例。
# 三个内部用例的核数/地址已固定在 case/mbtest_calib_* 里。
set -euo pipefail

case_name="${1:?usage: esl_run.sh <case_name> <outdir>}"
outdir="${2:?usage: esl_run.sh <case_name> <outdir>}"

esl_dir="${ESL_DIR:-$HOME/NPU_model/esl/TOP/top_Davinci/export_dv200_12top_2bot}"

[ -x "$esl_dir/sim" ] || { echo "[ERR] simulator not found: $esl_dir/sim" >&2; exit 2; }

case "$case_name" in
    calibration_min)      esl_case="mbtest_calib_min_core1_addr8880";     default_cycles=5000 ;;
    calibration_min_req)  esl_case="mbtest_calib_min_req_core1_addr8020"; default_cycles=5000 ;;
    calibration_n2one)    esl_case="mbtest_calib_n2one_core8_addr8020";   default_cycles=20000 ;;
    calibration_stim_bl00|bl00) esl_case="mbtest_bl00";                   default_cycles=12000 ;;
    *) echo "[ERR] no internal case for $case_name" >&2; exit 2 ;;
esac
cycles="${ESL_CYCLES:-$default_cycles}"

mkdir -p "$outdir/logs"
outdir="$(cd "$outdir" && pwd)"
rm -rf "$outdir/logs"
mkdir -p "$outdir/logs"

cd "$esl_dir"
export LD_LIBRARY_PATH="$esl_dir/../lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

# 标记本次运行起始时间，跑完按 mtime 收集。
marker="$(mktemp)"
trap 'rm -f "$marker"' EXIT

if [ "$esl_case" = "mbtest_bl00" ] && [ -x "$esl_dir/run_bl00.sh" ]; then
    echo "[esl] case=$case_name internal=run_bl00.sh cycles=$cycles"
    CYCLES="$cycles" QUIET_LOGS=0 OUT="$outdir/AicReqStimulus_bl00.csv" "$esl_dir/run_bl00.sh"
else
    case_rel="case/$esl_case"
    if [ "$esl_case" = "mbtest_bl00" ]; then
        case_rel="$(ls -d microbench_all/mbtest_bl00_* 2>/dev/null | head -1 || true)"
    fi
    [ -n "$case_rel" ] && [ -d "$esl_dir/$case_rel" ] || {
        echo "[ERR] internal case not found: $esl_case" >&2; exit 2
    }
    # 仿真器固定读 ./case/top.toml，切到本次用例并在退出时恢复。
    top_bak="$(mktemp)"
    cp -p case/top.toml "$top_bak"
    trap 'cp -p "$top_bak" case/top.toml && rm -f "$top_bak" "$marker"' EXIT
    printf 'chip0.die0 ./%s/ sq_top.toml\n' "$case_rel" > case/top.toml

    echo "[esl] case=$case_name internal=$case_rel cycles=$cycles"
    ./sim "$cycles"
fi

# RingDebug 是逐 flit 日志（pushFlitToIn / sendFlit / pushFlitToOutputBuffer）。
# 统一改成小写 _debug.txt，让 esl_shim.py 的默认 --pattern '*_debug.txt' 能匹配。
copied=0
if [ -d log/RingLog ]; then
    while IFS= read -r -d '' f; do
        base="$(basename "$f")"
        cp -f "$f" "$outdir/logs/${base%_Debug.txt}_debug.txt"
        copied=$((copied + 1))
    done < <(find log/RingLog -maxdepth 1 -type f -name '*_Debug.txt' \
                  -newer "$marker" -size +0 -print0)
fi

# Collect any newer non-empty module logs (HA, Coalesce, 3DIO, L2, HBM, SLLC, RingPerf)
# for multi-layer SoC differential analysis (soc_calib_diff.py).
extra_copied=0
for sub in HALog CoalesceLog 3DioLog L2Log HBMCLog SllcLog RingLog/perf; do
    [ -d "log/$sub" ] || continue
    dest="$outdir/logs/${sub//\//_}"
    mkdir -p "$dest"
    while IFS= read -r -d '' f; do
        cp -f "$f" "$dest/$(basename "$f")"
        extra_copied=$((extra_copied + 1))
    done < <(find "log/$sub" -maxdepth 2 -type f -newer "$marker" -size +0 ! -name 'AicReqStimulus.csv*' -print0)
done

if [ "$copied" -eq 0 ] && [ "$extra_copied" -eq 0 ]; then
    echo "[ERR] no logs produced under $esl_dir/log" >&2
    exit 2
fi

echo "[OK] $copied per-flit log(s) + $extra_copied module log(s) -> $outdir/logs"
