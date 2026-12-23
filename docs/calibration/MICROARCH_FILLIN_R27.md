# Round 27 微架构待填表（未对齐项收敛用）

> 一句话任务：阅读本文件，根据内部参数、设计文档、现有 ESL 日志与内部 ESL 源码填写所有表格最后一列，优先 P0，不跑新仿真，完成后返回填好的本文件。源码只用于确认行为，答案中不要抄写源码片段、源码文件名、路径、函数名或类名。

## 0. 给内部弱 Agent 的填表说明

任务：只填写每张表最后一列「内部填写」，不要改写问题、外部假设、选项或表格结构。

允许使用的信息源：
1. 内部参数配置文件（例如 HHA、L2Buf、COC、Ring、HBM 的参数文件）。
2. 内部设计文档或已有说明文档。
3. 现有 ESL 日志、已有 REPORT 与 DIFF 报告中的聚合字段。
4. 对现有日志字段做简单求和、求平均或公式换算。
5. 内部 ESL 源码，只读，用于确认实际行为、位映射、阈值与计数口径。若源码与文档冲突，以源码实际行为为准。建议来源列没有写源码时，也可以查源码确认。

严格禁止：
1. 禁止复制、引用或外传任何 ESL 源码片段，禁止填写源码文件名、路径、内部目录树、函数名、类名、变量名。请把源码逻辑翻译成行为、数值、位号或公式后再填写。
2. 禁止填写绝对路径、主机名、用户名。
3. 禁止输出原始日志行、原始 CSV 行或大段日志文本。
4. 禁止使用 ASCII 分号、花括号、双冒号、箭头符号等代码符号。
5. 禁止运行新的 ESL 仿真。若必须新跑仿真才能确认，填写「需实测」。

答案填写规则：
1. 优先填：数字、是/否、从给定选项选一个、或「不一致：实际值」。
2. 若与「外部当前假设」完全一致，填写「一致」即可，不要重复抄写假设。
3. 若源码可确认，直接填确认后的行为与数值。仍不确定的项，填写「未确认」。
4. 若需要简单计算，可在答案中用一句话写出公式，不要写代码。
5. 先填 P0，再填 P1。时间有限时，优先完成文末列出的「最小必填集」。
6. 填完后自查：全文无 ASCII 分号、无绝对路径、无源码扩展名、无源码片段、无代码符号。

## 1. 剩余偏差与表格对应关系

| 剩余偏差 | R25 现象 | 优先填写的表 |
| --- | --- | --- |
| d07 与 af01 结构性写回偏高 | d07 HBM Wr 22098 对 ESL 15890，L2 RdLines 22246.8 对 15321，每 L2 写行脏写回约 1.32 倍 | B 表，A1 到 A4，A7 |
| af01 与 d07 的 L2 读行数偏高 | af01 L2 RdLines 13029.5 对 9336.5，HBM Wr 12920 对 9157 | B 表，A1 到 A4 |
| ll17 HA 入向排队 | haRxFull 1562092，haPqFull 1359781，haAvgReadLatency 835.4ns 对 haHbmAvgReadLatency 108.8ns | C 表，A5 到 A7 |
| ll17 底环弹出失败与尾延迟 | botEjectFailures 981491，botL1SwapEntries 35188，s6a P99 约 4878ns | D1 到 D5，A8 |
| COC 合并与旁路口径 | ESL coalesce_fail 3505072 对 Moon 52701，ESL rsc_cnfl_bypass 1441578 对 Moon cocReschedules 126575 | A5，A6，D6 到 D10 |
| 指标口径不一致风险 | 多组计数可能不是同一单位或同一触发口径 | A 表 |

## 2. 已对齐基线核对（S1）

以下基线来自已完成的静态配置审计，请核对是否与内部一致。

| 项目 | 外部当前基线 |
| --- | --- |
| 拓扑规模 | 188 HHA（94 每 bottom die），376 DMC，96 COC，96 条 3DIO，28 条 D2D SLLC |
| 时钟 | top 2.5GHz，bottom 1.8GHz，HHA 1.8GHz，DMC 1.6GHz |
| L2 行与 sector | 256B 行，4 个 64B sector |
| HHA 流水与队列 | 2 条 pipeline，protocol queue 88，data buffer 256，merge buffer 62 |
| L2 目录基础参数 | p_l2_cnt_per_hha=3，p_dirSetCntPerL2=512，p_l2CacheTagWayCnt=10 |
| COC 基础参数 | 96 实例，4 条 local pipe，schedule buffer 32，lock table 96，tx req buf 8 |
| HBM 基础参数 | 376 通道，每通道 38.4GB/s，256B 访问粒度 |

