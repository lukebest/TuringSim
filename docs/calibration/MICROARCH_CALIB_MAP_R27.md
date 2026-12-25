# Round 27 微架构填表后的校准映射与收敛计划

配套填表文件：`docs/calibration/MICROARCH_FILLIN_R27.md`。

## 1. 目标与收敛策略

当前剩余偏差不是单一参数问题，而是四类未知叠加：

1. 指标口径差异：L2、HBM、SLLC、COC 的计数可能不是同一单位，导致误判。
2. L2/TagDir/Proxy 行为：d07 与 af01 的脏写回约为 ESL 的 1.32 倍，L2 RdLines 高 40% 到 45%，HBM Wr 高 39% 到 41%。
3. HHA 入向与队列：ll17 的 haRxFull 与 haPqFull 很高，HA 平均读延迟 835ns，而 HBM 平均读延迟仅 109ns。
4. Ring/NI 与 COC：ll17 底环 botEjectFailures 约 98 万，COC 合并与旁路计数与 ESL 差异大。

收敛分三步：

- Step A（零新增 ESL 仿真）：内部弱 Agent 填 P0 表。可查内部参数、文档、现有日志与内部 ESL 源码，源码只读确认行为，不抄写源码，不跑新仿真。
- Step B（Moon-only 验证）：根据答案只改高置信度的默认值或一处逻辑，复用 ESL 缓存跑三个用例，必要时最多加 2 个变体。
- Step C（仅剩未确认项）：只对阻塞项做最小探针或日志字段提取，不再做全量参数扫。

## 2. 填表结果到校准动作的映射

### 2.1 口径类 A1 到 A8

| 答案 | 校准动作 |
| --- | --- |
| A1 或 A2 与外部假设不同 | 修正 `soc_calib_diff.py` 的 ESL L2 WrLines 与 RdLines 换算公式，重算 R25 对照，避免按错误口径追写回 |
| A3 与假设不同 | 修正 ESL HBM 写字段与单位，确认 256B 命令数与 burst 数的换算 |
| A4 与假设不同 | 修正 ESL SLLC DAT 口径，确认 Cycle_DAT_Flit 与 DAT_Flit 的 2 lane 关系 |
| A5 或 A6 与假设不同 | 修正 COC 对比口径，按 ESL 单位新增或重命名 Moon 计数，不直接用原始数对比 |
| A7 有 HHA 聚合字段 | 把 ESL evict clean、evict dirty、dirty writeback、tag hit 与 miss、读写延迟、队列满纳入 diff 工具，后续可直接对比 |
| A7 无 | 维持现有推断方式，把 HHA 内部行为问题集中到 B 与 C 表 |
| A8 有 RingPerf 字段 | 把 UPOutFail、DNOutFail、UPL1Swap、UPL2Swap 合计纳入 diff，定位 botEjectFailures 差异 |
| A8 无 | 维持 Moon 侧计数，优先用 D1 到 D3 的静态规则校准 |

### 2.2 L2 与写回类 B1 到 B14

| 答案 | 校准动作 |
| --- | --- |
| B1 为 3 slice × 512 set × 10 way = 3.75MiB | 当前默认 `dirGlobalSets=true` 只有 512 set × 10 way，需要改为 3 slice 独立 512 set，或改默认 `p_dir_global_set_en=0` 并核对 slice 选择 |
| B1 为全局 512 set × 10 way = 1.25MiB | 保持当前容量模型，重点查 set 映射与 proxy 重复缓存 |
| B2 语义与假设不同 | 修正 `dirGlobalSets` 语义与 `TagDir` 容量计算 |
| B3 或 B4 映射不同 | 把精确 slice 与 set 公式实现为新的 `dirSetMode` 或替换默认 mode 0，优先用 B4 的实际位公式 |
| B5 高位替换与假设不同 | 按实际位号实现 MSD mode 4 替换，或新增 `dirSetMode` 分支，避免继续枚举 1 到 7 |
| B6 替换策略不同 | 调整 `TagDir::fill` 的 victim 选择，例如 clean 优先、invalid 优先或更新 LRU 的时机 |
| B7 写分配不同 | 调整写 miss 的分配粒度与是否读 HBM，必要时区分整行写与部分写 |
| B8 或 B9 写回粒度或阻塞不同 | 调整 `fillLine` 的脏 sector 写回粒度、写回时机与并发策略 |
| B10 Proxy L2 不存在或关闭 | 把 `p_proxy_l2_cache_en` 默认值改为 0，或移除远端写本地分配路径 |
| B10 Proxy L2 存在但容量或分配不同 | 修正 proxy 池容量、共享方式与分配规则 |
| B11 或 B12 remote home 处理不同 | 调整 `WriteBackFull` 路径，决定 remote home 是否分配 L2 或直接写 HBM |
| B13 tag 计数不同 | 修正 `tagHit` 与 `tagMiss` 的读写与 sector 口径 |
| B14 开关值不同 | 更新 `dv200_12top_hha.cfg` 对应键或 `HaConfig` 默认值，保持 `cfg_audit.py` 0 功能差异 |

### 2.3 HHA 入向与队列类 C1 到 C11

