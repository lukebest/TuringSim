你是内部环境中的校准执行助手（Round 22 · Phase 3 Iter 15：L2 tag/dir 默认改回全局 512 set（`p_dir_global_set_en` 默认开启，修正全局 set 哈希 `s4..s7` 不再错误 XOR `p[16..23]`；可用 `ha.p_dir_global_set_en=0` 切回 3-slice 对照），共享锁表容量默认保持 128（`p_ha_lock_capacity`，设为 0 时回退到 `p_lock_table_capacity=192`；静态 cfg 文件保持不变）；`p_ha_shared_pools` 仍默认开启，`p_tx_dat_buffer_depth` 仍默认 0。用新默认重跑 `ll17 d07 af01` 三个用例（全部复用已缓存 ESL 产物）并生成完整配对报告；同一轮追加多用例配置扫描：三用例 `slice` 与 `proxy_off` 对照，`af01` 的 `merge24`、`merge32`、`merge40`、`merge48`、`merge32_lock96`、`merge32_lock192`，`d07` 的 `merge24`、`merge48`、`merge96`、`merge48_lock192`、`merge96_lock192`、`merge96_lock96`，共 18 个变体；Step 4 拆成 4A/4B/4C 三批**前台串行**执行并等待每批全部 `ABL_STATUS` 打印完成），只负责严格按以下步骤执行已同步的代码和工具脚本、生成脱敏校准报告并做合规自检。禁止自由发挥、禁止改写工具逻辑、禁止猜测缺失信息。

【绝对红线（违反任意一条立即停止）】
1. 严禁读取、复制、总结、引用或输出任何内部 ESL 源码（包括但不限于 .cpp/.cc/.h/.hpp/.py 代码片段、函数名、类名、变量逻辑、注释）。
2. 严禁修改任何内部 ESL 源码；严禁修改 MoonSim 源码。
3. 严禁把原始日志、绝对路径、用户名、主机名、内部目录树写入任何待带出的文件或汇报文本。
4. 所有准备带出的文件必须通过 sanitize_check.py 校验并看到 "[SAFE TO EXPORT]"，且总大小严格小于 900 KB。
5. 本机双跑仅使用内部全量运行生成的 `$OUT_DIR/esl_AicReqStimulus_<case>.csv`（已缓存，直接复用）；严禁把原始 CSV、`*_meta.txt` 或原始日志放进导出目录。
6. 多用例与多配置之间启用故障隔离（不要用 `set -e` 中断后续步骤）；若 Step 1 公共初始化失败，立即停止并按【汇报模板】填报。

【环境路径与默认列表（由操作者确认）】
- MOONSIM_ROOT=~/TuringSim/
- ESL_DIR=~/NPU_model/esl/TOP/top_Davinci/export_dv200_12top_2bot
- OUT_DIR="$MOONSIM_ROOT/out_calib_phase3"
- CASES="${CASES:-ll17 d07 af01}"
- VARIANTS="slice proxy_off merge24 merge32 merge40 merge48 merge32_lock96 merge32_lock192 merge48_lock192 merge96_lock192 merge96_lock96 merge96"

【执行步骤（按顺序逐条执行，不要跳步）】

