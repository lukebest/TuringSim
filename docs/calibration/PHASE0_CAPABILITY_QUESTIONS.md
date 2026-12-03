# Phase 0 能力侦察问卷

给内部弱 agent / 同事填。**全部是封闭式问题**：只允许填数字、`是/否`、或从括号里选一个。回答"视情况而定""大致如此"一律视为未回答。

填完这份表之前，不要开始任何参数或微架构对齐工作——表里的答案决定了 Phase 2 的探针还能不能做。

---

## A. 输入能力

| # | 问题 | 允许的答案 |
| --- | --- | --- |
| A1 | 能否用一份自定义的测试用例/配置文件驱动仿真，而不改动源码？ | 能（case/top.toml、sq_top.toml、mb_test_sq.toml、mb_test_self_task.toml、parameter_AI_top、parameter_AI_bottom、parameter_base） |
| A2 | 能否指定**源节点**与**目的节点**？ | 能（case/top.toml 指定 die；sq_top.toml 的 [[sq]] id；mb_test_self_task.toml 的 block_dim、group_dim、group_slice、input_para_array.addr；Tg_Model.conf 的 Tg_Model_Ai_Core_Id_List；TrafGenOnLine.csv 的 OUTPORT_NODE_IDs、dest_list） |
| A3 | 能否指定**注入时刻**（第几拍发包）？ | 只能按统计分布注入（TrafGenOnLine.csv 的 random_setting.req_rate；Tg_Model.conf 的 Tg_Model_Ai_Core_Rd_Bandwidth、Tg_Model_Ai_Core_Wr_Bandwidth；默认 AIC 微基准的注入时刻由内核指令决定，无逐拍配置） |
| A4 | 能否指定**地址流**（给定地址序列 / 步长 / 位翻转）？ | 只能给步长（用例名 req256、stride512 与 input_para_array.addr 决定基址和步长；TrafGenOnLine.csv 的 random_setting.start_addr、end_addr、sequential_addr 只支持连续或范围内随机；无地址序列、无位翻转） |
| A5 | 能否关闭或旁路 Core，只跑 NoC 与 Memory？ | 只能把 Core 流量调到极小（block_dim、num_aic、num_aiv；core_enable_mask 只控制 LOG/STAT，不停止核；默认 12top_2bot 未实例化 TrafGenOnLine，TgModel 需要 TS_cfg 文件） |
| A6 | 随机种子能否固定？同一输入跑两次结果是否逐拍一致？ | 可固定且确定（默认 af01 配置 l2CacheReplaceStrategy=LRU、p_random_compression_enable=false、l2_random_compression_enable=false、RAND_BABG=false，随机路径不生效；MATA/hha_core.cpp:50 的 time(NULL) 仅在 random 替换或压缩开启时生效） |
| A7 | 一次典型运行（现有 af01 规模）墙钟耗时？是否需要排队？ | 1192 秒（19.9 分钟）；排队：否 |

## B. 观测能力

| # | 问题 | 允许的答案 |
| --- | --- | --- |
| B1 | 现有输出里有没有**逐事务**级别的日志（不是聚合统计）？ | 无（log/ 下 808 个 debug 文件均为 0 字节；现有输出为 RingPerf、HALog、HBMCLog、L2Log、3DioLog、CoalesceLog 的窗口聚合。逐事务日志需改配置打开） |
| B2 | 该日志的时间戳单位与精度？ | 拍；整数（现有聚合日志的 Cycle、Current Time、current time；RingPerf CSV 另有 Ns 列，ns、2 位小数。打开逐事务 HHA debug 后时间戳为 now，拍、整数） |
| B3 | 日志里能否看到：事务 ID、源、目的、通道、地址、字节数？ | 事务 ID 无；源 无；目的 无；通道 有（RingPerf CSV 的 Channel、SubChannel）；地址 无；字节数 无（仅聚合字节数）。打开 HHA debug 后：事务 ID、源、目的、通道、地址、字节数 全部有 |
| B4 | 能否看到**弹出失败 / 偏转**次数？ | 有（RingPerf CSV 的 UPOutFail、UPInFail、DNOutFail、DNInFail；UPL1Swap、UPL2Swap；Ring debug 的 ejectFailedTimes） |
| B5 | 能否看到**流控状态**（限流、阻塞、Retry 等待）？ | 有（RingPerf CSV 的 UPFCBlockCC、UPFCBlockCW；RingFlowCtrl CSV 的 InjFcFailCnt、InjFcFailRate、RcvInjFcLevel、RcvEjtFcLevel、CalcFcLevel、TokenBucketDepth、OwnFcLevel、FcCreditRate；CoalesceLog 的 send req no credit、RX RETRY_ACK、RX PCRD_GRNT） |
| B6 | 能否看到 **DRAM 命令级**事件（ACT/PRE/RD/WR 发生在第几拍）？ | 有（public.ini 的 PRINT_DRAM_TRACE=true 输出 lpddr_dram_<ch>_<rank>.log，列 time、ACT/PRE/RD/WR、bank；PRINT_UT_TRACE=true 输出 HBMC_<ch>_trace.log，列 type、address、trans_size、burst_len、mid、delay、ATIME、ch_num、qos、gid、dmc_rate） |
| B7 | 能否按时间窗导出（只导某一段拍数）？日志体积量级？ | 能（public.ini 的 DEBUG_START_TIME、DEBUG_END_TIME；L2Buf.csv 的 log_start_time；RingPerf CSV 的 Cycle 列后过滤）；2.79 GB/次 |
| B8 | 是否已有把日志转成 CSV 的现成脚本？ | 有（script_tools/RingPerf/main.py 输出 ring_log.csv；script_tools/perf_scripts/get_ha_latency.py 输出 *_matched_results.csv；get_aic_rd_latency.py 输出 analysis_*_brif.csv；perf_testcase.py 输出 perf_summary_report.csv） |

