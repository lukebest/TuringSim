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
