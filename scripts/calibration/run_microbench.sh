#!/bin/bash
#=======================================================================================================================
# run_microbench.sh - run any microbench case in export_dv200_12top_2bot and collect AicReqStimulus CSV + exit cycle
#
# Usage:
#   CASE=ll17 ./run_microbench.sh
#   CASE=d07 CYCLES=0 QUIET_LOGS=0 TIMEOUT_SEC=3600 OUT=/path/to/esl_d07.csv META_OUT=/path/to/meta.txt ./run_microbench.sh
#=======================================================================================================================
set -u

EXP="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ORIG_PWD="$(pwd)"

CASE="${CASE:-}"
if [ -z "$CASE" ]; then
    echo "ERROR: CASE is required (e.g. CASE=ll17)" >&2
    exit 2
fi
case "$CASE" in
    (*[!A-Za-z0-9_-]*) echo "ERROR: CASE must match [A-Za-z0-9_-]+ (got '$CASE')" >&2; exit 2;;
esac

CYCLES="${CYCLES:-0}"
THREADS="${THREADS:-}"
OUT="${OUT:-AicReqStimulus_${CASE}.csv}"
META_OUT="${META_OUT:-}"
QUIET_LOGS="${QUIET_LOGS:-0}"
TIMEOUT_SEC="${TIMEOUT_SEC:-3600}"

for v in CYCLES TIMEOUT_SEC; do
    eval "val=\$$v"
    case "$val" in (*[!0-9]*) echo "ERROR: $v must be a non-negative integer (got '$val')" >&2; exit 2;; esac
done
case "$THREADS" in ('') ;; (*[!0-9]*) echo "ERROR: THREADS must be an integer (got '$THREADS')" >&2; exit 2;; esac

# Resolve relative OUT / META_OUT against the caller's cwd before cd "$EXP"
case "$OUT" in
    /*) ;;
    *) OUT="$ORIG_PWD/$OUT" ;;
esac
if [ -n "$META_OUT" ]; then
    case "$META_OUT" in
        /*) ;;
        *) META_OUT="$ORIG_PWD/$META_OUT" ;;
    esac
fi

cd "$EXP" || exit 1

TS="$(date +%Y%m%d_%H%M%S)"
RUNLOG="$EXP/mb_run_logs/${CASE}_run_${TS}.out"

CASE_DIR_REL="$(ls -d case/mbtest_${CASE}_* 2>/dev/null | head -1)"
if [ -z "$CASE_DIR_REL" ]; then
    CASE_DIR_REL="$(ls -d microbench_all/mbtest_${CASE}_* 2>/dev/null | head -1)"
fi
if [ -z "$CASE_DIR_REL" ]; then
    CASE_DIR_REL="$(ls -d microbench_all/*_${CASE}_* 2>/dev/null | head -1)"
fi
if [ -z "$CASE_DIR_REL" ]; then
    CASE_DIR_REL="$(ls -d microbench_all/*${CASE}* 2>/dev/null | head -1)"
fi
if [ -z "$CASE_DIR_REL" ] || [ ! -d "$CASE_DIR_REL" ] || [ ! -f "$CASE_DIR_REL/sq_top.toml" ]; then
    echo "ERROR: case '$CASE' not found (missing sq_top.toml) under case/ or microbench_all/" >&2
    exit 1
fi

TOPLINE="chip0.die0 ./${CASE_DIR_REL}/ sq_top.toml"
mkdir -p "$EXP/mb_run_logs" "$(dirname "$OUT")"
[ -n "$META_OUT" ] && mkdir -p "$(dirname "$META_OUT")"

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

# Project default L1.5/COC tag off/off
CPBACKUP="$(mktemp)"; cp -p parameter_AI_top/coalesce_buffer.cfg "$CPBACKUP"
sed -i 's/^p_tag_enable = .*/p_tag_enable = false;/; s/^p_tag_always_hit = .*/p_tag_always_hit = false;/' \
    parameter_AI_top/coalesce_buffer.cfg