Step 1：检查 Round 22 同步代码并**强制重编** MoonSim simulator，确认 ESL 环境与缓存就绪
要求：以下检查**逐条在同一 shell 中直接执行**，不要包进函数/子 shell（否则 `exit 1` 只退出那一层）；任一检查非 0 立即停止。
执行：
  MOONSIM_ROOT="${MOONSIM_ROOT:-$HOME/TuringSim}"
  ESL_DIR="${ESL_DIR:-$HOME/NPU_model/esl/TOP/top_Davinci/export_dv200_12top_2bot}"
  OUT_DIR="${OUT_DIR:-$MOONSIM_ROOT/out_calib_phase3}"
  cd "$MOONSIM_ROOT"
  test -x scripts/calibration/run_microbench.sh
  grep -q 'WriteBackFull' noc-simulator/include/endpoints/Protocol.h
  grep -q 'p_write_bypass_en' memory-simulator/src/coc/CocConfig.cpp
  grep -q 'p_dir_global_set_en' memory-simulator/src/homeagent/HaConfig.cpp
  grep -q 'bool dirGlobalSets = true' memory-simulator/include/memsim/homeagent/HaConfig.h
  grep -q 'if (b < 4)' memory-simulator/src/homeagent/ha/TagDir.cpp
  grep -q 'p_ha_lock_capacity' memory-simulator/src/homeagent/HaConfig.cpp
  grep -q 'int lockCapacity = 128' memory-simulator/include/memsim/homeagent/HaConfig.h
  grep -q 'lockCapacity > 0 ? lockCapacity : lockTable' memory-simulator/include/memsim/homeagent/HaConfig.h
  grep -q 'p_tx_dat_buffer_depth' memory-simulator/src/homeagent/HaConfig.cpp
  grep -q 'txDatBufDepth = 0' memory-simulator/include/memsim/homeagent/HaConfig.h
  grep -q 'p_d2d_resp_comp_ack' memory-simulator/src/homeagent/HaConfig.cpp
  grep -q 'txDatWait_' memory-simulator/src/homeagent/HomeAgent.cpp
  grep -q 'emitReadReady' memory-simulator/src/homeagent/HomeAgent.cpp
  grep -q 'datBuf_' memory-simulator/src/homeagent/HomeAgent.cpp
  grep -q 'releasePipelineResources' memory-simulator/src/homeagent/HomeAgent.cpp
  grep -q 'drainDatBuf' memory-simulator/src/homeagent/HomeAgent.cpp
  grep -q 'protocolQueuePerPipeCount' memory-simulator/include/memsim/homeagent/HaConfig.h
  grep -q 'protocolQueuePoolCount' memory-simulator/include/memsim/homeagent/HaConfig.h
  grep -q 'protocolQueuePoolCount' memory-simulator/src/homeagent/HomeAgent.cpp
  grep -q 'p_ha_shared_pools' memory-simulator/src/homeagent/HaConfig.cpp
  grep -q 'sharedPools' memory-simulator/include/memsim/homeagent/HaConfig.h
  grep -q 'missBufPoolCount' memory-simulator/src/homeagent/HomeAgent.cpp
  grep -q 'lockPoolsShared' memory-simulator/src/homeagent/HomeAgent.cpp
  grep -q 'mergeIdx' memory-simulator/src/homeagent/HomeAgent.cpp
  grep -q 'p_lock_table_per_pipe' memory-simulator/src/homeagent/HaConfig.cpp
  grep -q 'p_miss_buf_per_pipe' memory-simulator/src/homeagent/HaConfig.cpp
  grep -q 'p_datbuf_size' memory-simulator/src/homeagent/HaConfig.cpp
  grep -q 'p_miss_buf_capacity' memory-simulator/src/homeagent/HaConfig.cpp
  grep -q 'haDatBufFull' noc-simulator/tools/soc_calib_diff.py
  grep -q 'haTxDatFull' noc-simulator/tools/soc_calib_diff.py
  grep -q 'haHbmEfficiency' noc-simulator/tools/soc_calib_diff.py
  grep -q 'haHbmDataCycles' noc-simulator/tools/soc_calib_diff.py
  grep -q 'haHbmTdmWakeups' noc-simulator/tools/soc_calib_diff.py
  grep -q 'haPqPeak' noc-simulator/tools/soc_calib_diff.py
  grep -q 'top_eject_fail_rings' noc-simulator/tools/soc_calib_diff.py
  grep -q 'setOnSend' noc-simulator/include/fabric/Endpoint.h
  grep -q 'onSend_' noc-simulator/src/fabric/Endpoint.cpp
  grep -q 'writeBackDmc' memory-simulator/src/homeagent/HomeAgent.cpp
  grep -q 'multiDieD2d' memory-simulator/src/homeagent/HomeAgent.cpp
  grep -q 'rspRr_' memory-simulator/src/homeagent/HomeAgent.cpp
  grep -q 'close_page_ap' memory-simulator/src/hbm/HbmConfig.cpp
  grep -q 'hbm.close_page_ap=1' noc-simulator/experiments/calibration_stim_bl00/config.txt
  grep -q 'haProxy=auto' noc-simulator/experiments/calibration_stim_bl00/config.txt
  grep -q 'pgVringBoost' noc-simulator/src/graphs/ring/DieEngine.cpp
  grep -q 'pgVringBoost = true' noc-simulator/include/graphs/ring/MultiDieTopology.h
  grep -q 'd2d_sllc_pg_vring_boost' noc-simulator/src/graphs/ring/MultiDieTopology.cpp
  cmake -S noc-simulator -B noc-simulator/build -DCMAKE_BUILD_TYPE=Release
  cmake --build noc-simulator/build -j --target simulator
  test -x noc-simulator/build/simulator
  test -x "$ESL_DIR/sim"
  CASES="${CASES:-ll17 d07 af01}"
  for c in $CASES; do
    d="$(ls -d "$ESL_DIR"/case/mbtest_"${c}"_* "$ESL_DIR"/microbench_all/mbtest_"${c}"_* "$ESL_DIR"/microbench_all/*_"${c}"_* "$ESL_DIR"/microbench_all/*"${c}"* 2>/dev/null | head -1)"
    if [ -n "$d" ] && [ -f "$d/sq_top.toml" ]; then
      echo "case=$c found=yes"
    else
      echo "case=$c found=no"
    fi
  done
  mkdir -p "$OUT_DIR"
  df -h "$ESL_DIR" "$OUT_DIR"
要求：工具/编译检查退出码为 0（必须重新编译 `simulator`，因为 C++ 源码已更新）；汇报每个用例的 `found=yes|no` 与 `df` 的 `Avail` 数值（禁止输出挂载路径/设备名或具体 case 目录路径）。

