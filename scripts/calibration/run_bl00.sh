#!/bin/bash
#=======================================================================================================================
# run_bl00.sh - run the bl00 microbench in export_dv200_12top_2bot and collect AicReqStimulus.csv
#
# Usage:
#   ./run_bl00.sh                     # full run (./sim 0 until all tasks finish)
#   CYCLES=200000 ./run_bl00.sh       # stop after a cycle cap (partial data)
#   THREADS=8 ./run_bl00.sh           # override esl_top_thread_cnt for this run (restored afterwards)
#   OUT=my_bl00.csv ./run_bl00.sh     # custom output file
#   TIMEOUT_SEC=3600 ./run_bl00.sh    # wall-clock timeout
#   QUIET_LOGS=0 ./run_bl00.sh        # keep the project's full logging (WARNING: many GB per run)
#
# What it does:
#   1. points case/top.toml at microbench_all/mbtest_bl00_... (restored on exit),
#   2. by default quiets every logger except RingAicReq and forces L1.5 tag off/off
#      (both files restored on exit),
#   3. runs ./sim <CYCLES> with LD_LIBRARY_PATH=../lib (same environment as run.csh),
#   4. concatenates rotated AicReqStimulus.csv parts (.N -> .1 -> main) into OUT and validates it.
#
# Expected full-run result (current model build): 1,018,920 rows, cycles 1898..~38918,
# 6 columns (...,axiid), exit message "whole system exit at cycles : <N>".
#=======================================================================================================================
set -u

EXP="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$EXP" || exit 1

CYCLES="${CYCLES:-0}"
THREADS="${THREADS:-}"
OUT="${OUT:-AicReqStimulus_bl00.csv}"
QUIET_LOGS="${QUIET_LOGS:-1}"
TIMEOUT_SEC="${TIMEOUT_SEC:-0}"
TS="$(date +%Y%m%d_%H%M%S)"
RUNLOG="$EXP/mb_run_logs/bl00_run_${TS}.out"

for v in CYCLES TIMEOUT_SEC; do
    eval "val=\$$v"
    case "$val" in (*[!0-9]*) echo "ERROR: $v must be a non-negative integer (got '$val')" >&2; exit 2;; esac
done
case "$THREADS" in ('') ;; (*[!0-9]*) echo "ERROR: THREADS must be an integer (got '$THREADS')" >&2; exit 2;; esac

CASE_DIR_REL="$(ls -d microbench_all/mbtest_bl00_* 2>/dev/null | head -1)"
if [ -z "$CASE_DIR_REL" ] || [ ! -d "$CASE_DIR_REL" ]; then
    echo "ERROR: bl00 case not found under $EXP/microbench_all" >&2
    exit 1
fi

TOPLINE="chip0.die0 ./${CASE_DIR_REL}/ sq_top.toml"
mkdir -p "$EXP/mb_run_logs"

#-----------------------------------------------------------------------------------------------------------------------
# backups + restore trap
#-----------------------------------------------------------------------------------------------------------------------
TOPBACKUP="$(mktemp)";  cp -p case/top.toml "$TOPBACKUP"
CFGBACKUP=""
CPBACKUP=""
SOCBACKUP=""

restore() {
    [ -n "$TOPBACKUP" ] && cp -p "$TOPBACKUP" case/top.toml && rm -f "$TOPBACKUP"
    [ -n "$CFGBACKUP" ] && cp -p "$CFGBACKUP" parameter_base/log_config.toml && rm -f "$CFGBACKUP"
    [ -n "$CPBACKUP" ] && cp -p "$CPBACKUP" parameter_AI_top/coalesce_buffer.cfg && rm -f "$CPBACKUP"
    [ -n "$SOCBACKUP" ] && cp -p "$SOCBACKUP" soc_mp.cfg && rm -f "$SOCBACKUP"
}
trap restore EXIT
trap 'exit 130' INT TERM

# Optional quiet logging: keep only the RingAicReq logger enabled.
if [ "$QUIET_LOGS" = "1" ]; then
    CFGBACKUP="$(mktemp)"; cp -p parameter_base/log_config.toml "$CFGBACKUP"
    python3 - "$EXP/parameter_base/log_config.toml" <<'PY'
import re, sys
path = sys.argv[1]
text = open(path).read()
out = []
for block in re.split(r'(?=\[\[Config\]\])', text):
    if '[[Config]]' in block:
        m = re.search(r"name\s*=\s*'([^']+)'", block)
        keep = bool(m and m.group(1) == 'RingAicReq')
        block = re.sub(r"^(\s*log_enable\s*=\s*).*$",
                       lambda mm: mm.group(1) + ('true' if keep else 'false'),
                       block, flags=re.M)
    out.append(block)
open(path, 'w').write(''.join(out))
PY
fi

# The canonical bl00 configuration uses the L1.5/COC tag disabled (project default off/off).
CPBACKUP="$(mktemp)"; cp -p parameter_AI_top/coalesce_buffer.cfg "$CPBACKUP"
sed -i 's/^p_tag_enable = .*/p_tag_enable = false;/; s/^p_tag_always_hit = .*/p_tag_always_hit = false;/' \
    parameter_AI_top/coalesce_buffer.cfg

if [ -n "$THREADS" ]; then
    SOCBACKUP="$(mktemp)"; cp -p soc_mp.cfg "$SOCBACKUP"
    sed -i "s/^esl_top_thread_cnt .*/esl_top_thread_cnt      $THREADS/" soc_mp.cfg
fi

