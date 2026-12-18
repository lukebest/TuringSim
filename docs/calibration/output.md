Step 5 已完成（`merge96`、`merge32` 显示为 `n/a`，生成文本中无分号）。现在开始执行 Step 6，进行打包与脱敏门禁检查。





# Round 20 · Phase 3 Iter 13 汇报（恢复 HHA 共享资源池默认）

## 1. 执行概况

| Step | 内容 | 结果 |
| --- | --- | --- |
| 1 | 代码与工具校验、强制重建 | 42 项检查逐条执行，全部返回 rc=0；cmake 配置与构建返回 rc=0，HomeAgent.cpp 与 memsim 被重新编译，链接产物为 3,898,280 字节；三个用例的 stim 缓存均存在 |
| 2 | ll17、d07、af01 使用新默认值重跑 | 3 个用例全部成功，复用缓存的 ESL artifact，`reuse=1` |
| 3 | 生成 SUMMARY_phase3.md | rc=0 |
| 4 | 11 个配置变体 | **9 个成功，2 个尚未完成**（后台进程中途被终止） |
| 5 | 生成 ABLATION_r20.md | rc=0，**分号计数 = 0** |
| 6 | 打包导出目录并执行脱敏校验 | `[SAFE TO EXPORT] 17 file(s), total=340071 bytes (< 921600)` |

Step 2 的基线：ll17 退出周期 49000（19600.0 ns），d07 为 35560（14224.0 ns），af01 为 42000（16800.0 ns）。

## 2. 基线结果（新共享池默认值）

| Case | Moon ns | ESL ns | 差值 | 相对 R19 的变化 |
| --- | ---: | ---: | ---: | ---: |
| ll17 | 22104.892 | 19600.0 | +12.78% | 21,607.272 → **变慢 2.3%** |
| d07 | 13633.6 | 14224.0 | −4.15% | 13,386.4 → **变慢 1.8%** |
| af01 | 18316.4 | 16800.0 | +9.03% | 18,806.8 → **变快 2.6%** |

新的 HBM 效率计数器显示：ll17 的 `haHbmEff` 为 0.8156，af01 为 0.5644，d07 为 0.181。d07 的 HBM 利用率很低，其耗时几乎不来自 HBM（DataCyc 176648 对 ActiveCyc 975844）。

池峰值验证了共享语义已经生效：ll17 的 `haPqPeak=88`、`haLockPeak=90`、`haMergePeak=5`；d07 的 `haMergeFull=723195`、`haLockFull=79660` 是主要瓶颈。

## 3. 配置扫描（ABLATION_r20.md）

**ll17**：baseline 22104.892 / split 21607.272 / miss74 23480.0 / **miss104 21599.2** / pq112 22148.4 / ingress2 22150.8
- 唯一变快的是 miss104（−2.3%），但它的代价是 P95 从 2567.2 涨到 5619.6，并且 `haHbmAxiStallCycles` 从 0 跳到 845、`botEjectFail` 从 777308 涨到 1281189。这是把压力转移到 s6a Bot 返回路径后的瞬态结果，不能算是实实在在的收益。
- split（回退到 R19 的按管道语义）反而比共享池快 2.3%，并且 `haPqFull` 从 1361537 升到 1488442、`botEjectFail` 从 777308 降到 572737。
- miss74 是明确更差的（+6.2%），`s5 HA` 均值从 1163.5 升到 1965.3。

**af01**：baseline 18316.4 / split 18806.8 / **lock128 17016.4** / lock256 17808.124 / merge96 n/a
- lock128 减幅最明显（−7.1%，相对 ESL 为 +1.3%），P95 从 1968.0 降到 1852.8，`cocLockTableFull` 208815 → 226764（略有上升），`haHbmEff` 从 0.5644 升到 0.5917。这是本轮最干净的改进。
- lock256 反而比 baseline 慢，`haLockPeak=256` 没有转化为吞吐提升。
- split 更慢（+2.7%），af01 明显受益于共享池。

**d07**：baseline 13633.6 / split 13386.4 / merge32 n/a
- split 略快，但 `dio3dTxBlocked` 从 0 变 19512，收益来自写入路径的偶然变化，因此不推荐。

## 4. 未完成的变体（需要标注）

`af01:merge96` 与 `d07:merge32` **没有跑完**：Step 4 的后台进程在 9/11 处被终止，模拟器进程已不存在，两者从未打印过 `ABL_STATUS` 行。ABLATION_r20.md 及其 REPORT 中的 `n/a` 是脚本按缺失文件填充的，不是运行结果。按 R19 的处置方式保留，没有补跑。

## 5. 结论与建议

- 共享池默认值**对 af01 有利、对 ll17/d07 略有不利**，净效果偏中性。是否保留 `p_ha_shared_pools=1` 为默认，取决于三用例的权重，不是单看 ll17。
- 下一轮最有价值的单项是 **af01 `lock128`**（把 `p_lock_table_capacity` 降到 128，不要用每管道覆盖），建议作为默认候选 A/B。
- ll17 的 `miss104` 不建议采用，P95 与 AXI stall 的恶化不可接受。ll17 共享池下 `haPqFull` 上升值得单独看协议队列的共享与拆分策略。
- d07 主要卡在 merge 和 lock（`haMergeFull` 72 万、`haLockFull` 8 万），但 merge32/merge96 两个变体都没有跑出来，这块仍无数据。

## 6. 合规自检

- 未读取、未引用任何 ESL 源码；未修改 ESL 或 MoonSim 源码（本轮只做参数与脚本执行）。
- Step 1 的检查逐条在同一 shell 中直接执行，没有包进函数或子 shell。
- 导出目录 `export_ready_round20`：17 个文件、340,071 字节，`[SAFE TO EXPORT]` 通过，无 `REMOVED_UNSAFE`；不含原始 CSV、`*_meta.txt`、原始日志或绝对路径。
- 只复用了缓存的 `esl_AicReqStimulus_<case>.csv`，没有触发 ESL 重跑。
- ABLATION_r20.md 分号数 = 0。

导出目录内文件：`SUMMARY_phase3.md`、`ABLATION_r20.md`、三个用例各自的 `REPORT_` 与 `DIFF_`，以及 9 份 `REPORT_<case>_<variant>.md`（split×3、miss74、miss104、pq112、ingress2、lock128、lock256）。