Step 2：逐个运行 `CASES`（默认 `ll17 d07 af01`）的双侧全量运行与配对差分（新默认）
执行：
  MOONSIM_ROOT="${MOONSIM_ROOT:-$HOME/TuringSim}"
  cd "$MOONSIM_ROOT"
  OUT_DIR="${OUT_DIR:-$MOONSIM_ROOT/out_calib_phase3}"
  CASES="${CASES:-ll17 d07 af01}"
  cp "$MOONSIM_ROOT/scripts/calibration/run_microbench.sh" "$ESL_DIR/run_microbench.sh"
  chmod +x "$ESL_DIR/run_microbench.sh"
  for c in $CASES; do
    CASE_DIR="$(ls -d "$ESL_DIR"/case/mbtest_"${c}"_* "$ESL_DIR"/microbench_all/mbtest_"${c}"_* "$ESL_DIR"/microbench_all/*_"${c}"_* "$ESL_DIR"/microbench_all/*"${c}"* 2>/dev/null | head -1)"
    if [ -z "$CASE_DIR" ] || [ ! -f "$CASE_DIR/sq_top.toml" ]; then
      echo "CASE_STATUS case=$c found=no esl_rc=SKIP moon_rc=SKIP diff_rc=SKIP"
      continue
    fi

    REUSE=0
    ESL_CSV="$OUT_DIR/esl_AicReqStimulus_${c}.csv"
    ESL_LOGS="$OUT_DIR/esl_${c}_logs"
    ESL_META="$OUT_DIR/esl_${c}_meta.txt"
    if [ -s "$ESL_CSV" ] && [ "$(wc -l < "$ESL_CSV")" -gt 10 ] && \
       [ -d "$ESL_LOGS" ] && [ -n "$(find "$ESL_LOGS" -type f -size +0 2>/dev/null | head -1)" ]; then
      REUSE=1
      ESL_RC=0
    else
      CASE="$c" CYCLES=0 QUIET_LOGS=0 TIMEOUT_SEC=3600 \
        OUT="$ESL_CSV" META_OUT="$ESL_META" "$ESL_DIR/run_microbench.sh"
      ESL_RC=$?
      rm -rf "$ESL_LOGS" && mkdir -p "$ESL_LOGS"
      for sub in CoalesceLog 3DioLog L2Log HBMCLog SllcLog RingLog/perf; do
        [ -d "$ESL_DIR/log/$sub" ] || continue
        dest="$ESL_LOGS/${sub//\//_}"
        mkdir -p "$dest"
        find "$ESL_DIR/log/$sub" -maxdepth 2 -type f -size +0 ! -name 'AicReqStimulus.csv*' -exec cp -f {} "$dest/" \;
      done
    fi

    if [ "$ESL_RC" -ne 0 ] || [ ! -s "$ESL_CSV" ]; then
      echo "CASE_STATUS case=$c reuse=$REUSE esl_rc=$ESL_RC moon_rc=SKIP diff_rc=SKIP"
      continue
    fi

    rm -rf "$OUT_DIR/moon_${c}" && mkdir -p "$OUT_DIR/moon_${c}"
    sed "s|^CoreProtocol stim=[^ ]*|CoreProtocol stim=$ESL_CSV|; s|calibTrace=on|trace=off stimIncludeSys=on calibTrace=on|; s|maxNs=[0-9]*|maxNs=60000|" \
      noc-simulator/experiments/calibration_stim_bl00/config.txt > "$OUT_DIR/config_${c}.txt"
    STIM_SYS="on"
    ( cd noc-simulator/experiments/calibration_stim_bl00 && \
      timeout 3600 "$MOONSIM_ROOT/noc-simulator/build/simulator" \
        --config "$OUT_DIR/config_${c}.txt" \
        --data "$MOONSIM_ROOT/noc-simulator/experiments/calibration_stim_bl00" \
        --results-dir "$OUT_DIR/moon_${c}" )
    MOON_RC=$?
    if [ "$MOON_RC" -ne 0 ] && [ "$MOON_RC" -ne 124 ]; then
      STIM_SYS="off"
      rm -rf "$OUT_DIR/moon_${c}" && mkdir -p "$OUT_DIR/moon_${c}"
      sed "s|stimIncludeSys=on|stimIncludeSys=off|" "$OUT_DIR/config_${c}.txt" > "$OUT_DIR/config_${c}_fallback.txt"
      ( cd noc-simulator/experiments/calibration_stim_bl00 && \
        timeout 3600 "$MOONSIM_ROOT/noc-simulator/build/simulator" \
          --config "$OUT_DIR/config_${c}_fallback.txt" \
          --data "$MOONSIM_ROOT/noc-simulator/experiments/calibration_stim_bl00" \
          --results-dir "$OUT_DIR/moon_${c}" )
      MOON_RC=$?
    fi

    if [ "$MOON_RC" -ne 0 ]; then
      echo "CASE_STATUS case=$c reuse=$REUSE stim_sys=$STIM_SYS esl_rc=$ESL_RC moon_rc=$MOON_RC diff_rc=SKIP"
      continue
    fi

    EXIT_CYC=0
    if [ -s "$ESL_META" ]; then
      EXIT_CYC="$(grep -m1 '^exit_cycle=' "$ESL_META" | cut -d= -f2)"
      EXIT_CYC="${EXIT_CYC:-0}"
    fi
    python3 noc-simulator/tools/soc_calib_diff.py \
      --case "$c" \
      --skip-ring-debug \
      --skip-ha-debug \
      --esl-exit-cycle "$EXIT_CYC" \
      --stim-csv "$ESL_CSV" \
      --moon "$OUT_DIR/moon_${c}" \
      --esl-logs "$ESL_LOGS" \
      --out-dir "$OUT_DIR"
    DIFF_RC=$?
    echo "CASE_STATUS case=$c reuse=$REUSE stim_sys=$STIM_SYS exit_cycle=$EXIT_CYC esl_rc=$ESL_RC moon_rc=$MOON_RC diff_rc=$DIFF_RC"
  done
