# 11 设计决策、待确认项与旧文档修正

> 本文记录文档集的**决策基线**（D）、**待确认项**（O）以及相对归档旧文档的**修正表**。
> 实现时以 D 为准；遇到 O 先按本文“当前口径”实现，拿到 ESL 实测后再更新。

## 1. 设计决策（D）

| ID | 决策 | 理由/依据 |
| --- | --- | --- |
| D1 | **唯一硬件基线 = `export_dv200_12top_2bot`** | 唯一跑通全芯片 af01 的工程（43120 cycles）；6top 不可运行 |
| D2 | 保真度分层：Ring/NoC、COC、3DIO/SLLC **周期精确**；AIC、HHA/L2Buf、HBM **功能级 + 固定延迟/带宽** | 用户目标：core 与 buffer/HBM 不做 cycle-accurate、不做 opcode 级 |
| D3 | HHA = **188**（94/bottom），DMC = **376**（×2）；bottom ring 的 96 个 HA port 不改变设备数 | `daw.cfg devCnt=188`；`HALog` 376 份；`L2Log` 378 份；容量自洽 |
| D4 | COC = **96**（8/top die），不是 16 | `SoC.cpp:169-176`；`CoalesceLog` 96 份；16 是 ring port 数 |
| D5 | 3DIO = **96 条链路**（48/bottom，8/top），RSP/DAT 2 子通道 = 128 B/flit；SLLC D2D = **28 条**（配置仅列 die0→die7，按双向物理链路实现），D2U = **0 条有效**（20 条配置指向未实例化 IO die） | `daw.cfg` 链路表；`3DioLog` 96 份；`soc_md.cfg` 无 IO die |
| D6 | HBM = **38.4 GB/s/pseudo-channel**，总 14.44 TB/s；DMC 接口 51.2 GB/s 不是 DRAM 有效带宽 | 32 bit × BL8 / 0.834 ns；`48BA_zhuque_hbm3_9600M.ini`；`01` A2 |
| D7 | 不实现 snoop/目录一致性；数据面只需 `ReadNoSnp` / `WriteNoSnp`（af01 占 ≥99%） | `p_device_attr_en=false`；COC 日志 `READ_NO_SNP`/`WRITE_NO_SNP_FULL` |
| D8 | AIC 不执行 ISA/opcode/`.bin`；block 级流量模型，af01 标定 `issue_interval=1` AIC cycle、`overhead=0`，节拍由 AIC 端口限速（`devport AIC 1.5 1 2`：写 1 flit/拍、读 2 flit/拍）给出 | 旧的 3528 × (读 4 + 写 2) = 21,168 AIC cycles 对应读返回按 2 flit 计费时的 48 GB/s/port；现在每口读返回 2 flit/拍（192 GB/s），写仍是 1 flit/拍（96 GB/s）。7056×3+1932 = 23,100 是更早、端口未限速时的等效标定（`07` §3.3） |
| D9 | L2Buf 为 bufferless 模式：HHA↔L2Buf **4 条 direct-link**（port1/2 读，3/4 写/SNP/DAT） | `l2_bufferless_en=true`；`TL2Config.cpp:59-70`；`SoC.cpp:1116-1122` |
| D10 | HHA tag/L2 set 采用“功能等价 + 可标定”hash；L2Buf bank 采用 bit-exact 公式 | L2 命中率 0.018%，set 细节对总量影响小；bank 公式已从 `peekAddrBank` 提取 |
| D11 | 文档只保留中文；旧 6top 文档与 `en/` 归档，不再维护 | 用户选择“Chinese only”“archive legacy” |
| D12 | 不重建缺失工具（`tools/dv200_intlv`、`noc_hook`、`noc_trace`、`microbench_all`） | 仓库中不存在；验证改用配置/公式/日志分布 |
| D13 | 时间单位 ps；每时钟域独立 tick，跨域“源域发送 + 目标域延迟” | 避免浮点累计误差；与 ESL 两阶段语义对齐 |
| D14 | 配置解析失败即启动报错，不静默取默认值 | 防止 12top 数值被 6top 默认覆盖 |
| D15 | 不修改 `esl/MODEL`、`export_*` 的任何代码/配置；只写文档 | 用户约束 |
| D16 | **V-detour 触发口径**：当跨 die 流量的目标 D2D SLLC 端口在其 `portIdGroup` 中存在 PG（未连接）伙伴时（12top 中 die0 为 `0x00/08/10/18`，die7 为 `0x04/0c/14/1c`，由未连接端口掩码 `disabledD2dMask_` 自动推导），按 `detour.cfg` 的 `d2d_sllc_pg_detour_{ha2ha,ha2top,3dio}_pct` 做每通道 WRR，命中时走相邻 V-ring 的 H-ring 8/9（去程）与 11/10（返程）绕行路由；跨 die 状态通过 `Transaction::vringDetour` 传递，返程在目标可达时按 `vring_detour_3dio_map` 映射 | 对齐 ESL `TMultiRing::generateVringDetourRouter` 与 `bottom_daw.cfg:426-456`；不将非绕行流误导入 H8-H11，也不把绑定到单一 3DIO 的 COC IO 端口改道至不可达链路 |
| D17 | **仿真时间单位改为 ps**（`kPsPerNs=1000`，`periodFromGHz = llround(1000/GHz)`，`ClockDomain::ghz() = 1000/period`） | 对齐 `02` §3.1 与 D13；2.5/1.6 GHz 精确为 400/625 ps，2.8/1.8/1.5/2.2/1.4 GHz 取整为 357/556/667/455/714 ps（最大误差 ≤0.1%，在 `10` 门槛内；历史 trace 对齐实验可能出现 ≤0.1% 漂移，属预期） |
| D18 | **Ring NI 自适应流控默认关闭（双闸门）**：按 `13_ring_ni_flow_control.md` 实现单环六步闭环（Phase 0–3：统计、窗口整数平均与 65/64 错相、主 `>=`/merge `>` 阈值与 8×15 等级表、独立旁路反向传播与回绕、水位奖惩与总速率钳位、浮点令牌桶）；由 `Mechanisms::niFlowCtrl=false`（`mechanisms all` 不开启，保留 `flowCtrl` 别名）与 ring 配置 `flowCtrl_En false` 双重门控，关闭态入口直接旁路；`§15` #1/#20 的 `fail_no_fc` 归属偏差通过 `legacyFailAttribution` 默认复刻参考行为、可选关闭 | 对齐 12top 基线（`13` §1.2 默认关闭，实测 af01 半芯片 `statistics_*` 零差异）；启用需显式 `all,niFlowCtrl` 且配置 `flowCtrl_En true`；全局 `FlowControlUnit`（Phase 4）仍关闭不实现 |