## C. 映射执行

| # | 问题 | 允许的答案 |
| --- | --- | --- |
| C1 | 能否在内部跑一个**零依赖 Python 脚本**（3.8+，只用标准库）？ | 能（Python 3.14.3，json、csv、re、sys 标准库可用） |
| C2 | 该脚本能否读到原始日志文件？ | 能（log/ 目录可读，当前 2.79 GB） |
| C3 | 脚本产出的 CSV 能否带出？大小量级？ | 能；HBM 事务级 CSV 40 MB/次（432,587 条，8 列）；HHA 逐事件 canonical CSV 400 MB/次（至少 723 万条）；前 20 行样本小于 1 MB |

---

## 附：给弱 agent 的 shim 填写指令（原样粘贴，不要改写）

```text
你的任务：把下面这份原始日志的字段，映射到右边 8 个固定字段上。只填表，不写代码，不解释。

【红线】
1. 只允许输出这张表格，不要输出任何代码、伪代码、文件路径、类名或函数名。
2. 找不到对应字段就填「无」，不要猜。
3. 单位必须从 ps / ns / 拍 三选一，不要写「大约」。

【待填表】
| 目标字段 | 对应的原始列名 | 单位/取值说明 |
| --- | --- | --- |
| cycle | 行首时间（第 1 列） | 拍 |
| tx_id | task | 十进制 |
| event | TOP RXREQ、TOP TXREQ succ、TOP TXREQ no credit、DDR_INTF TX CMD SUCC、WR CMD COMPLETE、RECV PGRANT | 值域映射见下 |
| node_role | port、subPort（DDR 命令行为 SCH 索引） | 十进制端口号 |
| channel | flit 标签 REQ、RSP、SNP、DAT | 字符串 |
| addr | addr（REQ、RSP、SNP）、req_addr（DAT） | 十六进制 |
| bytes | size | 字节数 = 2 的 size 次方 |
| eject_fail | 无 | 0 |

【事件值域映射】（原始取值 → INJECT/ARRIVE/EJECT/COMPLETE/BLOCK/RETRY/DROP 之一）
| 原始取值 | 映射到 |
| --- | --- |
| TOP RXREQ、TOP RXSNP、TOP RXRSP、TOP RXDAT、RX MEM RSP、RX MEM DAT | ARRIVE |
| TOP TXREQ succ、TOP TXSNP succ、TOP TXRSP succ、TOP TXDAT succ | INJECT |
| TOP TXREQ no credit、TOP TXSNP no credit、TOP TXRSP no credit、TOP TXDAT no credit、TOP TXDAT txdat limit | BLOCK |
| DDR_INTF TX CMD SUCC [READ]、DDR_INTF TX CMD SUCC [WRITE] | INJECT |
| WR CMD COMPLETE、recv chi rsp of Comp、recv chi rsp of compack | COMPLETE |
| RECV PGRANT、RESEND ready | RETRY |
| 其余 | 无 |
```

拿到这张表后，把它填进 `field_map.json`，用 `esl_shim.py` 转一份样本出来即可。**不要把 shim 的代码带出**，只带出它生成的 canonical CSV 的**前 20 行**与总行数，用于外部验证字段是否对得上。

---

## 出网前自检（30 秒）

- 全文搜索 `;` `{` `}` `::` `->` `if (`：应全部为 0 命中。
- 全文搜索 `/home/`、`/work/`、盘符路径：应为 0 命中。
- 出现「通常」「大约」「取决于」「视情况」：必须改写成具体数字或「未确认」。
- 每个回答都能对应到 A/B/C 的编号，没有自由发挥的段落。