| ID | 优先级 | 问题 | 允许答案 | 建议来源 | 内部填写 |
| --- | --- | --- | --- | --- | --- |
| S1 | P0 | 以上基线是否全部一致？ | 一致 / 不一致：列出项目与实际值 | 内部参数配置与设计文档 |  |

## 3. A 表：计数口径与日志可得性

| ID | 优先级 | 问题与外部当前假设 | 允许答案 | 建议来源 | 内部填写 |
| --- | --- | --- | --- | --- | --- |
| A1 | P0 | ESL 的 L2 WrLines 使用哪个字段、如何换算？外部假设：Total_Rx_ha_dat_cnt 除以 8，单位 256B 行。 | 字段名 + 换算 + 单位 | 现有 L2Log 聚合字段 |  |
| A2 | P0 | ESL 的 L2 RdLines 使用哪些字段，是否包含读命中数据与驱逐读数据？外部假设：(Total_Tx_ha_dat_cnt + Total_Tx_noc_dat_cnt) 除以 8。 | 公式 + 包含项 | 现有 L2Log 聚合字段 |  |
| A3 | P0 | ESL 的 HBM 写计数应使用哪个字段、单位是什么？d07 中 Total_Gbuf_write=15890 而 Total_write_cnt=111230，两者关系是什么？外部假设：使用 Total_Gbuf_write，单位 256B 命令。 | 字段名 + 单位 + 两者关系 | 现有 HBMCLog 聚合字段 |  |
| A4 | P0 | ESL 的 SLLC DAT 计数使用 Cycle_DAT_Flit 还是 DAT_Flit，两者是什么关系？外部假设：Cycle_DAT_Flit，按周期计，2 lane 合并为 1。 | 字段名 + 关系 | 现有 SllcLog 聚合字段 |  |
| A5 | P0 | coalesce_succ 与 coalesce_fail 的计数单位和触发条件是什么？外部假设：请求数，与 Moon 的 cocCoalesceSucc 和 cocCoalesceFail 一一对应。 | 两项各写 单位 + 触发条件 | 现有 CoalesceLog 字段与报告 |  |
| A6 | P0 | rsc_cnfl_bypass、doze_bypass、hint_bypass、full 的计数单位和触发条件分别是什么？外部假设：均为请求数，rsc_cnfl_bypass 对应重调度。 | 四项各写 单位 + 触发条件 | 现有 CoalesceLog 字段与报告 |  |
| A7 | P0 | 现有 ESL 日志或缓存中是否有 HHA 聚合计数，包括 evict clean、evict dirty、dirty writeback、tag hit 与 miss、读写延迟、队列满？若有，请填字段与 ll17、d07、af01 的数值，若无填「无」。 | 有：字段与数值 / 无 | 现有 HALog 与已有报告 |  |
| A8 | P0 | 现有 ESL 日志或缓存中是否有 RingPerf 的 UPOutFail、DNOutFail、UPL1Swap、UPL2Swap？若有，请填 ll17 的 die0 与 die7 合计，若无填「无」。 | 有：数值 / 无 | 现有 RingLog 的 perf 字段 |  |
| A9 | P1 | HHA 日志的 current time 与 HHA 内部延迟单位是否为 1.8GHz 周期？DMC 与 HBM 的 1.6GHz 换算是否与外部一致？外部假设：是。 | 一致 / 不一致：实际值 | 内部文档与日志 |  |

## 4. B 表：L2、TagDir、Proxy 与写回