要求：每个用例独立完成 `esl -> moon -> diff`，单个用例失败不中断后续用例；记录全部 `CASE_STATUS` 行（禁止输出 CSV 原始行）。

Step 3：生成 Phase 3 跨用例脱敏总览表
执行：
  MOONSIM_ROOT="${MOONSIM_ROOT:-$HOME/TuringSim}"
  cd "$MOONSIM_ROOT"
  OUT_DIR="${OUT_DIR:-$MOONSIM_ROOT/out_calib_phase3}"
  python3 noc-simulator/tools/soc_calib_diff.py \
    --case phase3 \
    --summarize-dir "$OUT_DIR" \
    --out-dir "$OUT_DIR"
要求：退出码为 0，生成 `$OUT_DIR/SUMMARY_phase3.md`。

Step 4A：配置扫描第一批（6 个变体：三用例 `slice` 对照 + 三用例 `proxy_off` 对照）
要求：本步必须**前台串行**执行，等待循环打印完 6 行 `ABL_STATUS` 后再进入 Step 4B；严禁后台化、严禁提前结束本轮、单个变体失败不中断后续变体。
执行：
  MOONSIM_ROOT="${MOONSIM_ROOT:-$HOME/TuringSim}"
  cd "$MOONSIM_ROOT"
  OUT_DIR="${OUT_DIR:-$MOONSIM_ROOT/out_calib_phase3}"
  for spec in \
    "ll17:slice:ha.p_dir_global_set_en=0" \
    "d07:slice:ha.p_dir_global_set_en=0" \
    "af01:slice:ha.p_dir_global_set_en=0" \
    "ll17:proxy_off:ha.p_proxy_l2_cache_en=0" \
    "af01:proxy_off:ha.p_proxy_l2_cache_en=0" \
    "d07:proxy_off:ha.p_proxy_l2_cache_en=0"; do
    c="${spec%%:*}"
    rest="${spec#*:}"
    name="${rest%%:*}"
    ov="${rest#*:}"
    BASE_CFG="$OUT_DIR/config_${c}.txt"
    ESL_CSV="$OUT_DIR/esl_AicReqStimulus_${c}.csv"
    ESL_LOGS="$OUT_DIR/esl_${c}_logs"
    ESL_META="$OUT_DIR/esl_${c}_meta.txt"
    if [ ! -s "$BASE_CFG" ] || [ ! -s "$ESL_CSV" ] || [ ! -d "$ESL_LOGS" ]; then
      echo "ABL_STATUS case=$c variant=$name moon_rc=SKIP diff_rc=SKIP"
      continue
    fi
    EXIT_CYC=0
    if [ -s "$ESL_META" ]; then
      EXIT_CYC="$(grep -m1 '^exit_cycle=' "$ESL_META" | cut -d= -f2)"
      EXIT_CYC="${EXIT_CYC:-0}"
    fi
    sed "s|maxNs=60000|$ov maxNs=60000|" "$BASE_CFG" > "$OUT_DIR/ablate_config_${c}_${name}.txt"
    VD="$OUT_DIR/ablate_${c}_${name}"
    rm -rf "$VD" && mkdir -p "$VD/moon"
    ( cd noc-simulator/experiments/calibration_stim_bl00 && \
      timeout 3600 "$MOONSIM_ROOT/noc-simulator/build/simulator" \
        --config "$OUT_DIR/ablate_config_${c}_${name}.txt" \
        --data "$MOONSIM_ROOT/noc-simulator/experiments/calibration_stim_bl00" \
        --results-dir "$VD/moon" )
    MOON_RC=$?
    if [ "$MOON_RC" -ne 0 ]; then
      echo "ABL_STATUS case=$c variant=$name moon_rc=$MOON_RC diff_rc=SKIP"
      continue
    fi
    python3 noc-simulator/tools/soc_calib_diff.py \
      --case "$c" \
      --skip-ring-debug \
      --skip-ha-debug \
      --esl-exit-cycle "$EXIT_CYC" \
      --stim-csv "$ESL_CSV" \
      --moon "$VD/moon" \
      --esl-logs "$ESL_LOGS" \
      --out-dir "$VD"
    DIFF_RC=$?
    echo "ABL_STATUS case=$c variant=$name moon_rc=$MOON_RC diff_rc=$DIFF_RC"
  done