## 2. 待确认项（O）

| ID | 问题 | 当前口径 | 影响/下一步 |
| --- | --- | --- | --- |
| O1 | af01 的 18 个 `input_para_array` 只有第 1 个是全地址，其余是 `0x0/0x100/...` 偏移；`para_offset` 与 `hbm_para_offset_en=1` 的实际基址/步进 | 按 `AF01_L2_REPORT` 的有效数据流：输入 `0x90c0000000`，每 block 跨度 `0x1b9000`，读 903168 B | 影响 AIC 地址生成；需按 kernel/task 下发逻辑核对 |
| O2 | bottom ring 96 HA port vs 188 HHA（94/die）；DAW `G_L2`/`HHA_MAP_L2` 也是 94+94；port 表含 `0x702xx` 远端 | 设备数 188，ring port 96；按 DAW port 表查，不假设连续 | 可能有个别 port 未被设备使用；验收检查覆盖 |
| O3 | `parameter_base/msd.cfg` 的来源（旧文档称“本地改动”） | 先按文件值：3 窗口、376 way、sizeMsb 37/35/35 | 若与芯片原始配置不符，需替换并重跑地址自检 |
| O4 | af01 正常 43120 cycles vs trace run 40880 cycles | 以 43120 为主基线；40880 标为“历史参考、当前不可复现” | hook 缺失，无法复核 40880 |
| O5 | top `daw.cfg` 的 AIC 地址窗口只有 14 个（port 0x1-0xe），`manyring.csv` 有 20 个 CA port | 流量模型用 20 个 port；地址窗口不参与 AIC 选核 | 影响 AIC→COC 的地址归属；需确认 0x0/0xf-0x13 的窗口 |
| O6 | COC 同 line 不同 sector 的写是否扩展合并 | 默认关闭 `coalesce_wr_sector_extend_en`；只做完全匹配/子集合并 | 与 RTL 对照后再开；影响写合并率 |
| O7 | HHA `getPipeRamAddr`/`getDirSet` 的精确 pipe 位剔除（PG 配置、`m_pgRmBankCnt` 分支） | `09` §6.1 的 8 位 XOR 近似；af01 命中率目标 ±0.05pp | 若命中率偏差大，按 `hha_common.cpp:4171-4400` 复刻 |
| O8 | D2U 16 port/bottom、10 条连线/bottom（共 20 条）指向 die14/15，但 IO die 未实例化 | 不实现 D2U 数据面；保留空桩/计数 | 若启用 IO die，需补 D2U 链路与 SLLC 配置 |
| O9 | 3DIO 是否严格 store-and-forward；`p_dat_flit_merge_enable=false` 的边界 | 按 store-and-forward（整事务入 RX 再转发） | 若 ESL 显示 cut-through，延迟差 1 个 pipe 深度 |
| O10 | HBM 刷新/TDM 的等效带宽折损 | 默认 `refresh_overhead_ratio=0`；可选 0.03 | 若 ESL 平均带宽低 3%-7%，再打开 |
| O11 | AIC `issue_interval` / `overhead` 是否适用于 af01 以外的 workload | 作为 af01 标定值：按 `BANDWIDTH_SPEC` 对齐带宽（COC 每 ring port 320 GB/s、L2 230.4、DMC 38.4、AIC 端口 O17/O18）后取 1/0，D2D SLLC 按 2 lane 建模后半芯片 af01 为 40,666 SoC cyc（−5.7%），HBM 读 3.73 TB/s（+6.0%）；SLLC 1 lane 时为 45,160（+4.7%）。演变：旧值 3/1932 为 47,935（+11.2%）；仅改 COC 每 port DAT 后 50,007（+16.0%，读返回更集中，核写平均延迟 36.5→61.4 ns）；再加 AIC 端口限速仍用 3/1932 为 49,651（+15.2%） | 不影响功能正确性，只影响完成时间；其他 workload 需重新标定 |
| O12 | 功能级 L2 set hash 对 af01 写回量（9227）的敏感度 | 先按 `09` §6.1；实测全芯片 af01 `TagDir` 产生 1,118 次脏写回（2,316 次驱逐，vs 目标 9,227，-87.9%），因 stride=512 B 仅访问偶数行且 `deinterleaveAddr` 分布较均匀 | 若需对齐写回量至 ±2%，需按 `hha_common.cpp:4171-4400` 实现 bit-exact `getDirSet` |
| O13 | D2U 端口数：底 die 导出 `manyring.csv` 仅含 10 个 `D2U_SLLC` 端口（`0x20..0x29`），规范 `01` 为 16 个 | 保持导出的 10 个端口；`test_spec_12top` 与 `spec_check.py` 显式报告与规范 16 的已知差异 | 若后续实例化 IO die 并补齐导出表，再扩展至 16 端口 |
| O14 | Ring Push 机制（`pushEn` 等键）缺乏完整参考实现 | 继续在配置加载期报错拒绝（`test_mechanisms` 回归验证），不静默忽略 | 拿到 ESL Push 参考后再评估实现 |
| O15 | COC 超时/重试机制（40000 / 10000 / 64×4 计数与重试窗口）当前未建模 | `dv200_12top_coc.cfg` 显式列出其余已支持键（含 `p_top_use_snp_channel_for_req=1`、`p_strict_order_en=1`、`p_tx_req_buf_capacity=8`、`p_tx_req_buffer_size=28`），超时/重试记为已知缺口 | 正常 af01 负载下不触发超时；故障/压测场景如需验证再补建 |
| O16 | ESL trace 实测配置（32 SLLC × 128 B DAT、底 die `NCBWrData` 128 B、跨 half HHA proxy）与规范基线（28 SLLC × 64 B DAT、底 die 64 B、`haProxy=off`）并存 | 两套配置并存：`data/dv200_2bot/system_188ha.cfg` + `experiments/dv200_af01_trace/` 保持不动用于 trace 对齐；`data/dv200_12top/` + `experiments/dv200_12top_af01_spec/` 按规范基线建模。规范基线 SLLC 按 2 lane × 769 bit（346.05 GB/s/方向，DAT 2 × 760 bit/周期 = 有效载荷 128 B/周期）建模，28 条单向 DAT 上限 6.45 TB/s（ESL 实测峰值 6.35 TB/s）。全芯片 af01 实测 51,293 SoC cyc（+19.0%；18.32 μs，HBM 读 5.92 TB/s；HBM 读 423,360、均值延迟 66.20 ns、每通道 1,126、L2 命中率 0.00% 均通过）。SLLC 不再是带宽瓶颈（PLD 利用率 49%，REQ/RSP/SNP 传输 ≈19 拍），DAT 最长传输 1,200 拍、`sllcTxBlockedCycles` 82,436 来自收端底 die ring 反压。演变：1 lane 时 80,552（O11 重新标定前）→ 77,260（重新标定后）→ 2 lane 51,293 | 剩余偏差在 SLLC 之后的底 die（NCBWrData 64 B 拥塞、跨 half 汇聚）；需与 ESL 侧确认底 die NCBWrData 宽度口径 |