| ID | 优先级 | 问题与外部当前假设 | 允许答案 | 建议来源 | 内部填写 |
| --- | --- | --- | --- | --- | --- |
| B1 | P0 | 每 HHA 有效 L2 容量是多少字节，总 set 数是 512 还是 3×512=1536，每 slice 多少 set？外部文档写 3 slice × 512 set × 10 way × 256B = 3932160B，但外部模拟器当前默认只建模 512 global set × 10 way = 1310720B，请以内部实际为准。 | 容量字节数 + 总 set 数 + 每 slice set 数 | 内部 HHA 参数与设计文档 |  |
| B2 | P0 | p_dir_global_set_en 的实际值与语义是什么？外部假设：true 表示 3 个 slice 共享 512 个全局 set。 | 值 + 语义：共享 / 每 slice 独立 | 内部 HHA 参数 |  |
| B3 | P0 | 地址如何选择 3 个 L2 slice 之一？外部假设：slice = globalSet % 3。 | 公式或位号 | 内部设计文档 |  |
| B4 | P0 | 地址到 set 的精确映射是什么？外部假设：高位替换后右移 8，取 8 位做 XOR，bit0^8^16、bit1^9^17、bit2^10^18、bit3^11^19、bit4^12、bit5^13、bit6^14、bit7^15，再 localSet×2+pipeId。 | 一致 / 不一致：实际参与位与公式 | 内部设计文档或内部 ESL 源码 |  |
| B5 | P0 | 地址高位替换（MSD mode 4）是否实际启用？若启用，哪些地址位被剔除或替换，替换来源位是什么，是否依赖 37/35/35 窗口？外部假设：启用，去掉 pipe 位并做高位替换，具体位待确认。 | 启用 / 未启用 + 位号说明 | 内部设计文档或内部 ESL 源码 |  |
| B6 | P0 | 每个 set 的替换策略是否为严格 LRU 10 way？读命中、写命中、填充、部分填充是否都更新 LRU？是否优先使用 invalid way？clean 与 dirty victim 是否有优先级？外部假设：严格 LRU，优先 invalid way，clean 与 dirty 无优先级。 | 逐项 是 / 否 + 差异说明 | 内部 HHA 参数与文档 |  |
| B7 | P0 | 写 miss 时，整行 256B 写、128B 写、64B sector 写是否分配 L2？是否从 HBM 读取缺失 sector？外部假设：均分配，不读 HBM，只标记写入 sector。 | 三种尺寸分别写 分配 / 不分配 + 读 HBM / 不读 HBM | 内部设计文档 |  |
| B8 | P0 | 同一 256B line 的多个 64B 写是否在 HHA 或 L2 合并？victim dirty 时写回脏 sector 数×64B 还是固定 256B？外部假设：不扩展合并，写回仅脏 sector。 | 是否合并 + 写回粒度 | 内部设计文档 |  |
| B9 | P0 | dirty victim 写回是否立即发起并阻塞后续分配？写回是否与后续请求并发？外部假设：立即发起，读 L2Buf 后发 DMC，不阻塞其他请求。 | 立即 / 延迟 + 是否阻塞 + 并发说明 | 内部设计文档 |  |
| B10 | P0 | 内部是否存在本地 Proxy HA 的 L2 缓存？对应配置键与实际值是什么？远端读与远端写是否在本地 Proxy L2 分配？容量与替换是否与 Home L2 相同？外部假设：存在且开启，远端读写均分配，容量相同。 | 存在 / 不存在 + 配置键与值 + 分配规则 + 容量关系 | 内部 HHA 参数与文档或内部 ESL 源码 |  |
| B11 | P0 | Proxy L2 驱逐 dirty 行时是否向 remote home 发 WriteBackFull？remote home 收到后写入自身 L2 还是直接写 HBM？外部假设：发 WriteBackFull，remote home 直接写 HBM，不分配自身 L2。 | 是 / 否 + remote 处理方式 | 内部设计文档或内部 ESL 源码 |  |
| B12 | P0 | 远端写请求在 remote home 是否分配 L2，还是只在 Proxy L2 分配？外部假设：只在 Proxy L2 分配，remote home 只接收 WriteBackFull 并写 HBM。 | Proxy / Remote / 两者 + 说明 | 内部设计文档或内部 ESL 源码 |  |
| B13 | P1 | ESL 的 L2 tag hit 与 miss 是否区分读和写？写命中按整行还是按 sector？部分命中如何计数？外部假设：读写合计，写按整行命中。 | 是否区分 + 命中粒度 + 部分命中规则 | 内部日志字段说明 |  |
| B14 | P1 | l2_alloc_on_read_miss、p_force_hit_l2_en、p_mata_to_l2_interleave_strategy、p_proxy_l2_cache_en 的实际值分别是什么？外部假设：1、0、0、1。 | 四个键的值 | 内部 HHA 参数 |  |