Step 4B：配置扫描第二批（6 个变体：af01 merge 容量与 lock 组合扫描）
要求：本步必须**前台串行**执行，等待循环打印完 6 行 `ABL_STATUS` 后再进入 Step 4C；严禁后台化、严禁提前结束本轮、单个变体失败不中断后续变体。
执行：
  MOONSIM_ROOT="${MOONSIM_ROOT:-$HOME/TuringSim}"
  cd "$MOONSIM_ROOT"
  OUT_DIR="${OUT_DIR:-$MOONSIM_ROOT/out_calib_phase3}"
  for spec in \
    "af01:merge24:ha.p_merge_buffer_capacity=24" \
    "af01:merge32:ha.p_merge_buffer_capacity=32" \
    "af01:merge40:ha.p_merge_buffer_capacity=40" \
    "af01:merge48:ha.p_merge_buffer_capacity=48" \
    "af01:merge32_lock96:ha.p_merge_buffer_capacity=32 ha.p_ha_lock_capacity=96" \
    "af01:merge32_lock192:ha.p_merge_buffer_capacity=32 ha.p_ha_lock_capacity=192"; do
    c="${spec%%:*}"
    rest="${spec#*:}"
    name="${rest%%:*}"
    ov="${rest#*:}"
    BASE_CFG="$OUT_DIR/config_${c}.txt"
    ESL_CSV="$OUT_DIR/esl_AicReqStimulus_${c}.csv"
    ESL_LOGS="$OUT_DIR/esl_${c}_logs"
    ESL_META="$OUT_DIR/esl_${c}_meta.txt"
    if [ ! -s "$BASE_CFG" ] || [ ! -s "$ESL_CSV" ] || [ ! -d "$ESL_LOGS" ]; then
      echo "ABL_STATUS case=$c variant=$name moon_rc=SKIP diff_rc=SKIP"
      continue
    fi
    EXIT_CYC=0
    if [ -s "$ESL_META" ]; then
      EXIT_CYC="$(grep -m1 '^exit_cycle=' "$ESL_META" | cut -d= -f2)"
      EXIT_CYC="${EXIT_CYC:-0}"
    fi
    sed "s|maxNs=60000|$ov maxNs=60000|" "$BASE_CFG" > "$OUT_DIR/ablate_config_${c}_${name}.txt"
    VD="$OUT_DIR/ablate_${c}_${name}"
    rm -rf "$VD" && mkdir -p "$VD/moon"
    ( cd noc-simulator/experiments/calibration_stim_bl00 && \
      timeout 3600 "$MOONSIM_ROOT/noc-simulator/build/simulator" \
        --config "$OUT_DIR/ablate_config_${c}_${name}.txt" \
        --data "$MOONSIM_ROOT/noc-simulator/experiments/calibration_stim_bl00" \
        --results-dir "$VD/moon" )
    MOON_RC=$?
    if [ "$MOON_RC" -ne 0 ]; then
      echo "ABL_STATUS case=$c variant=$name moon_rc=$MOON_RC diff_rc=SKIP"
      continue
    fi
    python3 noc-simulator/tools/soc_calib_diff.py \
      --case "$c" \
      --skip-ring-debug \
      --skip-ha-debug \
      --esl-exit-cycle "$EXIT_CYC" \
      --stim-csv "$ESL_CSV" \
      --moon "$VD/moon" \
      --esl-logs "$ESL_LOGS" \
      --out-dir "$VD"
    DIFF_RC=$?
    echo "ABL_STATUS case=$c variant=$name moon_rc=$MOON_RC diff_rc=$DIFF_RC"
  done