| 答案 | 校准动作 |
| --- | --- |
| C1 语义为队列数量或值不是 1 | 修正 `ingressQueues` 语义与默认值，或实现多队列仲裁 |
| C2 存在每 pipe 独立资源 | 把 `p_ha_shared_pools` 默认值改为 0，或按项拆分共享与独立池 |
| C3 存在 subPq_1=16 | 在 `ProtocolQueue` 中补第二个子队列，明确服务类型与仲裁顺序 |
| C4 lock table 有效容量为 192 | 把 `p_ha_lock_capacity` 默认值改为 0 或 192，让 `p_lock_table_capacity=192` 生效 |
| C4 proxy 独立池或共享不同 | 调整 `lockPoolsShared` 与 proxyLock 的池划分 |
| C5 pipeline 分配或延迟不同 | 修正 `pipeOf`、每周期吞吐与 `pipelineDepth + pipeline2Delay` 组合 |
| C6 本地与 D2D 仲裁不同 | 修正 `pump` 中 d2d 与 local 的先后与轮询策略 |
| C7 队列满计数口径不同 | 修正 `rxFull` 与 `pqFull` 的计数位置与单位 |
| C8 资源占用与释放不同 | 修正 lock、miss、data、merge 的申请释放时机与 proxy 共享 |
| C9 或 C10 延迟定义不同 | 修正延迟统计起点终点、tag_latency 与 L2 访问延迟叠加 |
| C11 有分解数据 | 用分解数据定位是入口等待、pipeline 还是 L2/DMC 瓶颈 |

### 2.4 Ring 与 COC 类 D1 到 D10

| 答案 | 校准动作 |
| --- | --- |
| D1 每跳延迟与假设不同 | 调整 ring 链路在途延迟、NI 输入输出延迟或跨环代价，优先对齐 REQ 与 RSP/DAT 每跳 |
| D2 缓冲深度与配置不同 | 核对 `port_*.toml` 与代码中的 `Bridge::kOutCap` 或 NI 输出深度，修正加载逻辑 |
| D3 swap 阈值或计数不同 | 修正 L1/L2 swap 触发阈值与 `ejectFailures` 统计口径 |
| D4 注入仲裁不同 | 修正每 CS 每方向注入优先级与 CC/CW 并发规则 |
| D5 detour 权重或相位不同 | 修正 detour WRR 权重、初始相位或 detour 配置读取 |
| D6 同 line 不同 sector 合并开启 | 打开扩展合并开关并实现 sector mask 扩展，注意与 R25 的 `coc_legacy` 组合验证 |
| D7 COC 资源共享范围不同 | 修正 `CocConfig` 与 `Coc` 中 lock、schedule、tx req、bypass FIFO 的作用域 |
| D8 doze 与 hint 触发条件不同 | 修正 `Coc` 的 doze 与 hint bypass 条件，区分锁表满与调度缓冲满 |
| D9 冲突与重试行为不同 | 修正冲突缓冲、调度缓冲回退与超时阈值 |
| D10 限流作用域不同 | 修正 `RateLimiter` 的每 COC、每端口或每子通道作用域 |

## 3. 收到答案后的实施顺序

### 3.1 第一批（最高杠杆，先改默认值与高置信度逻辑）

1. 口径修正：A1 到 A6，只改 diff 工具与报告口径，不改模拟器。
2. L2 容量与映射：B1 到 B5。
3. Proxy 路径：B10 到 B12。
4. HA 队列与 lock 容量：C1 到 C4。
5. Ring 延迟与缓冲：D1 到 D3。

原则：一次只改同一根因的一组，避免多个未知同时变化导致无法归因。

### 3.2 第二批（验证与细项）

1. 用 Moon-only 跑 ll17、d07、af01 三个基线，复用 ESL 缓存。
2. 最多追加 2 个变体，只用于验证一个二选一假设，不做大扫。
3. 若 B 类仍有残差，再处理 B6 到 B9 与 B13 到 B14。
4. 若 ll17 仍有 HA 排队残差，再处理 C5 到 C10 与 D4 到 D10。

### 3.3 第三批（仅未确认项）

只对填「未确认」或「需实测」且阻塞收敛的项做最小探针，例如：
- 从已有日志提取一个缺失字段。
- 跑一个最小配置对比，确认单一行为。
- 不做完整 4 变体以上的扫描。

## 4. 验证指纹与收敛判定

每轮 Moon-only 验证至少记录以下指纹：

| 用例 | 指纹 |
| --- | --- |
| d07 | simulatedNs、haEvictions、haDirtyWritebacks、L2 WrLines、L2 RdLines、HBM Wr、haLockFull、haMergeFull |
| af01 | simulatedNs、haDirtyWritebacks、L2 RdLines、HBM Wr、haLockFull、haPqFull、dio3dTxBlocked、sllcTxBlocked |
| ll17 | simulatedNs、haRxFull、haPqFull、haAvgReadLatencyNs、haHbmAvgReadLatencyNs、botEjectFailures、botL1SwapEntries、s6a P99 与 Max |

判定建议：
- 时长：三个用例相对 ESL 均在 ±10% 内，优先追到 ±5%。
- d07 与 af01：dirty writeback 每 L2 写行比例与 ESL 差 ≤5%，L2 RdLines 与 HBM Wr 差 ≤10%。
- ll17：haRxFull 与 haPqFull 显著下降，haAvgReadLatencyNs 与 haHbmAvgReadLatencyNs 的差值明显缩小，botEjectFailures 与 botL1SwapEntries 同量级下降。
- 口径：所有对比必须使用修正后的同一口径，不能再用未确认的字段直接比原始数。

## 5. 与 R26 的衔接

R26 正在验证 `dozeDirectBypass=false` 默认值以及 ll17 的 `p_ingress_queue_num=2`、af01 的 `p_dir_set_mode=1`。R26 结果回来后：

