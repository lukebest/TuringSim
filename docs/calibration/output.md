5 个变体全部返回 0。Step 3：生成消融对比表。





Step 4：打包并进行脱敏校验。





Round 18 的四个步骤全部完成，脱敏校验通过。

---

## 1. 执行状态

| Step | 内容 | 退出码 / 结果 |
|---|---|---|
| 1a | 源码与工具检查（21 项，逐条直接执行） | **全部 rc=0** |
| 1b | `cmake` 配置 | 0 |
| 1c | `cmake --build --target simulator` | 0（`ninja: no work to do`，保持 Round 17 的编译产物，本轮未改源码） |
| 1d | `simulator` / `$ESL_DIR/sim` 可执行 | 0 / 0 |
| 1e | ll17 缓存 ESL 产物（CSV / 日志目录 / meta / 基线 REPORT） | 4 项全部 rc=0；`case=ll17 cached_esl=yes` |
| 1f | `df -h` Avail | 733G（两处同卷，均 733G） |
| 2 | 基线配置 + 5 个变体 `moon → diff` | 全部 0，5 个变体均产出 `REPORT_ll17.md` |
| 3 | 生成 `ABLATION_ll17.md` | 0，无缺失变体行，无 `n/a` |
| 4 | 打包 `export_ready_ablation` + `sanitize_check.py` | 0，`[SAFE TO EXPORT] 6 file(s), total=86479 bytes (< 921600)` |

## 2. 全部 ABL_STATUS

```
ABL_STATUS variant=tx0 moon_rc=0 diff_rc=0
ABL_STATUS variant=lock96 moon_rc=0 diff_rc=0
ABL_STATUS variant=miss44 moon_rc=0 diff_rc=0
ABL_STATUS variant=pq44 moon_rc=0 diff_rc=0
ABL_STATUS variant=combo moon_rc=0 diff_rc=0
```

## 3. ABLATION_ll17.md（原样）

```markdown
# Round 18 ll17 Config Ablation (baseline = Round 17)

Variants: `tx0`=ha.p_tx_dat_buffer_depth=0, `lock96`=ha.p_lock_table_per_pipe=96, `miss44`=ha.p_miss_buf_per_pipe=44, `pq44`=ha.p_protocol_que_depth=44, `combo`=all four

## Timing & Latency (ns)

| Variant | Moon ns | ESL ns | E2E P50/Mean/P95/Max | s5 HA P50/Mean/P95/Max | s6a Bot Mean/P95 | haAvgReadLat | haHbmAvgReadLat | RowConflict | Pre |
| --- | ---: | ---: | --- | --- | --- | ---: | ---: | ---: | ---: |
| baseline | 26279.6 | 19600.0 | 792.4/2325.128/8536.8/19676.4 | 553.77/2139.997/8377.81/15881.03 | 111.332/340.53 | 1612.478 | 236.004 | 7735 | 28588 |
| tx0 | 23316.8 | 19600.0 | 730.0/2284.998/8375.2/16840.4 | 295.79/305.045/517.64/974.67 | 1906.784/7982.6 | 311.038 | 250.955 | 9074 | 32210 |
| lock96 | 26136.4 | 19600.0 | 960.4/2618.616/9546.4/19133.6 | 747.26/2434.055/9373.6/12798.01 | 110.789/344.9 | 1737.977 | 157.825 | 4997 | 22139 |
| miss44 | 24960.4 | 19600.0 | 1326.4/1478.063/2696.4/15712.8 | 1186.51/1337.449/2458.64/9009.42 | 70.129/221.45 | 954.407 | 106.29 | 286 | 8360 |
| pq44 | 27482.0 | 19600.0 | 1049.6/3100.529/10018.8/20661.2 | 745.04/2897.172/9824.52/16910.74 | 128.978/400.07 | 2120.347 | 223.408 | 7278 | 27379 |
| combo | 21607.272 | 19600.0 | 1353.6/1476.532/2552.4/13240.8 | 1193.73/1231.489/2222.89/4876.68 | 174.69/297.1 | 882.679 | 106.515 | 282 | 8333 |

## Queue / Bottleneck Counters

| Variant | Drained/InFlight/Leaked | haRxFull | haPqFull | haLockFull | haLockConflicts | haTxDatFull | haDatBufFull | botEjectFail | botL1Swap | botL2Swap | sllcTxBlocked | sllcRSP | cocReadResidNs |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| baseline | 1/0/0 | 845750 | 343258 | 1839393 | 57572 | 3189078 | 219900 | 1234817 | 24824 | 2366 | 69082 | 860618 | 2307.914 |
| tx0 | 1/0/0 | 80074 | 2285 | 198842 | 2132 | 0 | 0 | 1526454 | 23956 | 3741 | 156891 | 860618 | 2267.759 |
| lock96 | 1/0/0 | 1035515 | 1250656 | 3881514 | 7818 | 2935759 | 109643 | 1192409 | 23428 | 2356 | 83676 | 860618 | 2601.537 |
| miss44 | 1/0/0 | 1534575 | 1509407 | 0 | 2930 | 214340 | 2707 | 541925 | 18480 | 40 | 0 | 860617 | 1460.39 |
| pq44 | 1/0/0 | 903481 | 1024302 | 1378055 | 75928 | 3735903 | 221414 | 1573475 | 28326 | 4551 | 147409 | 860618 | 3083.671 |
| combo | 1/0/0 | 1568659 | 1488442 | 0 | 2886 | 0 | 0 | 572737 | 18858 | 9 | 0 | 860617 | 1458.847 |
```