Step 4C：配置扫描第三批（6 个变体：d07 merge 容量与 lock 组合扫描）
要求：本步必须**前台串行**执行，等待循环打印完 6 行 `ABL_STATUS` 后再进入 Step 5；严禁后台化、严禁提前结束本轮、单个变体失败不中断后续变体。
执行：
  MOONSIM_ROOT="${MOONSIM_ROOT:-$HOME/TuringSim}"
  cd "$MOONSIM_ROOT"
  OUT_DIR="${OUT_DIR:-$MOONSIM_ROOT/out_calib_phase3}"
  for spec in \
    "d07:merge24:ha.p_merge_buffer_capacity=24" \
    "d07:merge48:ha.p_merge_buffer_capacity=48" \
    "d07:merge96:ha.p_merge_buffer_capacity=96" \
    "d07:merge48_lock192:ha.p_merge_buffer_capacity=48 ha.p_ha_lock_capacity=192" \
    "d07:merge96_lock192:ha.p_merge_buffer_capacity=96 ha.p_ha_lock_capacity=192" \
    "d07:merge96_lock96:ha.p_merge_buffer_capacity=96 ha.p_ha_lock_capacity=96"; do
    c="${spec%%:*}"
    rest="${spec#*:}"
    name="${rest%%:*}"
    ov="${rest#*:}"
    BASE_CFG="$OUT_DIR/config_${c}.txt"
    ESL_CSV="$OUT_DIR/esl_AicReqStimulus_${c}.csv"
    ESL_LOGS="$OUT_DIR/esl_${c}_logs"
    ESL_META="$OUT_DIR/esl_${c}_meta.txt"
    if [ ! -s "$BASE_CFG" ] || [ ! -s "$ESL_CSV" ] || [ ! -d "$ESL_LOGS" ]; then
      echo "ABL_STATUS case=$c variant=$name moon_rc=SKIP diff_rc=SKIP"
      continue
    fi
    EXIT_CYC=0
    if [ -s "$ESL_META" ]; then
      EXIT_CYC="$(grep -m1 '^exit_cycle=' "$ESL_META" | cut -d= -f2)"
      EXIT_CYC="${EXIT_CYC:-0}"
    fi
    sed "s|maxNs=60000|$ov maxNs=60000|" "$BASE_CFG" > "$OUT_DIR/ablate_config_${c}_${name}.txt"
    VD="$OUT_DIR/ablate_${c}_${name}"
    rm -rf "$VD" && mkdir -p "$VD/moon"
    ( cd noc-simulator/experiments/calibration_stim_bl00 && \
      timeout 3600 "$MOONSIM_ROOT/noc-simulator/build/simulator" \
        --config "$OUT_DIR/ablate_config_${c}_${name}.txt" \
        --data "$MOONSIM_ROOT/noc-simulator/experiments/calibration_stim_bl00" \
        --results-dir "$VD/moon" )
    MOON_RC=$?
    if [ "$MOON_RC" -ne 0 ]; then
      echo "ABL_STATUS case=$c variant=$name moon_rc=$MOON_RC diff_rc=SKIP"
      continue
    fi
    python3 noc-simulator/tools/soc_calib_diff.py \
      --case "$c" \
      --skip-ring-debug \
      --skip-ha-debug \
      --esl-exit-cycle "$EXIT_CYC" \
      --stim-csv "$ESL_CSV" \
      --moon "$VD/moon" \
      --esl-logs "$ESL_LOGS" \
      --out-dir "$VD"
    DIFF_RC=$?
    echo "ABL_STATUS case=$c variant=$name moon_rc=$MOON_RC diff_rc=$DIFF_RC"
  done
要求：每个变体独立完成 `moon -> diff`，单个变体失败不中断后续变体；记录全部 18 行 `ABL_STATUS`（禁止输出 CSV 原始行或任何绝对路径）。

Step 5：生成多用例配置扫描脱敏对比表 `$OUT_DIR/ABLATION_r22.md`
执行：
  cd "$MOONSIM_ROOT"
  OUT_DIR="${OUT_DIR:-$MOONSIM_ROOT/out_calib_phase3}" python3 - <<'PY'
import os, re
from pathlib import Path
out = Path(os.environ["OUT_DIR"])
def parse(path):
    if not path.is_file():
        return None
    txt = path.read_text(errors="replace")
    d = {"counters": {}, "stages": {}, "moon_ns": "", "esl_ns": ""}
    m = re.search(r"Total simulated ns: Moon ([0-9.]+) ns vs ESL ([0-9.]+) ns", txt)
    if m:
        d["moon_ns"], d["esl_ns"] = m.group(1), m.group(2)
    m = re.search(r"## Summary Counters\n\n(.*?)(?:\n\n|\Z)", txt, re.S)
    if m:
        for line in m.group(1).splitlines():
            cells = [c.strip() for c in line.strip().strip("|").split("|")]
            if len(cells) == 2 and cells[0] not in ("Metric", "---"):
                d["counters"][cells[0]] = cells[1]
    m = re.search(r"## Seven-Stage Latency Breakdown.*?\n\n(.*?)(?:\n\n|\Z)", txt, re.S)
    if m:
        for line in m.group(1).splitlines():
            cells = [c.strip() for c in line.strip().strip("|").split("|")]
            if len(cells) == 8 and cells[0] not in ("Stage", "---"):
                d["stages"][cells[0]] = {"count": cells[1], "min": cells[2], "p50": cells[3],
                                         "mean": cells[4], "p95": cells[5], "p99": cells[6], "max": cells[7]}
    return d
groups = {
    "ll17": ["baseline", "slice", "proxy_off"],
    "af01": ["baseline", "slice", "proxy_off", "merge24", "merge32", "merge40", "merge48", "merge32_lock96", "merge32_lock192"],
    "d07": ["baseline", "slice", "proxy_off", "merge24", "merge48", "merge96", "merge48_lock192", "merge96_lock192", "merge96_lock96"],
}
def c(row, k):
    return row["counters"].get(k, "n/a") if row else "n/a"