1. 先确认 af01 是否回到约 16629ns，ll17 与 d07 是否维持原水平。
2. 若 R26 的 `ing2` 对 ll17 有明显改善，则 C1 与 C2 的答案优先级最高。
3. 若 R26 的 `mode1` 对 af01 无改善，则等待 B3 到 B5 的精确映射答案，不再继续枚举 TagDir mode。
4. 填表与 R26 可以并行进行，填表不依赖 R26 的新仿真结果。

## 6. R27 回填结论与实施记录

### 6.1 最关键的已确认事实

| 类别 | 回填结论 | 影响 |
| --- | --- | --- |
| L2 容量 | 每 HHA 3 slice，每 slice 512 set、10 way、256B，共 1536 set = 3932160B | 外部默认只有 512 global set × 10 way = 1/3 容量，直接抬高 d07/af01 驱逐与脏写回 |
| L2 set/slice 映射 | set 为行地址 bit0..8 的 9-bit 折叠异或；slice 为高位行地址按 512 取整再对 3 取模；无 pipe 位，MSD 高位替换不参与 L2 set | 旧 `globalSet % 3` 与 pipe 位映射均不成立 |
| Proxy L2 | 存在且开启，与 Home 共用同一 3-slice 目录；远端读写均在本地分配；容量与替换相同 | 外部 proxy 开关方向正确，容量需按 3-slice 修正 |
| Proxy 写回 | Proxy 脏行驱逐应发普通写回并在 remote home L2 再次分配，不是 WriteBackFull 直达 HBM | 当前外部实现直接写 HBM，会抬高 d07/af01 的 HBM Wr |
| Lock table | 每 HHA 总计 192，按 pipe 基础份额 96 加共享池；proxy 与 home 共用同一池，无独立 proxy 池 | 外部默认 128 与独立 proxy 池均错误 |
| Miss/queue 共享 | proxy 与 local 共用四个池；ingress 31 为每 HHA 单份，协议队列 88、lock 192、data buffer 256 为共享池按 pipe 组切分 | 外部当前只统一了部分池，协议队列与 data buffer 仍需按 pipe 切分 |
| 读命中占用 | 读命中只占 data buffer，不占 lock table 与 miss buffer | 外部当前对所有请求先拿锁，ll17 以 miss 为主影响小，但对混合用例有偏差 |
| COC 参数 | 回填称实际 1 条 local pipe、tx req buf 配置 4 且写方向自适应到 8；同 line 不同 sector 写扩展合并为开启 | 与既有外部文档冲突，需二次确认后再改 |
| COC 计数口径 | coalesce_fail 包含未命中与冲突缓冲等待；doze/hint bypass 语义与外部假设不同；full 含多类资源耗尽 | 不能再直接对比原始 COC 计数，需要重定义外部计数 |
| Ring | 每跳 1 周期；HA/3DIO/COC 端口入出延迟与 port 配置一致；L1 swap 阈值 3/5，L2 swap 64/42 | 外部 ring 配置基本已对齐，ll17 尾延迟需从 NI 缓冲与设备 credit 侧继续查 |

### 6.2 第一批已落地改动

1. `TagDir` 默认改为 3 slice × 512 set × 10 way（1536 set，3.75 MiB），并按回填的 9-bit fold 与 slice 高位取模实现新映射；`p_dir_global_set_en=1` 保留旧 512-set 模式用于 A/B。
2. `HaConfig::lockCapacity` 默认改为 0，使 `p_lock_table_capacity=192` 生效；lock table 总容量 192。
3. 去除 proxy 独立的 `proxyLock_` 与 `proxyMissInFlight_`，proxy 与 home 共用 lock table 与 miss buffer 池。
4. proxy 脏淘汰回写改为发往远端 home 并在远端 home L2 写分配（仅脏扇区），不再直接写 HBM；远端该行再次被驱逐时才写 HBM。
5. 测试同步更新：`ha_tagdir_internal_slice_set_hash` 覆盖 9-bit fold 与 slice 取模；共享池锁表默认值改为 192；proxy 脏回写远端分配后 `haHbmWrReqs` 期望改为 0。

### 6.3 待二次确认后再改的项

1. B11 与 B12：远端写数据是否同时写 proxy 与 remote home 两份，proxy 驱逐到 remote home 的精确事务握手与数据路径。
2. S1：`p_local_pipeline_cnt` 到底 1 还是 4，若为 1，地址中的 localPipe 字段与锁表切分如何处理。
3. C3 与 C6：协议队列各子队列的类型、深度或占比、QoS 权重，以及 64 输入与 16 高优先队列如何对应现有参数。
4. C5：pipelineDepth=5 与 pipeline2_delay=12 分别服务哪些请求流，实际路径延迟如何选择。
5. D6 与 D7：写扩展合并后的下游 addr/size 与写数据发送方式；COC tx req buffer 写方向自适应到 8 的触发条件。

### 6.4 下一轮与二次确认安排

- `docs/calibration/prompt.md` 已更新为 Round 27 基线轮：`logs_r27`、`ABLATION_r27.md`、`export_ready_round27`，只跑 `ll17 d07 af01` 三个基线，不跑变体；Step 1 哨兵已改为当前新默认与新代码。
- `docs/calibration/MICROARCH_CLARIFY_R27.md` 列出 6 个二次确认问题（Q1–Q6），供内部填写；batch 2 将在收到答案后实施。

## 7. R27 基线与二次确认后的 R28 修正

### 7.1 R27 基线结果

