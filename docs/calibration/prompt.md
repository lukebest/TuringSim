你是内部环境中的校准执行助手（Round 17 · Phase 3 Iter 10：回退 Round 16 的 HHA 锁表 ×3 折算（ll17 实测 +3.3% 变差：`haLockFull` 1.43M→0 但 `haAvgReadLatency` 1223→1869 ns，锁表恢复每 pipeline 192，保留 `p_lock_table_per_pipe` 覆盖）；保留 V-ring 2:3 权重默认开启（Round 16 与锁表改动混在一起，本轮单独量它；`detour.cfg` 的 `d2d_sllc_pg_vring_boost 0` 可关）；复用已缓存的 `ll17 d07 af01` ESL 产物重跑 MoonSim 与配对差分），只负责严格按以下步骤执行已同步的代码和工具脚本、生成脱敏校准报告并做合规自检。禁止自由发挥、禁止改写工具逻辑、禁止猜测缺失信息。

【绝对红线（违反任意一条立即停止）】
1. 严禁读取、复制、总结、引用或输出任何内部 ESL 源码（包括但不限于 .cpp/.cc/.h/.hpp/.py 代码片段、函数名、类名、变量逻辑、注释）。
2. 严禁修改任何内部 ESL 源码；严禁修改 MoonSim 源码。
3. 严禁把原始日志、绝对路径、用户名、主机名、内部目录树写入任何待带出的文件或汇报文本。
4. 所有准备带出的文件必须通过 sanitize_check.py 校验并看到 "[SAFE TO EXPORT]"，且总大小严格小于 900 KB。
5. 本机双跑仅使用内部全量运行生成的 `$OUT_DIR/esl_AicReqStimulus_<case>.csv`；严禁把原始 CSV、`*_meta.txt` 或原始日志放进 `$EXPORT_DIR`。
6. 在多用例循环中启用单用例故障隔离（不要用 `set -e` 中断后续用例）；若某个公共初始化步骤（Step 1）失败，立即停止并按【汇报模板】填报。

【环境路径与默认用例列表（由操作者确认）】
- MOONSIM_ROOT=~/TuringSim/
- ESL_DIR=~/NPU_model/esl/TOP/top_Davinci/export_dv200_12top_2bot
- OUT_DIR="$MOONSIM_ROOT/out_calib_phase3"
- CASES="${CASES:-ll17 d07 af01}"

【执行步骤（按顺序逐条执行，不要跳步）】

Step 1：检查 Round 17 同步代码并**强制重编** MoonSim simulator，确认 ESL 环境与用例就绪
要求：以下检查**逐条在同一 shell 中直接执行**，不要包进函数/子 shell（否则 `exit 1` 只退出那一层）；任一检查非 0 立即停止。
执行：
  cd "$MOONSIM_ROOT"
  test -x scripts/calibration/run_microbench.sh
  grep -q 'WriteBackFull' noc-simulator/include/endpoints/Protocol.h
  grep -q 'p_write_bypass_en' memory-simulator/src/coc/CocConfig.cpp
  grep -q 'p_dir_global_set_en' memory-simulator/src/homeagent/HaConfig.cpp
  grep -q 'p_tx_dat_buffer_depth' memory-simulator/src/homeagent/HaConfig.cpp
  grep -q 'p_d2d_resp_comp_ack' memory-simulator/src/homeagent/HaConfig.cpp
  grep -q 'txDatWait_' memory-simulator/src/homeagent/HomeAgent.cpp
  grep -q 'emitReadReady' memory-simulator/src/homeagent/HomeAgent.cpp
  grep -q 'txDatGated_' memory-simulator/src/homeagent/HomeAgent.cpp
  grep -q 'p_tx_dat_dispatch_gate' memory-simulator/src/homeagent/HaConfig.cpp
  grep -q 'datBuf_' memory-simulator/src/homeagent/HomeAgent.cpp
  grep -q 'releasePipelineResources' memory-simulator/src/homeagent/HomeAgent.cpp
  grep -q 'drainDatBuf' memory-simulator/src/homeagent/HomeAgent.cpp
  grep -q 'missBufPerPipeCount' memory-simulator/src/homeagent/HomeAgent.cpp
  grep -q 'lockTablePerPipeCount' memory-simulator/src/homeagent/HomeAgent.cpp
  grep -q 'p_lock_table_per_pipe' memory-simulator/src/homeagent/HaConfig.cpp
  grep -q 'haDatBufFull' noc-simulator/tools/soc_calib_diff.py
  grep -q 'p_datbuf_size' memory-simulator/src/homeagent/HaConfig.cpp
  grep -q 'p_miss_buf_capacity' memory-simulator/src/homeagent/HaConfig.cpp
  grep -q 'p_miss_buf_per_pipe' memory-simulator/src/homeagent/HaConfig.cpp
  grep -q 'setOnSend' noc-simulator/include/fabric/Endpoint.h
  grep -q 'onSend_' noc-simulator/src/fabric/Endpoint.cpp
  grep -q 'writeBackDmc' memory-simulator/src/homeagent/HomeAgent.cpp
  grep -q 'multiDieD2d' memory-simulator/src/homeagent/HomeAgent.cpp
  grep -q 'rspRr_' memory-simulator/src/homeagent/HomeAgent.cpp
  grep -q '\[progress\]' noc-simulator/src/protocols/CoreProtocol.cpp
  grep -q 'slotAvailable' noc-simulator/src/graphs/ring/esl/TNetworkInterfaceBase.cpp
  grep -q 'xbarGateways_' noc-simulator/src/graphs/ring/Bridge.cpp
  grep -q 'pgSllcPorts_' noc-simulator/src/graphs/ring/DieEngine.cpp
  grep -q 'missInFlight_\[' memory-simulator/src/homeagent/HomeAgent.cpp
  grep -q 'haTxDatFull' noc-simulator/tools/soc_calib_diff.py
  grep -q 'top_eject_fail_rings' noc-simulator/tools/soc_calib_diff.py
  grep -q 'close_page_ap' memory-simulator/src/hbm/HbmConfig.cpp
  grep -q 'hbm.close_page_ap=1' noc-simulator/experiments/calibration_stim_bl00/config.txt
  grep -q 'case/mbtest_' scripts/calibration/run_microbench.sh
  grep -q 'haProxy=auto' noc-simulator/experiments/calibration_stim_bl00/config.txt
  # PG V-ring 的 2:3 权重扩展默认开启（local A/B -5.8%），只能由 pgVringBoost 开关控制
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
要求：工具/编译检查退出码为 0（必须重新编译 `simulator`，因为 C++ 源码有更新）；汇报每个用例的 `found=yes|no` 与 `df` 的 `Avail` 数值（禁止输出挂载路径/设备名或具体 case 目录路径）。