if [ -n "$THREADS" ]; then
    SOCBACKUP="$(mktemp)"; cp -p soc_mp.cfg "$SOCBACKUP"
    sed -i "s/^esl_top_thread_cnt .*/esl_top_thread_cnt      $THREADS/" soc_mp.cfg
fi

echo "[$CASE] case      : $CASE_DIR_REL"
echo "[$CASE] cycles    : $CYCLES (0 = run until all tasks finish)"
echo "[$CASE] threads   : $(grep -m1 '^esl_top_thread_cnt' soc_mp.cfg | awk '{print $2}')"
echo "[$CASE] quiet logs: $QUIET_LOGS"
echo "[$CASE] top.toml  : $TOPLINE"

PREV="log/RingLog/AicReqStimulus.csv"
if [ -s "$PREV" ]; then
    PREVOUT="mb_run_logs/AicReqStimulus_prev_${TS}.csv"
    {
        for i in $(seq 20 -1 1); do [ -f "$PREV.$i" ] && cat "$PREV.$i"; done
        cat "$PREV"
    } > "$PREVOUT"
    echo "[$CASE] archived previous log CSV -> $PREVOUT"
fi

rm -rf log log_ca log_top_die
mkdir -p log log/ub_log log_ca log_top_die
printf '%s\n' "$TOPLINE" > case/top.toml

echo "[$CASE] start: $(date '+%F %T')"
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
EXIT_CYCLE=""
if grep -q "whole system exit at cycles" "$RUNLOG"; then
    OKMSG=1
    EXIT_CYCLE="$(grep -Eo 'whole system exit at cycles[[:space:]]*:[[:space:]]*[0-9]+' "$RUNLOG" | tail -n 1 | grep -Eo '[0-9]+$' || true)"
fi

if [ -n "$META_OUT" ]; then
    {
        echo "case=$CASE"
        echo "exit_cycle=${EXIT_CYCLE:-0}"
        echo "rc=$RC"
        echo "okmsg=$OKMSG"
        echo "dur_sec=$DUR"
    } > "$META_OUT"
fi

MAIN="log/RingLog/AicReqStimulus.csv"
if [ ! -f "$MAIN" ]; then
    echo "[$CASE] ERROR: $MAIN not found (RingAicReq logger disabled or wrong log_config?)" >&2
    echo "[$CASE] sim rc=$RC after ${DUR}s, exit-message=$([ "$OKMSG" -eq 1 ] && echo yes || echo no)" >&2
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

if ! python3 - "$TMP" "$CASE" <<'PY'
import sys, collections
p, cname = sys.argv[1], sys.argv[2]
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
print(f"[{cname}] CSV rows={rows} bad={bad} cycles={lo}..{hi} ncols={dict(ncols)} types={dict(types)}")
if not hdr.startswith('#cycle(ring),node(') or rows == 0:
    sys.exit(2)
PY
then
    rm -f "$TMP"
    echo "[$CASE] ERROR: collected CSV failed validation" >&2
    exit 1
fi

if [ -f "$OUT" ]; then
    BAK="${OUT}.bak.${TS}"
    mv "$OUT" "$BAK"
    echo "[$CASE] previous $OUT saved as $BAK"
fi
mv "$TMP" "$OUT"

echo "[$CASE] finished in ${DUR}s, sim rc=$RC, exit-message=$([ "$OKMSG" -eq 1 ] && echo yes || echo no), exit_cycle=${EXIT_CYCLE:-0}"
echo "[$CASE] CSV saved ($(stat -c%s "$OUT") bytes)"

if [ "$CYCLES" -eq 0 ] && { [ "$RC" -ne 0 ] || [ "$OKMSG" -ne 1 ]; }; then
    echo "[$CASE] WARNING: the simulation did not finish cleanly; the CSV is partial." >&2
    exit 1
fi
if [ "$CYCLES" -gt 0 ]; then
    echo "[$CASE] NOTE: cycle cap CYCLES=$CYCLES was used, so the CSV is partial by design."
fi
exit 0