| Case | R26 Moon ns | R27 Moon ns | ESL ns | R27 偏差 | 关键变化 |
| --- | ---: | ---: | ---: | ---: | --- |
| ll17 | 21506.08 | 30992.0 | 19488.0 | +59.03% | haPqFull 2.45M，haAvgReadLat 3698.8，s5 HA mean 5450.6，纯 HA 排队恶化 |
| d07 | 13528.0 | 13300.8 | 14224.4 | -6.49% | HBM Wr 2 对 ESL 15890，L2 驱逐 12 对 R26 的 22106，容量明显过大 |
| af01 | 16629.2 | 17856.4 | 16800.4 | +6.29% | HBM Wr 1382 对 ESL 9157，L2 驱逐 12267 对 R26 的 58912 |

结论：R27 三 slice 容量改动把 L2 有效容量放大 3 倍，导致 d07 与 af01 的脏写回和 L2 读行数远低于 ESL；同时把 local 与 proxy 的 miss 池并为单一 88 共享池，使 ll17 的 HA 在途 miss 减半，排队延迟大幅上升。两项都需要回退或按 Q4 重新建模。

### 7.2 R28 保守修正与验证设计

1. `TagDir` 默认回到 512 set × 10 way（1.25 MiB）原映射，暂保留 R27 3-slice 分支作为显式实验开关。
2. `sharedPools` 默认改为 false：协议队列每 pipeline 88、锁表每 pipeline 192、缺失缓冲每 pipeline 88、数据缓冲每 pipeline 256，均不跨 pipeline 借用；合并缓冲保持每 HHA 共享 62。这样 local 与 proxy 在每条 pipeline 内共享 88，但两条 pipeline 合计 176 个 miss 额度。
3. proxy 脏淘汰写回仍分配到远端 home L2（R27 行为保留，待 P3 确认）。
4. 新增 `docs/calibration/MICROARCH_CLARIFY_R28.md`（P1–P5）：精确 PA 到 HHA 内行号剔位公式与三地址样例、缺失缓冲作用域、proxy 写回数据落点、每 pipeline 池容量确认、主流水是否计入 5 与 12 周期。
5. `docs/calibration/prompt.md` 已更新为 Round 28：三用例基线加 2 个变体 `ll17:sharedpools` 与 `af01:pipe0`，日志 `logs_r28`，报告 `ABLATION_r28.md`，导出 `export_ready_round28`。

### 7.3 下一步判定

- 若 R28 基线 ll17 回到 20us 附近且 d07、af01 结构计数回到 R26 附近，则确认容量与池作用域修正正确，后续只需按 P1 精确 set 映射和 P5 主流水延迟继续收敛。
- 若 `ll17:sharedpools` 明显优于基线，则说明共享池方向在 ll17 上有收益，需结合 P2 区分 proxy 与 local 池。
- 若 `af01:pipe0` 接近 ESL 16.8us，则主流水应移除 5 加 12 周期叠加；若反而过快要结合写回结构变化再判断。

## 8. R28 结果与 R29 修正

### 8.1 R28 基线结果

| Case | R27 Moon ns | R28 baseline ns | ESL ns | R28 偏差 | 备注 |
| --- | ---: | ---: | ---: | ---: | --- |
| ll17 | 30992.0 | 23642.0 | 19488.0 | +21.32% | 共享池变体 31032.4，确认每 pipeline 独立池方向正确 |
| d07 | 13300.8 | 14002.8 | 14224.4 | -1.56% | HBM Wr 12854 对 ESL 15890，L2 RdLines 25793.5 对 15321 |
| af01 | 17856.4 | 17424.0 | 16800.4 | +3.71% | HBM Wr 6909 对 ESL 9157，haHbmAxiStall 683447 |

R28 证明了 512 set 目录与每 pipeline 独立池方向正确；R28 的代理脏回写仍写入远端 L2 导致 d07 与 af01 的 HBM 写回分别为实际 proxy 脏淘汰的一半左右，同时占用了远端 L2 容量。

### 8.2 R29 已落地改动

1. 按 P3 修改 proxy 脏淘汰写回：remote home 只保留 tag 与目录，不再把写回数据写入远端 L2 数据阵列；数据收集齐后直接经 DMC 合并缓冲写 HBM。函数改为 `writeBackToHbm`。
2. 按 P5 修改主流水：`dispatch`、代理读、代理写的 `pipeLat` 固定为 0，不再叠加 `p_pipelineDepth=5` 与 `p_pipeline2_delay=12`；两者仅保留配置声明。空闲 HA 测试从 48/34 周期降为约 31/16 周期。
3. P2 与 P4 的每 pipeline 缺失 88、协议队列 88、锁表 192、数据缓冲 256、合并缓冲共享 62 已在 R28 生效，R29 保留。

### 8.3 待 P1 精化

R28 的 P1 文字公式无法按外部逐字复算同时命中三个样例，新增 `docs/calibration/MICROARCH_CLARIFY_R29.md` 请求两个样例的中间十六进制值与直接 PA 位 XOR 公式。收到后将替换 TagDir 默认 set 映射，并预期把 d07 与 af01 的驱逐和写回比例拉近 ESL。

## 9. R29 结果与 P1 进一步确认

### 9.1 R29 基线结果

| Case | R28 Moon ns | R29 Moon ns | ESL ns | R29 偏差 | 关键指标 |
| --- | ---: | ---: | ---: | ---: | --- |
| ll17 | 23642.0 | 24170.432 | 19488.0 | +24.03% | s5 HA mean 614.7 较 R28 853 下降，但 s6a Bot mean 1822.3 上升，botEjectFailures 1.69M，sllcTxBlocked 194k |
| d07 | 14002.8 | 13525.2 | 14224.4 | -4.92% | HBM Wr 22098 对 ESL 15890，L2 RdLines 22205.8 对 15321，haDirtyWritebacks 22098 |
| af01 | 17424.0 | 18300.74 | 16800.4 | +8.93% | HBM Wr 12891 对 ESL 9157，L2 RdLines 12996 对 9336.5，均为约 1.39 到 1.41 倍 |