def s(row, name, f):
    return row["stages"].get(name, {}).get(f, "n/a") if row else "n/a"
lines = []
lines.append("# Round 22 Phase 3 Config Sweep (baseline = Round 22 global 512-set TagDir hash-fix + shared lock cap 128 defaults)")
lines.append("")
lines.append("Variant overrides: `slice`=ha.p_dir_global_set_en=0, `proxy_off`=ha.p_proxy_l2_cache_en=0, `merge24`=ha.p_merge_buffer_capacity=24, `merge32`=ha.p_merge_buffer_capacity=32, `merge40`=ha.p_merge_buffer_capacity=40, `merge48`=ha.p_merge_buffer_capacity=48, `merge96`=ha.p_merge_buffer_capacity=96, `merge32_lock96`=ha.p_merge_buffer_capacity=32 ha.p_ha_lock_capacity=96, `merge32_lock192`=ha.p_merge_buffer_capacity=32 ha.p_ha_lock_capacity=192, `merge48_lock192`=ha.p_merge_buffer_capacity=48 ha.p_ha_lock_capacity=192, `merge96_lock192`=ha.p_merge_buffer_capacity=96 ha.p_ha_lock_capacity=192, `merge96_lock96`=ha.p_merge_buffer_capacity=96 ha.p_ha_lock_capacity=96")
lines.append("")
for case, variants in groups.items():
    rows = {}
    for v in variants:
        p = (out / f"REPORT_{case}.md") if v == "baseline" else (out / f"ablate_{case}_{v}" / f"REPORT_{case}.md")
        rows[v] = parse(p)
    lines.append(f"## Case {case}")
    lines.append("")
    lines.append("### Timing & Latency (ns)")
    lines.append("")
    lines.append("| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95 | haAvgReadLat | haAvgWriteLat | haHbmAvgReadLat | haHbmAvgWriteLat | haHbmEff | haHbmDataCyc | haHbmActiveCyc |")
    lines.append("| --- | ---: | ---: | --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |")
    for v in variants:
        r = rows[v]
        e2e = "/".join(s(r, "e2e_ns", x) for x in ("p50", "mean", "p95", "max"))
        s5 = "/".join(s(r, "s5_ha_mem_ns", x) for x in ("p50", "mean", "p95", "max"))
        s6a = "/".join(s(r, "s6a_bot_ret_ns", x) for x in ("mean", "p95"))
        lines.append(f"| {v} | {r['moon_ns'] if r else 'n/a'} | {r['esl_ns'] if r else 'n/a'} | {e2e} | {s5} | {s6a} | "
                     f"{c(r,'haAvgReadLatencyNs')} | {c(r,'haAvgWriteLatencyNs')} | {c(r,'haHbmAvgReadLatencyNs')} | "
                     f"{c(r,'haHbmAvgWriteLatencyNs')} | {c(r,'haHbmEfficiency')} | {c(r,'haHbmDataCycles')} | {c(r,'haHbmActiveCycles')} |")
    lines.append("")
    lines.append("### HBM & HA Pool Counters")
    lines.append("")
    lines.append("| Variant | RowConflict | RowHit | RowMiss | Act | Pre | Ref | RdReq | WrReq | haEvictions | haDirtyWritebacks | RdQPeak | WrQPeak | AxiStall | TdmWakeups | TdmWakeStall | haRxFull | haPqFull | haLockFull | haMergeFull | haPqPeak | haLockPeak | haMergePeak |")
    lines.append("| --- |" + " ---: |" * 22)
    for v in variants:
        r = rows[v]
        keys = ["haHbmRowConflict", "haHbmRowHit", "haHbmRowMiss", "haHbmAct", "haHbmPre", "haHbmRef",
                "haHbmRdReqs", "haHbmWrReqs", "haEvictions", "haDirtyWritebacks", "haHbmRdQueuePeak",
                "haHbmWrQueuePeak", "haHbmAxiStallCycles", "haHbmTdmWakeups", "haHbmTdmWakeStallCycles",
                "haRxFull", "haPqFull", "haLockFull", "haMergeFull", "haPqPeak", "haLockPeak", "haMergePeak"]
        lines.append("| " + v + " | " + " | ".join(c(r, k) for k in keys) + " |")
    lines.append("")
    lines.append("### Ring / COC / Drain Counters")
    lines.append("")
    lines.append("| Variant | Drained/InFlight/Leaked | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | dio3dTxBlocked | sllcRSP | cocReadResidNs | cocReschedules | cocLockTableFull | cocSchdBufFull |")
    lines.append("| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |")
    for v in variants:
        r = rows[v]
        dr = f"{c(r,'drained')}/{c(r,'inFlightAtEnd')}/{c(r,'leakedFlits')}"
        keys = ["botEjectFailures", "botL1SwapEntries", "botL2SwapEntries", "sllcTxBlockedCycles",
                "dio3dTxBlockedCycles", "sllcFlitsIn_RSP", "cocAvgReadResidencyNs", "cocReschedules",
                "cocLockTableFull", "cocSchdBufFull"]
        lines.append(f"| {v} | {dr} | " + " | ".join(c(r, k) for k in keys) + " |")
    lines.append("")