| O17 | AIC CA port 的时钟口径：1.5 GHz，每口 DAT 为 2 个读子通道 + 1 个写子通道 | **已实现**：`system.cfg: devport AIC 1.5 1 2`（写 flit/拍、读 flit/拍）。AIC bridge 只在 1.5 GHz 端口拍收发。写数据每口 1 flit/拍（96 GB/s，一核 2 口为 2 flit/拍）；读返回每口 2 flit/拍（192 GB/s，一核 2 口为 4 flit/拍） | `spec_12top_aic_port_bandwidth` |
| O18 | AIC 读返回是否仍按「64 B 计 2 flit」把有效读带宽打成 48 GB/s/port | **不再加倍**。读返回按 2 个读子通道各 1 flit/拍接收，CompData 每 flit 扣 1 个读额度 | 与 O17 同一条 `devport` |
| O19 | L2Buffer 读/写口径：`06` §4.1 旧算法取 bank 侧 170.7 B/cycle（307 GB/s），`BANDWIDTH_SPEC` §9 取 direct-link 侧 128 B/cycle（230.4 GB/s） | 按 `BANDWIDTH_SPEC` §9：bufferless 模式每条 direct-link 只用 DAT 子通道 0，读/写各 230.4 GB/s，bank 阵列 307.2 GB/s 只限制读写混合 | af01 下单 HHA 实际约 37 GB/s，两种口径都不是瓶颈；若 ESL L2Log 显示单向超过 230.4 GB/s，需改回 `dat_sub_port_en=1` |