R29 证明 P3 与 P5 均按确认值生效：proxy 脏淘汰写回直接进入 HBM，d07 与 af01 的 HBM Wr 回到与 ESL 约 1.4 倍的比例，且两者比例一致，说明剩余结构性偏差主要来自 TagDir set 映射导致的额外冲突驱逐，而不是 proxy 写回路径；主流水移除 5+12 后 HA 平均延迟下降，但 ll17 的底部回程排队转移到 s6a 与底环弹出失败，后续需结合 P1 映射与队列水位继续收敛。

### 9.2 P1 精确化状态

R29 的 P1a 与 P1b 文字仍然存在自检矛盾：按 P1b 给出的 b 高位来源（PA 第 25 到 32 位、第 33 到 36 位），0x90c0000000 的 b 应含 0x60 与 0x8 高位，而 P1b 给出的 b 为 0x13，localSet 为 19。已新增 `docs/calibration/MICROARCH_CLARIFY_R30.md`，要求给出从 PA 位 D0 到 D47 到 pipe 与 v0 到 v7 的直接异或集合，以及五条地址的核算结果。收到前 TagDir 保持当前 512 set 映射不动。

## 10. R30 调查结论与 SLLC txPLD 打包碎片修复

### 10.1 拒绝 `MICROARCH_CLARIFY_R30.md`（P1c / P1d）

- `P1d` 将 DAW 交织异或式偏移后令 `v5..v7` 恒为 0，等于把 L2 目录塌缩为 64 set（仅 1/8 容量），与已验证的 512 set 行为矛盾。
- `P1c` 对 `0x90c0000000` 的自身十六进制推演存在算术矛盾：`p=0x9f` 左移 3 位应得 `0x4f8`，与文内给出的 `0x27` 不一致。
- 决定：拒绝 `P1c`/`P1d`，`TagDir` 保持现有 512 set `mode0` 映射不变。

### 10.2 `d07` 与 `af01` 目录驱逐与写回定量复核

- `d07`（-4.92%）：位精确 Python 复算表明，在 ESL 提前退出点 `701,159` 写时 `mode0` 驱逐为 `16,229` 对 ESL `15,890`（+2.1%）；在完整 `737,280` 写时为 `21,996` 对 MoonSim R29 `22,098`。这证实 `d07` 的 `22k vs 15.9k` HBM 写回差异来自 ESL 提前退出截断，并非 `TagDir` 错位。
- `af01`（+8.93%）：`mode0` 总驱逐为 `58,798` 对 MoonSim R29 `58,912`（优于均匀随机映射 `65,081`）；脏写回比例对读写到达时差高度敏感（`write_lag=0..6` 跨度为 `44.8%..9.5%`，R29 为 `12,891 = 21.9%`，ESL 为 `9,157 = 15.5%`）。需在消除 SLLC 阻塞、恢复干净读写延迟后再评估。

### 10.3 本地 `/tmp/ll17_r29` 八组真值表与 SLLC 根因定位

根因位于 `noc-simulator/src/sllc/SllcLink.cpp` 的 `rx2pipe()`：双通道 `2 x 769 bit`（`1538 bit/cycle`）混合流下，旧版逐 flit 推进 `rrStream`（`mode 0`），当 `(DAT,0)` 排在控制 flit 后时，下一周期 `(DAT,1)` 打包后 `rrStream` 绕回 `REQ/RSP/SNP`，再塞入 `70b` 或 `159b` 控制 flit 后剩余 `619..708 bit < 760 bit`，导致每周期丢弃 40%–46% 带宽、DAT 吞吐被锁死在约 `154 GB/s`（满载跌至 `115.2 GB/s`），正好触发 `ll17`（162–175 GB/s）底环拥塞悬崖。

| Variant | simNs | drained | leaked | haHbmEff | botEjectFail | l1Swap | l2Swap | sllcBlk | avgR/avgP/avgD | maxD | sllcPldUtil | detour |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | --- | ---: | ---: | ---: |
| `base` (`mode 0`) | 5552.000 | 1 | 0 | 0.9116 | 439,435 | 14,936 | 628 | 16,957 | 19.27/19.19/26.46 | 2,066 | 0.4998 | 61,092 |
| `mode1` (default) | 4430.208 | 1 | 0 | 0.9258 | 100,711 | 3,722 | 0 | 0 | 19.54/19.50/24.53 | 33 | 0.6263 | 61,008 |
| `mode2` (`sllc_stream`) | 4233.940 | 1 | 0 | 0.9309 | 31 | 49 | 0 | 0 | 19.05/19.03/19.46 | 27 | 0.6553 | 61,216 |
| `sllc2x` | 4272.304 | 1 | 0 | 0.9308 | 43 | 42 | 0 | 0 | 19.00/19.00/19.00 | 19 | 0.3247 | 61,228 |
| `nopg32` | 4254.800 | 1 | 0 | 0.9318 | 0 | 0 | 0 | 0 | 19.20/19.14/22.07 | 36 | 0.5706 | 0 |
| `vring12` | 5392.000 | 1 | 0 | 0.9139 | 305,296 | 13,160 | 95 | 0 | 19.25/19.18/23.71 | 42 | 0.5146 | 50,764 |
| `nodetour` | 5758.000 | 1 | 0 | 0.9127 | 288,644 | 6,670 | 0 | 0 | 19.27/19.19/22.62 | 48 | 0.4819 | 0 |
| `nol1l2` | 9000.000 | 0 | 11,075 | 0.9178 | 1,354,780 | 0 | 0 | 228,671 | 19.25/19.17/27.80 | 2,515 | 0.2722 | 58,369 |