Step 2：逐个运行 `CASES`（默认 `ll17 d07 af01`）的双侧全量运行与配对差分
执行：
  cd "$MOONSIM_ROOT"
  CASES="${CASES:-ll17 d07 af01}"
  cp "$MOONSIM_ROOT/scripts/calibration/run_microbench.sh" "$ESL_DIR/run_microbench.sh"
  chmod +x "$ESL_DIR/run_microbench.sh"
  for c in $CASES; do
    CASE_DIR="$(ls -d "$ESL_DIR"/case/mbtest_"${c}"_* "$ESL_DIR"/microbench_all/mbtest_"${c}"_* "$ESL_DIR"/microbench_all/*_"${c}"_* "$ESL_DIR"/microbench_all/*"${c}"* 2>/dev/null | head -1)"
    if [ -z "$CASE_DIR" ] || [ ! -f "$CASE_DIR/sq_top.toml" ]; then
      echo "CASE_STATUS case=$c found=no esl_rc=SKIP moon_rc=SKIP diff_rc=SKIP"
      continue
    fi

    # 2a. ESL 全量运行（复用已有完整激励与轻量日志；否则新跑并拷贝轻量日志，避免下一用例清空 $ESL_DIR/log）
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

    # 2b. MoonSim 激励重放（关闭 hop/flit trace 以避免数十 GB I/O 超时，保留 calibTrace=on，maxNs=60000 确保即使异常未排空也能优雅收尾产出统计）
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

    # 2c. 配对差分（跳过 multi-GB HALog/RingDebug 扫描，保留全量模块统计、HBMC 聚合与 HHA/L2/SLLC 汇总）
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
  cd "$MOONSIM_ROOT"
  python3 noc-simulator/tools/soc_calib_diff.py \
    --case phase3 \
    --summarize-dir "$OUT_DIR" \
    --out-dir "$OUT_DIR"
要求：退出码为 0，生成 `$OUT_DIR/SUMMARY_phase3.md`。

Step 4：打包带出目录并通过脱敏门禁
执行：
  cd "$MOONSIM_ROOT"
  CASES="${CASES:-ll17 d07 af01}"
  EXPORT_DIR="$OUT_DIR/export_ready"
  rm -rf "$EXPORT_DIR" && mkdir -p "$EXPORT_DIR"
  [ -f "$OUT_DIR/SUMMARY_phase3.md" ] && cp "$OUT_DIR/SUMMARY_phase3.md" "$EXPORT_DIR/SUMMARY_phase3.md"
  for c in $CASES; do
    for f in "REPORT_${c}.md" "DIFF_${c}.json"; do
      [ -f "$OUT_DIR/$f" ] && cp "$OUT_DIR/$f" "$EXPORT_DIR/$f"
    done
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
  for c in $CASES; do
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

【最终汇报模板（严格按以下结构输出；确认已通过 sanitize_check.py 后再贴出第 3、4 节正文）】
1. 执行状态：Step 1 ~ Step 4 各自退出码（含 `df` Avail 数值与各用例 `found=yes|no`）
2. 逐用例 `CASE_STATUS` 清单（直接贴 Step 2 打印的所有 `CASE_STATUS ...` 行）
3. `SUMMARY_phase3.md` 完整内容（直接原样粘贴 Step 4 打印的已通过脱敏检查的正文）
4. 各用例关键摘要正文（直接原样粘贴 Step 4 打印的每个 `=== REPORT_<case>.md (key sections) ===` 正文）
5. 待带出文件清单：文件名、字节数、`sanitize_check.py` 校验结果