(out / "ABLATION_r22.md").write_text("\n".join(lines))
print("\n".join(lines))
PY
要求：退出码为 0，生成 `$OUT_DIR/ABLATION_r22.md` 并打印其正文；缺失的变体行显示 `n/a`，不得报错中断；生成文本中禁止出现分号。

Step 6：打包带出目录并通过脱敏门禁
执行：
  MOONSIM_ROOT="${MOONSIM_ROOT:-$HOME/TuringSim}"
  cd "$MOONSIM_ROOT"
  OUT_DIR="${OUT_DIR:-$MOONSIM_ROOT/out_calib_phase3}"
  EXPORT_DIR="$OUT_DIR/export_ready_round22"
  rm -rf "$EXPORT_DIR" && mkdir -p "$EXPORT_DIR"
  [ -f "$OUT_DIR/SUMMARY_phase3.md" ] && cp "$OUT_DIR/SUMMARY_phase3.md" "$EXPORT_DIR/SUMMARY_phase3.md"
  for c in ll17 d07 af01; do
    for f in "REPORT_${c}.md" "DIFF_${c}.json"; do
      [ -f "$OUT_DIR/$f" ] && cp "$OUT_DIR/$f" "$EXPORT_DIR/$f"
    done
  done
  [ -f "$OUT_DIR/ABLATION_r22.md" ] && cp "$OUT_DIR/ABLATION_r22.md" "$EXPORT_DIR/ABLATION_r22.md"
  for pair in ll17:slice d07:slice af01:slice ll17:proxy_off af01:proxy_off d07:proxy_off af01:merge24 af01:merge32 af01:merge40 af01:merge48 af01:merge32_lock96 af01:merge32_lock192 d07:merge24 d07:merge48 d07:merge96 d07:merge48_lock192 d07:merge96_lock192 d07:merge96_lock96; do
    c="${pair%%:*}"
    n="${pair##*:}"
    f="$OUT_DIR/ablate_${c}_${n}/REPORT_${c}.md"
    [ -f "$f" ] && cp "$f" "$EXPORT_DIR/REPORT_${c}_${n}.md"
  done
  for f in "$EXPORT_DIR"/*; do
    [ -f "$f" ] || continue
    if ! python3 noc-simulator/tools/sanitize_check.py "$f" >/dev/null 2>&1; then
      echo "REMOVED_UNSAFE: $(basename "$f")"
      rm -f "$f"
    fi
  done
  python3 noc-simulator/tools/sanitize_check.py "$EXPORT_DIR"/*
  du -sb "$EXPORT_DIR"/*
  echo "=== SUMMARY_phase3.md ==="
  cat "$EXPORT_DIR/SUMMARY_phase3.md"
  echo "=== ABLATION_r22.md ==="
  cat "$EXPORT_DIR/ABLATION_r22.md"
  for c in ll17 d07 af01; do
    if [ -f "$EXPORT_DIR/REPORT_${c}.md" ]; then
      echo "=== REPORT_${c}.md (key sections) ==="
      awk '
        /^## Cross-Simulator Counters/ || /^## ESL Text Perf Tail Sums/ || /^## Summary Counters/ || /^## Seven-Stage Latency Breakdown/ || /^## Time-Bucketed Latency/ || /^## Top 10 Slowest/ || /^## Top 10 Bottom Rings/ { keep=1 }
        /^## ESL Log Schemas/ || /^## Detail Hotspots/ || /^## Address Routing Sample/ { keep=0 }
        keep { print }
      ' "$EXPORT_DIR/REPORT_${c}.md"
    fi
  done
要求：
- 严禁把任何 CSV 原始文件、`esl_*_meta.txt` 或原始日志放进 `$EXPORT_DIR`。
- 必须看到 `[SAFE TO EXPORT]` 且所有待带出文件总大小严格小于 900 KB。

【最终汇报模板（严格按以下结构输出；确认已通过 sanitize_check.py 后再贴出第 3~5 节正文）】
1. 执行状态：Step 1、Step 2、Step 3、Step 4A、Step 4B、Step 4C、Step 5、Step 6 各自退出码（含 `df` Avail 数值与各用例 `found=yes|no`）
2. 全部 `CASE_STATUS ...` 与 `ABL_STATUS ...` 行（直接贴 Step 2、Step 4A、Step 4B、Step 4C 打印的所有行）
3. `SUMMARY_phase3.md` 完整内容（直接原样粘贴 Step 6 打印的正文）
4. `ABLATION_r22.md` 完整内容（直接原样粘贴 Step 6 打印的正文）
5. 各用例关键摘要正文（直接原样粘贴 Step 6 打印的每个 `=== REPORT_<case>.md (key sections) ===` 正文）
6. 待带出文件清单：文件名、字节数、`sanitize_check.py` 校验结果