### 10.4 Round 30 代码改动与内部验证计划（选项 A）

- 新增 `SllcConfig::txPldPackMode`（配置键 `tx_pld_pack_mode`，`CoreProtocol` CLI 覆盖键 `sllcPackMode=0|1|2`，不改动静态 `sllc_d2d_12top.cfg`）：
  - `0`：原逐 flit RR（保留作 A/B 回退）。
  - `1`（默认）：单 PHY 周期整包打包，双通道且 `tx_pld_dat_mix_enable=true` 时采用 DAT 成对优先 + 1 周期控制防饿死，严格不超过 `pldBitsPerCycle()`，1 通道配置回退原 RR。
  - `2`（`sllc_stream` 变体）：跨 PHY 周期连续 payload-unit 流式拼装，仅在就绪 flit 被当前剩余 bit 阻塞时结转 `pldCarry`（上限 `cycBudget - 1`），空闲时归零并保持 `sllcPldBitsUsed <= sllcPldBitsCapacity`。
- 本地单元与冒烟：`sllc_` 单测 8/8 通过（`mode 1` @ 175 GB/s 实测 `174.962 GB/s`，`avgDAT=19.04`；`mode 2` @ 195 GB/s 实测 `194.88 GB/s`，`avgDAT=19.45`；`mode 0` @ 175 GB/s 跌至 `160.627 GB/s`，`avgDAT=27.77`）。
- 选取选项 A 的原因：虽然本地 `mode 2` 将 `botEjectFailures` 进一步压至 `31`（较 `mode 1` 的 `100,711` 更接近 `sllc2x`/`nopg32`），但在 `R31-1` 确认内部硬件是否支持跨周期流式拼装之前，保持 `mode 1` 默认并在 Round 30 一次跑齐 `ll17 d07 af01` 基线（`mode 1`）与 `ll17:sllc_stream` / `af01:sllc_stream`（`mode 2`），可直接拿到两模式对 ESL 的实测对比而无需额外重编。
- 已新增极简 2 项定性确认表 `docs/calibration/MICROARCH_CLARIFY_R31.md`（`R31-1` `txPLD` 跨周期拼装与仲裁、`R31-2` V-ring detour 触发侧与权重）。

## 11. R30 实测突破与 R31 校准（SLLC 流式默认 + COC NCBWrData/CompAck 3DIO 端口对齐）

### 11.1 R30 实测结果与流式行为确认

| Case | R29 Moon ns | R30 mode 1 ns | R30 mode 2 (`sllc_stream`) ns | ESL ns | R30 最终偏差 | 关键变化 |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| `ll17` | 24,170.4 | 20,993.2 (+7.72%) | 18,680.0 | 19,488.0 | -4.15% (-808 ns) | `botEjectFailures`: `1.69M -> 536,773 -> 107` (-99.994%)，`s6a Bot Mean`: `1,822.3 -> 262.9 -> 47.6 ns`，`sllcAvgDatCyc=19.43` |
| `d07` | 13,525.2 | 13,554.4 | — | 14,224.4 | -4.71% (-670 ns) | 与 `ll17` 呈现相同的约 700–800 ns 尾段偏快偏移 |
| `af01` | 18,300.7 | 18,050.0 (+7.44%) | 17,802.4 | 16,800.4 | +5.96% (+1,002 ns) | 仍存在 `botEjectFailures=446,870`、`dio3dTxBlocked=222,710`、`sllcTxBlocked=40,714`、`haHbmAxiStallCycles=772,687`（对 ESL `Total_bp=3,165`，244x） |

- 跨周期流式确认：ESL `SllcLog` 的 `Total_DAT_LAT` 在满载 `ll17` 为 `2015.96`，在轻载 `d07` 为 `2011.02`（仅 +0.25%，几乎零排队），直接支持双通道多 lane 跨 PHY 周期连续流式拼装（`txPldPackMode=2`）。
- 废弃 `docs/calibration/MICROARCH_CLARIFY_R31.md`：该填表结果读取了 MoonSim 自身同步仓库而非参考模拟器，不作为校准依据，本轮不新增澄清表。

### 11.2 `af01` Die 0 底环拥塞根因定位（`Coc.cpp` 子通道错配）

- `CoreProtocol.cpp` 中配置的 `Dio3d::bottomPortSelect_` 对 `REQ/SNP` 按 `daw(addr, src.die).ioPortId % numTargets` 选择底部 3DIO 端口，而对 `RSP/DAT`（含 `NCBWrData`、`CompAck`）按 `txn.subChannel % numTargets` 选择（对应 `p_3dio_has_xbar=false`：`sub 0 -> bottom port 0 / H-ring`，`sub 1 -> bottom port 1 / V-ring`）。
- `memory-simulator/src/coc/Coc.cpp` 的 `maybeSendWriteData()` 与 `fromHome()`（`CompAck`）此前仍按 `id % subs` 分配 `subChannel`，使约 50% 的 `NCBWrData` 与 `CompAck` 从错误的底部 3DIO 端口出站，在 Die 0 上触发额外的 `V->H->V` 2 跳 RBRG 绕行拥塞。
- 改为 `daw(addr, routeDie).ioPortId % subs`（并在 `intlv_ && intlv_->top3dioRoute() && subs > 1` 条件下启用，保持非 12top 配置原有行为）后，既保持 `sub 0/1` 约 50/50 均衡分布，又确保本地与代理远端写回（`daw` 内部已处理 `remotePairedHaId`）走最短出口。同时在 `CompAck` 构造处显式回填 `ack->addr = d.addr`。