## 3. 旧文档修正表

| 旧说法 | 正确值 | 依据 |
| --- | --- | --- |
| 每 die 16 个 COC | **8 个 COC**（16 是 ring port 数） | `SoC.cpp:169-176`；COC 日志 |
| HHA 192（96/die） | **188（94/die）** | `daw.cfg:41`；日志/容量 |
| L2 容量 3.84 MB/HA | **3,932,160 B/HA = 3.75 MiB**；188 个共 705 MiB | `hha.conf:367-369` 的 512×10×256×3；3.84 是旧文档单位混用 |
| 每 top die 20 个 AI Core | **10 个 AIC**（20 个 CA port，2 port/核） | `TopologyAndIDMap.cfg:85,89`；`port_cnt_per_aic=2` |
| HBM 307.2 GB/s/通道 | **38.4 GB/s/通道**（256 bit 是 DMC 接口，不是 DRAM 通道） | `48BA_...ini`；`hbm_dmc_clk=1.6` |
| `dmc_model=stub` 按 `p_dmcDatBusWidthInBit × dmc_frequency` = 51.2 GB/s 发数据 | **38.4 GB/s**（`burstBytes/tDFI`，与 HBM 模型同一引脚速率） | D6；`BANDWIDTH_SPEC` §8.3 |
| HBM 总带宽 115 TB/s | **14.44 TB/s** | 376 × 38.4 |
| MSD 所有窗口 `sizeMsb=34` | **37/35/35**（逐窗口） | `TMsd.cpp:130-144` |
| 6top_1bot 是基线 | **12top_2bot 是唯一基线**；6top 不可运行 | 用户要求；`11` 旧文 |
| L2Buf 用 `parameter_base/L2Buf.csv` | 用 **`parameter_AI_bottom/L2Buf.csv`** | `SoC.cpp:595` |
| 3DIO 64 B/flit | **128 B/flit**（RSP/DAT 2×64 B） | `3Dio.cfg:44`；`3Dio.cpp:230-245` |
| SLLC 端到端 17 PHY 周期 | **19**（12top：cross 8+sync 3，sioe 1+sync 3，另计入队/解包/发送；见 `05` §3.3） | `sllc_d2d_common.toml:80-97` |
| D2U 有 16 条有效链路 | **0 条有效**（20 条配置连线指向未实例化的 die14/15） | `soc_md.cfg number_of_die=14` |
| D2D 配置为双向 56 行 | **28 行，均为 die0→die7**；外部实现按同一物理链路双向处理 | `daw.cfg sllc_d2d_link_connect` |
| `soc_md.cfg` 注释 `#top, bottom, io` 可信 | **不可信**；0=TOP，1=BOTTOM | `chi_common.h:67-73` |
| AIC 执行 `.bin`、需要 ISA 补丁 | 外部模型**不执行 `.bin`**；补丁只对 ESL 参考跑有效 | 用户目标；`AF01_L2_REPORT` §4 |
| COC 支持同 line 不同 sector 扩展合并 | **未确证，默认关闭** | O6 |

## 4. 证据分级与维护规则

- **仓库事实**：给 `file:line`；优先于任何旧文档。
- **实测**：12top 日志/报告（af01 43120、108.4 MB、0.018%）。
- **推导**：公式计算（38.4 GB/s、2251-2252 分布）；必须写出公式。
- **待确认**：无法在本仓库证实的，标 O 编号，不臆造。

修改本文档集时：

1. 数值只改 `01`，其他文档引用；避免多处复制。
2. 新增/修改映射公式，必须同步 `09` 的自检锚点。
3. 新增待确认项，分配 O 编号并在相关文档引用。
4. 不把旧 6top 数值带回新文档；需要历史对照时引用 `archive/legacy_6top/`。

## 5. 相关文档

- 基线：`01_system_config.md`
- 架构：`02_simulator_architecture.md`
- 周期精确模块：`03`、`04`、`05`
- 简化模块：`06`、`07`、`08`
- 映射：`09_interleaving.md`
- 验证：`10_verification.md`
- 归档说明：`archive/README.md`