## 5. C 表：HHA 入向、队列、流水与调度

| ID | 优先级 | 问题与外部当前假设 | 允许答案 | 建议来源 | 内部填写 |
| --- | --- | --- | --- | --- | --- |
| C1 | P0 | p_ingress_queue_num 的语义与内部实际值是什么？是队列数量还是每周期搬运条数？若有多个队列，如何划分？外部假设：每周期从 ingress 搬到 protocol queue 的条数，值 1。 | 语义 + 值 + 划分方式 | 内部 HHA 参数与文档 |  |
| C2 | P0 | p_ingress_buf_depth=31、p_protocol_que_depth=88、p_miss_buf_capacity=88、p_lock_table_capacity=192、p_datbuf_size=256、p_merge_buffer_capacity=62 分别是每 HHA 共享还是每 pipeline 独立？外部假设：均每 HHA 共享。 | 六项逐项写 共享 / 每 pipe | 内部 HHA 参数与文档 |  |
| C3 | P0 | protocolq_0 是否有 subPq_0=88 与 subPq_1=16 两个子队列？各自服务什么类型，仲裁顺序是什么？外部假设：只有 88 深度单队列，未建模 subPq_1=16。 | 是 / 否 + 服务类型 + 仲裁顺序 | 内部文档与日志直方图或内部 ESL 源码 |  |
| C4 | P0 | ESL 的 lock table 有效容量是 192 还是 128？是否包含 proxy 请求独立池？ltab_0 直方图 0 到 192 是否表示单 HHA 总容量？外部假设：有效 128，proxy 独立池，总容量 192。 | 容量 + 是否独立池 + 直方图含义 | 内部参数与内部 ESL 源码 |  |
| C5 | P0 | 2 条 pipeline 是按地址固定分配还是动态或轮询？每条 pipeline 每周期处理几条？pipelineDepth=5 与 pipeline2_delay=12 是串联 17 周期还是其他组合？外部假设：按地址固定，每周期 1 条，串联 17 周期。 | 分配方式 + 吞吐 + 延迟组合 | 内部文档 |  |
| C6 | P0 | 本地请求与 D2D 或 proxy 请求进入 protocol queue 的仲裁规则是什么？严格 D2D 优先、轮询还是按到达顺序？队列内部是 FIFO 吗？外部假设：严格 D2D 优先，FIFO。 | 仲裁规则 + 是否 FIFO | 内部文档 |  |
| C7 | P0 | haRxFull 与 haPqFull 分别在哪类资源满时计数？是每周期计数还是每次拒绝计数？外部假设：每次拒绝计数，分别对应 ingress 满和 protocol queue 满。 | 触发资源 + 计数单位 | 内部日志字段说明 |  |
| C8 | P1 | 读 miss、写、proxy 请求分别何时占用 lock table、miss buffer、data buffer、merge buffer？proxy 与 local 是否共用这些池？外部假设：读 miss 占 lock 与 miss 与 data，写占 lock 与 merge，proxy 与 local 共用。 | 逐项写 占用与释放 + 是否共用 | 内部文档 |  |
| C9 | P1 | ESL 是否统计 HHA 读延迟？若有，从哪个事件到哪个事件，字段名是什么？外部假设：从请求到达 HHA 到 CompData 发出。 | 有：定义与字段 / 无 | 内部日志字段说明 |  |
| C10 | P1 | tag_latency 实际值是 0 还是 2？读路径和写路径是否都计入？L2Buf 访问延迟是否按 12+3=15 周期叠加？外部假设：tag_latency=0，已吸收到 pipeline，读写路径一致，L2 延迟 15 周期。 | 值 + 读写是否一致 + L2 延迟 | 内部参数与文档 |  |
| C11 | P1 | 若现有 HALog 可给出 ll17 的读延迟分解，包括入口等待、pipeline、L2Buf、DMC、返回，请填各项均值，若无可填「无」。 | 数值 / 无 | 现有 HALog 或已有报告 |  |

## 6. D 表：Ring、NI 与 COC