## 4. 待带出文件清单

| 文件 | 字节数 | sanitize_check.py |
|---|---:|---|
| `ABLATION_ll17.md` | 2,402 | `[SAFE TO EXPORT]` |
| `REPORT_ll17_tx0.md` | 16,838 | `[SAFE TO EXPORT]` |
| `REPORT_ll17_lock96.md` | 16,821 | `[SAFE TO EXPORT]` |
| `REPORT_ll17_miss44.md` | 16,787 | `[SAFE TO EXPORT]` |
| `REPORT_ll17_pq44.md` | 16,837 | `[SAFE TO EXPORT]` |
| `REPORT_ll17_combo.md` | 16,794 | `[SAFE TO EXPORT]` |
| **合计** | **86,479** | 门禁输出：`[SAFE TO EXPORT] 6 file(s), total=86479 bytes (< 921600)` |

`export_ready_ablation` 只有上述 6 个文件，没有 `REMOVED_UNSAFE`；不包含 CSV、`*_meta.txt` 或原始日志，总大小 86,479 字节，严格小于 900 KB。

## 数据侧要点（供你判断，非执行结论）

- **各单项相对基线的 Moon 总时长**：`tx0` 23,316.8 ns（−2,962.8）、`miss44` 24,960.4 ns（−1,319.2）、`lock96` 26,136.4 ns（−143.2）、`pq44` 27,482.0 ns（+1,202.4）；`combo` 21,607.272 ns，为所有变体中最快（相对基线 −4,672.3）。
- **与 ESL 的差距**：基线 26,279.6 ns 对 19,600.0 ns，即使 `combo` 达到 21,607.272 ns，仍高于 ESL 约 10%。
- **`tx0` 的权衡很明显**：`haTxDatFull`/`haDatBufFull` 归零、`haAvgReadLatency` 1612→311 ns，但背压被推到 bot 侧——`s6a_bot_ret` 均值 111→1907 ns、P95 341→7983 ns，`botEjectFailures` 1,234,817→1,526,454。总时长虽降，E2E 均值只从 2325 降到 2285，等于把瓶颈从 HA 挪到了 bot 返回路径。
- **`miss44` 是唯一同时压低行冲突的单项**：`haHbmRowConflict` 7735→286、`haHbmPre` 28588→8360、`s5_ha_mem` 均值 2140→1337 ns；代价是 `haRxFull`/`haPqFull` 大幅上升（845,750/343,258 → 1,534,575/1,509,407），说明背压前移到了 HA 输入侧。
- **`combo` 的 E2E 分布最集中**：均值为 1476.5，P95 为 2552.4（基线 P95 为 8536.8），最大值从 19676.4 降到 13240.8；`haLockFull`/`haTxDatFull`/`haDatBufFull` 全为 0，`sllcTxBlockedCycles` 为 0。但 `haRxFull`/`haPqFull` 为所有变体最高（1.57M/1.49M），下一步最值得检查的是输入侧容量。
- `pq44` 是唯一让总时长变差的单项（+1,202.4 ns），`haLockConflicts` 57,572→75,928、`botEjectFailures` 升至 1,573,475。
- 全部变体均 `drained=1 / inFlight=0 / leaked=0`，仿真正常收尾。`ABLATION_ll17.md` 表格由脚本从各 REPORT 机械抽取，数值直接取自报告，我未做任何调整。