#-----------------------------------------------------------------------------------------------------------------------
# header
#-----------------------------------------------------------------------------------------------------------------------
echo "[bl00] case      : $CASE_DIR_REL"
echo "[bl00] cycles    : $CYCLES (0 = run until all tasks finish)"
echo "[bl00] threads   : $(grep -m1 '^esl_top_thread_cnt' soc_mp.cfg | awk '{print $2}')"
echo "[bl00] quiet logs: $QUIET_LOGS"
echo "[bl00] top.toml  : $TOPLINE"

#-----------------------------------------------------------------------------------------------------------------------
# archive the previous run's request CSV (if any) before wiping log/
#-----------------------------------------------------------------------------------------------------------------------
PREV="log/RingLog/AicReqStimulus.csv"
if [ -s "$PREV" ]; then
    PREVOUT="mb_run_logs/AicReqStimulus_prev_${TS}.csv"
    {
        for i in $(seq 20 -1 1); do [ -f "$PREV.$i" ] && cat "$PREV.$i"; done
        cat "$PREV"
    } > "$PREVOUT"
    echo "[bl00] archived previous log CSV -> $PREVOUT"
fi

#-----------------------------------------------------------------------------------------------------------------------
# clean log dirs and point top.toml at bl00
#-----------------------------------------------------------------------------------------------------------------------
rm -rf log log_ca log_top_die
mkdir -p log log/ub_log log_ca log_top_die
printf '%s\n' "$TOPLINE" > case/top.toml

#-----------------------------------------------------------------------------------------------------------------------
# run
#-----------------------------------------------------------------------------------------------------------------------
echo "[bl00] start: $(date '+%F %T')"
START=$(date +%s)
if [ "$TIMEOUT_SEC" -gt 0 ]; then
    LD_LIBRARY_PATH="$EXP/../lib" timeout "$TIMEOUT_SEC" ./sim "$CYCLES" 2>&1 | tee "$RUNLOG"
    RC=${PIPESTATUS[0]}
else
    LD_LIBRARY_PATH="$EXP/../lib" ./sim "$CYCLES" 2>&1 | tee "$RUNLOG"
    RC=${PIPESTATUS[0]}
fi
END=$(date +%s)
DUR=$((END - START))

OKMSG=0
grep -q "whole system exit at cycles" "$RUNLOG" && OKMSG=1

#-----------------------------------------------------------------------------------------------------------------------
# collect AicReqStimulus.csv (rotated parts are ordered .N(oldest) ... .1 -> main)
#-----------------------------------------------------------------------------------------------------------------------
MAIN="log/RingLog/AicReqStimulus.csv"
if [ ! -f "$MAIN" ]; then
    echo "[bl00] ERROR: $MAIN not found (RingAicReq logger disabled or wrong log_config?)" >&2
    echo "[bl00] sim rc=$RC after ${DUR}s, exit-message=$([ "$OKMSG" -eq 1 ] && echo yes || echo no)" >&2
    exit 1
fi

TMP="${OUT}.tmp.$$"
: > "$TMP"
first=1
for i in $(seq 20 -1 1); do
    p="$MAIN.$i"
    if [ -f "$p" ]; then
        if [ "$first" -eq 1 ]; then cat "$p" >> "$TMP"; first=0
        else grep -v '^#cycle(ring)' "$p" >> "$TMP"; fi
    fi
done
if [ "$first" -eq 1 ]; then cp "$MAIN" "$TMP"
else grep -v '^#cycle(ring)' "$MAIN" >> "$TMP"; fi

if ! python3 - "$TMP" <<'PY'
import sys, collections
p = sys.argv[1]
rows = bad = 0
lo = hi = None
types = collections.Counter()
ncols = collections.Counter()
with open(p, errors='replace') as fh:
    hdr = fh.readline().strip()
    for ln in fh:
        q = ln.rstrip('\n').split(',')
        if len(q) not in (5, 6) or not q[0].isdigit():
            bad += 1
            continue
        rows += 1
        c = int(q[0])
        lo = c if lo is None else min(lo, c)
        hi = c if hi is None else max(hi, c)
        types[q[2]] += 1
        ncols[len(q)] += 1
print(f"[bl00] CSV rows={rows} bad={bad} cycles={lo}..{hi} ncols={dict(ncols)} types={dict(types)}")
if not hdr.startswith('#cycle(ring),node(') or rows == 0:
    sys.exit(2)
PY
then
    rm -f "$TMP"
    echo "[bl00] ERROR: collected CSV failed validation" >&2
    exit 1
fi

if [ -f "$OUT" ]; then
    BAK="${OUT}.bak.${TS}"
    mv "$OUT" "$BAK"
    echo "[bl00] previous $OUT saved as $BAK"
fi
mv "$TMP" "$OUT"

#-----------------------------------------------------------------------------------------------------------------------
# summary
#-----------------------------------------------------------------------------------------------------------------------
echo "[bl00] finished in ${DUR}s, sim rc=$RC, exit-message=$([ "$OKMSG" -eq 1 ] && echo yes || echo no)"
echo "[bl00] CSV: $EXP/$OUT ($(stat -c%s "$OUT") bytes)"
echo "[bl00] run log: $RUNLOG"

if [ "$CYCLES" -eq 0 ] && { [ "$RC" -ne 0 ] || [ "$OKMSG" -ne 1 ]; }; then
    echo "[bl00] WARNING: the simulation did not finish cleanly; the CSV is partial." >&2
    exit 1
fi
if [ "$CYCLES" -gt 0 ]; then
    echo "[bl00] NOTE: cycle cap CYCLES=$CYCLES was used, so the CSV is partial by design."
fi
exit 0