| ID | 优先级 | 问题与外部当前假设 | 允许答案 | 建议来源 | 内部填写 |
| --- | --- | --- | --- | --- | --- |
| D1 | P0 | REQ、SNP、RSP、DAT 每跳周期数分别是多少？跨环（RBRG）额外代价是多少？外部假设：REQ 1.83 到 2.25，RSP 与 DAT 约 3.10 到 3.45，跨环约 7 拍。 | 四通道每跳周期 + 跨环拍数 | 内部文档与已有单包实测或内部 ESL 源码 |  |
| D2 | P0 | HA、3DIO、COC、SLLC 端口的 shareBufferDepth 与 outputBufferDepth 实际值是否与 port 配置一致？弹出失败主要受哪个 buffer 限制？外部假设：与配置一致，主要受共享 output buffer 与设备 credit 限制。 | 一致 / 不一致 + 关键深度 + 限制来源 | 内部 Ring 参数与文档或内部 ESL 源码 |  |
| D3 | P0 | ejectFailedTimes 与 UPOutFail、DNOutFail 是否同义？L1 swap 与 L2 swap 的触发阈值或条件是什么？外部假设：同义，L1 swap 输出槽低于阈值触发，L2 swap 由失败窗口触发。 | 是否同义 + 触发条件或阈值 | 内部 Ring 文档与日志字段或内部 ESL 源码 |  |
| D4 | P1 | 每 CS 每方向每周期是否最多注入 1 个 flit？本地注入与过境 flit 冲突时谁优先？是否允许同时向 CC 与 CW 注入？外部假设：最多 1 个，过境优先，允许分别注入。 | 逐项 是 / 否 + 优先级 | 内部 Ring 文档 |  |
| D5 | P1 | V-ring detour 的 keep 与 detour 权重、初始相位是否固定？detour 配置中的百分比是否与外部一致？外部假设：权重固定，初始相位固定，百分比一致。 | 一致 / 不一致 + 权重与相位 | 内部 Ring 参数与文档 |  |
| D6 | P0 | COC 是否允许同 line 不同 sector 的写扩展合并？对应开关实际开还是关？合并表 10 条是每 COC、每 port 还是每 pipe？外部假设：关闭扩展合并，10 条每 COC。 | 开 / 关 + 作用域 | 内部 COC 参数与文档或内部 ESL 源码 |  |
| D7 | P0 | p_lock_table_capacity=96、p_schedule_buffer_size=32、p_tx_req_buf_capacity=8、p_bypass_fifo_size=2 是每 COC 共享还是每 pipe 或每端口独立？外部假设：均每 COC 共享。 | 四项逐项写 共享 / 每 pipe / 每端口 | 内部 COC 参数与文档或内部 ESL 源码 |  |
| D8 | P0 | doze_bypass 与 hint_bypass 分别是什么条件触发？rsc_cnfl_bypass 与 full 分别对应锁表冲突、调度缓冲满还是其他？外部假设：doze 为锁表满直通，hint 为调度缓冲满旁路，rsc_cnfl 为冲突重调度，full 为缓冲满。 | 四项各写触发条件 | 内部 COC 文档与日志字段或内部 ESL 源码 |  |
| D9 | P1 | 锁表冲突或调度缓冲满时请求是退回调度缓冲、进冲突缓冲还是旁路 FIFO？超时阈值 40000、10000、64×4 是否启用？外部假设：退回调度缓冲或旁路，超时未建模。 | 去向 + 超时是否启用 | 内部 COC 文档 |  |
| D10 | P1 | rd_txreq_limit 的 62B/cycle 与阈值 4096 是按每 COC、每 ring port 还是每子通道计？是否还有 txdat limit？外部假设：每 COC IO 口读请求统一计，txdat limit 关闭。 | 作用域 + 是否有 txdat limit | 内部 COC 参数与文档 |  |

## 7. 最小必填集与返回检查

若时间有限，至少完成以下 P0 项：
A1 到 A7，B1 到 B5，B10 到 B12，C1 到 C4，D1 到 D3。

返回前请检查：
1. 每行最后一列都已填写，没有空白。
2. 全文没有 ASCII 分号、花括号、双冒号、箭头符号。
3. 全文没有绝对路径、用户名、主机名、源码文件名、函数名、类名、源码片段。
4. 没有粘贴原始日志行或原始 CSV 行。
5. 不确定的项明确写「未确认」或「需实测」，不要猜测。
