三个用例 ESL 全量均成功，但 MoonSim 三次都在 3600s 上限超时（rc=124），按本轮规则不触发回退、diff 全部跳过。我先核对 MoonSim 侧是否确实有进展，再执行 Step 3。





MoonSim 侧只产出了未完成的 `calib_events.csv`（无最终汇总文件），确认是 3600s 上限内未跑完，按规则跳过 diff。现在执行 Step 3。





## 1. 执行状态

- **Step 1：退出码 0**。Round 8 代码标记检查（`WriteBackFull`、`p_write_bypass_en`、`p_dir_global_set_en`、`writeBackDmc`、`case/mbtest_`、`haProxy=auto`）全部 rc=0；CMake 配置 rc=0；`simulator` **实际重新编译 23 个目标**并链接成功；MoonSim simulator、ESL sim 可执行检查 rc=0。
  - 用例发现：`ll17 found=yes`、`d07 found=yes`、`af01 found=yes`
  - `df` Avail：ESL 侧 **850G**，OUT_DIR 侧 **850G**
- **Step 2：循环脚本退出码 0**（单用例故障隔离生效，未使用 `set -e`）。逐用例结果：
  - `ll17`：ESL 全量成功（exit_cycle=49000，1,725,641 行，耗时 1305s）；MoonSim `moon_rc=124`（3600s 上限超时），diff 跳过。
  - `d07`：复用上一轮完整 ESL 全量激励（exit_cycle=35560）；MoonSim `moon_rc=124`（3600s 超时），diff 跳过。
  - `af01`：ESL 全量成功（本轮选用 `case/mbtest_af01_*`，exit_cycle=42000，850,942 行，耗时 912s）；MoonSim `moon_rc=124`（3600s 超时），diff 跳过。
  - 三个用例的 MoonSim 均只产出未完成的中间事件文件，没有最终汇总产物，因此无可用 moon 结果做差分。按本轮规则，`rc=124` 不触发 `stimIncludeSys=off` 回退。
  - 对比事实：上一轮 d07 使用同一份完整 ESL 激励时，MoonSim 在 1800s 内完成（moon_rc=0）；本轮 3600s 未完成，建议关注 Round 8 代码路径的耗时变化。
  - 执行前已清理：上一轮 af01 不完整产物（meta 显示 rc=134/okmsg=0，且所用 case 配置与本轮 `case/mbtest_af01_*` 不同），以及上一轮遗留的 DIFF/REPORT/SUMMARY，避免被复用或污染本轮汇总。
- **Step 3：退出码 0**。生成 `SUMMARY_phase3.md`（`Cases summarized: 0`）。
- **Step 4：退出码 0**。`sanitize_check.py` 全部通过，待带出文件共 1 个、总计 **525 bytes**（严格小于 900 KB）。

## 2. 逐用例 `CASE_STATUS` 清单

```text
CASE_STATUS case=ll17 reuse=0 stim_sys=on esl_rc=0 moon_rc=124 diff_rc=SKIP
CASE_STATUS case=d07 reuse=1 stim_sys=on esl_rc=0 moon_rc=124 diff_rc=SKIP
CASE_STATUS case=af01 reuse=0 stim_sys=on esl_rc=0 moon_rc=124 diff_rc=SKIP
```

## 3. `SUMMARY_phase3.md` 完整内容

```markdown
# SoC Phase 3 Multi-Case Summary (phase3)

Cases summarized: 0

## Overview: Timing, Stimulus & E2E Latency

| Case | Stim (Rd/Wr/Sys) | ESL Exit Cyc (ns) | Moon ns (Drained) | E2E Mean / P95 (ns) | Moon COC In (Rd/Wr) |
| --- | --- | --- | --- | --- | --- |

## Module Counters: HA / L2 / HBM / SLLC (MoonSim vs ESL)

| Case | Moon HA Rd/Wr/Evict/DirtyWB | L2 WrLines (Moon vs ESL) | L2 RdLines (Moon vs ESL) | HBM Rd/Wr (Moon vs ESL) | SLLC DAT (Moon vs ESL) | Blk (SLLC/3DIO) |
| --- | --- | --- | --- | --- | --- | --- |
```

## 4. 各用例关键摘要正文

无。3 个用例的 MoonSim 均在 3600s 上限超时（`moon_rc=124`），未生成 `REPORT_<case>.md` 与 `DIFF_<case>.json`，因此没有可粘贴的关键章节正文。

## 5. 待带出文件清单

| 文件名 | 字节数 | `sanitize_check.py` 校验结果 |
| --- | ---: | --- |
| `SUMMARY_phase3.md` | 525 | `[SAFE TO EXPORT]` |

- 合计：**525 bytes < 921,600 bytes（900 KB）**，目录内共 1 个文件。
- `$EXPORT_DIR` 内无任何原始 CSV、`*_meta.txt` 或原始日志（已审计：0 个）。
- 本次未读取或引用内部 ESL 源码，未修改任何内部 ESL 源码或 MoonSim 源码。