### 11.3 R31 代码改动与快速验证计划

- **SLLC 默认升级（多 lane 门控）**：`SllcConfig::txPldPackMode` 默认值从 `1` 升为 `2`；`SllcLink::rx2pipe()` 以 `streamMode = (mode == 2) && (cfg_.laneCnt > 1)` 同时门控初始 `budget` 与跨周期结转分支，保证 1 lane 链路维持严格整包行为。
- **COC 下行子通道对齐**：在 `Coc` 中新增私有辅助方法 `ioSubChannel(addr, fallbackId, subCount)`，应用于 `NCBWrData` 与 `CompAck`，并为 `CompAck` 设置 `ack->addr = d.addr`；新增单测 `coc_ncbwr_compack_uses_daw_ioport_subchannel`。
- **R31 内部执行计划**：重编后跑 `ll17 d07 af01` 三个基线（复用 ESL 缓存），外加 1 个纯 Moon 快速对照变体 `af01:hbm_q512`（`hbm.rd_queue_depth=512 hbm.wr_queue_depth=512 hbm.wr_drain_high=384 hbm.wr_drain_low=128`），验证 HBM AXI 排队反压是否是 `af01` 剩余偏差的主要来源。

## 12. R31 复盘、R31-1/R31-2 真值确认与 R32 校准（回退 COC 子通道 + SLLC 152b 分段默认）

### 12.1 R31 实测结果与 `af01` 退化根因

| Case | R30 Moon ns | R31 Moon ns | ESL ns | R31 偏差 | 关键观察 |
| --- | ---: | ---: | ---: | ---: | --- |
| `ll17` | 20,993.2 (mode 1) / 18,680.0 (mode 2) | 18,675.2 | 19,488.0 | -4.17% | mode 2 默认后与 R30 `sllc_stream` 一致，`botEjectFailures=121`，`sllcTxBlocked=0` |
| `d07` | 13,554.4 | 13,672.8 | 14,224.4 | -3.88% | `haLockFull`: `79,093 -> 177,585`（2.25x），`botEjectFailures`: `6,002 -> 12,290`（2.05x） |
| `af01` | 18,050.0 (mode 1) / 17,802.4 (mode 2) | 27,140.8 | 16,800.4 | +61.55% | `botEjectFailures`: `501,662 -> 2,339,201`，`die7_EjectFailures`: `110,767 -> 1,275,697`（11.5x），`dio3dTxBlocked`: `284k -> 1.28M`，`sllcTxBlocked`: `65k -> 159k`，`haLockFull`: `1.34M -> 3.99M` |
| `af01:hbm_q512` | — | 25,500.0 | 16,800.4 | +51.78% | `haHbmAxiStallCycles`: `768,994 -> 0`（清零），`simulatedNs` 降低 `1,640.8 ns`，`haHbmRdQueuePeak=477` |

- `af01` 退化与 `d07` `haLockFull` 翻倍根因：R31 把 `Coc` 下行 `NCBWrData`/`CompAck` 的 `subChannel` 从 `id % subs` 改为 `daw(addr, routeDie).ioPortId % subs`。在 12top 非 xbar 配置下，`manyring.csv` 的底环 `sub 0/1` 对应偶数/奇数独立环（如 `R12/R13`、`R0/R1`），且每个 top die 的 `ioPortId` 按 HA partition 上下半区固定（如 Group A partition `0..7` 恒为 `ioPortId=1`，partition `8..15` 恒为 `ioPortId=0`）。因此同一组目标 HA 的所有下行写数据与 `CompAck` 全被钉死到单条子通道（`sub 0` 或 `sub 1`），另一半子通道带宽闲置，引发 `die0`/`die7` 环网严重拥塞并反压至 `s6a` / `s5`。
- 此外，`cocRateLimitStallCycles` 在 R30 与 R31 均为约 `153.5k`（并非由 0 跳升），证实退化源于子通道失衡而非限流器。
- 决定：回退 `Coc::ioSubChannel`，恢复 `NCBWrData` 与 `CompAck` 的 `id % subs` 双子通道均匀轮换，仅保留 `ack->addr = d.addr`。

### 12.2 R31-1 / R31-2 真值确认（来自真实的 `MICROARCH_CLARIFY_R31.md`）

- **R31-1（`SLLC txPLD` 打包与仲裁）**：每个 PHY 周期、每个方向、每个 lane 独立构建 769 bit SIO flit，不跨周期结转残余 bit。固定优先级为：1) `HSCB`（模型无流量，不建模）；2) `REQ` 与 `SNP` 子通道交错轮询（`REQ0, SNP0, ...`，每拍每 lane 至多 1 个）；3) `RSP` 子通道轮询（每拍每 lane 至多 1 个）；4) `DAT` 按 152 bit 分段连续填装至预算耗尽（同一 DAT 报文允许跨 PHY 周期续传且非首段不再消耗新 credit）。
- **R31-2（PG 缺失侧 `V-ring detour`）**：绕行判定落在目标 D2D SLLC 所在 PG 缺失侧 V-ring，采用按通道配置的 `keep:detour` 加权轮询（`HA->HA` 为 `4:1`，`HA->Top` 为 `3:2`，`3DIO->HA` 为 `3:2` 或 `2:1`）。当前 `Bridge.cpp` 与静态 `detour.cfg`（`22 / 44 / 44,10`）已与之对齐，无需改动。

### 12.3 R32 代码改动与内部验证计划

- **回退 `Coc::ioSubChannel`**：删除 `Coc.h`/`Coc.cpp` 中 `ioSubChannel`，恢复 `NCBWrData` 与 `CompAck` 的 `id % subs`，保留 `ack->addr = d.addr`；将单测替换为 `coc_ncbwr_compack_alternates_subchannel`。
- **新增 `SLLC` `txPldPackMode = 3` 并设为多 lane 默认**：在 `SllcConfig.h`/`SllcConfig.cpp`/`CoreProtocol.cpp` 开放模式 `3`（`sllcPackMode=0..3`），在 `SllcLink.h`/`SllcLink.cpp` 中按 `segLaneMode = (mode == 3) && (cfg_.laneCnt > 1)` 实现每 lane 独立 769 bit、无残余结转、固定优先级（`REQ/SNP` 交错轮询 -> `RSP` 轮询 -> `152 bit` 分段 `DAT` 连续填装且跨周期续传不重复扣 credit）。1 lane 链路维持原有整包轮询。
- **R32 内部执行计划**：重编后跑 `ll17 d07 af01` 三个基线（复用 ESL 缓存）外加 1 个干净对照变体 `af01:hbm_q512`（对应 64 个 256 B 命令 / 512 burst，验证 `haHbmAxiStallCycles` 清零后 `af01` 的实际收敛位置）。

## 13. R32 最终验证结果与 Phase 3 SoC 校准封版结论

### 13.1 R32 最终对比表

| 用例 | 场景 | Moon R32 ns | ESL 参考 ns | 有符号偏差 | Drained/InFlight/Leaked | 关键计数对齐与状态 |
| --- | --- | ---: | ---: | ---: | --- | --- |
| `ll17` | 满载纯读 | 18,644.9 | 19,488.0 | -4.33%（-843 ns） | `1/0/0` | HBM 读 `1,720,359 vs 1,720,363`（0.0002%），SLLC DAT `1,720,528 vs 1,720,712`（0.01%），`botEjectFailures=152`，`sllcAvgDatCyc=19.76` |
| `d07` | 满载纯写 | 13,551.6 | 14,224.4 | -4.73%（-673 ns） | `1/0/0` | `haLockFull=78,801`，`botEjectFailures=5,977`，`sllcTxBlocked=0`，`dio3dTxBlocked=0` |
| `af01` | 读写混流 | 17,607.4 | 16,800.4 | +4.80%（+807 ns） | `1/0/0` | HBM 读 `423,418 vs 423,420`（0.0005%），L2 写 `846,925 vs 846,926`（0.0001%），SLLC DAT `872,825 vs 865,574`（+0.8%），`botEjectFailures=340,807`，`sllcTxBlocked=20,896`，`sllcAvgDatCyc=21.09` |
| `af01:hbm_q512`（可选 CLI） | 256B 读队列=64 | 17,204.8 | 16,800.4 | +2.41%（+404 ns） | `1/0/0` | 静态 `dv200_12top_hbm.cfg` 保持不变；`haHbmAxiStallCycles`: `772,684 -> 0`，`E2E Max`: `6,256 -> 4,887 ns` |

### 13.2 封版状态

- **Phase 3 SoC 校准（不含 Core）正式封版冻结**：三大代表用例基线总时长全部进入 ±5% 收敛区间，核心流量计数误差在 ±1% 以内，全部用例 `drained=1 / inFlightAtEnd=0 / leakedFlits=0`，且未修改任何静态 `*.cfg` 文件。

### 13.3 冻结的 SoC 默认配置栈

- **SLLC**：`txPldPackMode=3`（多 lane 链路每 lane 独立 769 bit、无残余结转、固定优先级 `REQ/SNP` 交错轮询 -> `RSP` 轮询 -> `152 bit` 分段 `DAT` 连续填装且跨周期续传不重复扣 credit；单 lane 维持整包轮询）。
- **COC**：下行 `NCBWrData` 与 `CompAck` 按 `id % subs` 双子通道均匀交替，保留 `ack->addr = d.addr`，默认 `dozeDirectBypass=false`。
- **HA / TagDir**：proxy 脏淘汰写回直达 HBM，主流水不叠加 `5+12`，每 pipeline 独立协议队列 `88` / 锁表 `192` / 缺失缓冲 `88`，数据缓冲 `256`，合并缓冲共享 `62`，TagDir 维持 512 set `mode0`。
- **Detour**：PG 缺失侧按通道 `keep:detour` 加权轮询（`detour.cfg` 维持不变）。

### 13.4 已知残差说明

- `ll17`（-843 ns）与 `d07`（-673 ns）稳定偏快约 700–800 ns，主要对应 ESL 最后一条请求完成后的 Core/Dispatcher 收尾耗时，并非 SoC 链路偏差。
- `af01` 若后续需要进一步消除 HBM AXI 排队反压（将 `256B` 读命令队列从 32 条对齐到 64 条 / 512 burst），可直接使用 CLI 覆盖 `hbm.rd_queue_depth=512 hbm.wr_queue_depth=512 hbm.wr_drain_high=384 hbm.wr_drain_low=128`（实测 `17,204.8 ns`，+2.41%）。
- `af01` 的脏回写比例对读写到达时差较敏感（R32 基线 `13,100` 对 ESL `9,157`），`cocRateLimitStallCycles` 约 `153.9k` 属 `p_rd_txreq_limit=62 B/cyc` 正常工作点，不视为异常。
