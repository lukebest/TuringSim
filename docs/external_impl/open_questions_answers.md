# MoonSim 实现待确认问题：逐条结论

> 对应问题：`open_questions.md`。英文摘要：`en/open_questions_answers.en.md`。
>
> **证据口径**
>
> - **仓库事实**：直接来自本仓库 ESL 源码、参考导出工程配置（默认指 `esl/TOP/top_Davinci/export_dv200_12top_2bot/`）或日志，均给出 `file:line`。
> - **推导**：由仓库事实按公式/UVM 常规算出的值，给出算式。
> - **推断**：`memory-simulator` / `core-simulator` / `noc-simulator` 的源码不在本仓库（全盘搜索只有 `open_questions.md` 提到它们），凡涉及其余行为，只能按问题中的描述判断，不能当作已验证事实。
> - 本文按参考工程 **默认配置**（`export_dv200_12top_2bot`，但其 `daw.cfg` 只列了 **96 个 bottom-die HA 端口**，实际交织口径是 96 HA）作答；`export_dv200_6top_1bot` 是另一个导出，数值可能不同（例如 `port_sllc_d2d.toml` 的 `l2SwapDuration` 等）。TOP die 与 BOTTOM die 的频率不同（例如一.4 的 HHA 2.2 vs 1.8 GHz），凡涉及频率的结论都注明用的是哪颗 die 的参数。

## 0. 速答（可直接抄进配置/结论）

```text
一.1 = 8（2 group × 4 bank），L2Buf.csv bank_cnt=8 是物理总数
一.2 = 不是「bank busy 3 周期」；ratio=3 表示同一 bank 相邻两次调度至少隔 3 个 L2 周期（7 个 bank 位图中只有 3 个历史位，近似 `ratio` 个周期窗口），读延迟只加 l2_pipe_depth=12
一.3 = 每个 DMC = 1 个 HBM3 pseudo-channel，32 bit × BL8 @ 1.2 GHz = 38.4 GB/s；307.2 GB/s 是 DMC 内部 256 bit 视图，不是 DRAM 有效带宽
一.4 = 按 die 区分：TOP die HHA/L2B 2.2 GHz，BOTTOM die（含 96 HA）HHA/L2B 1.8 GHz（hha_clk_frequency）；1.8 vs 2.2 是域差异，不是笔误
一.5 = 模型继续按 1 bottom / 96 HA；daw.cfg 的 devCnt=188 与 192 个 HA 端口（96 本地 + 96 跨 die）、96 个 L2 实例是混搭配置，devCnt/端口表/nWays/ipoly 要成组裁成 96/96/3 并由设计确认 96 HA 的流片矩阵；188 HA 下生效的 8 行对得上 0x9D9D70000→HA 47 与 af01 首地址→HA 141（trace ring 14），12 行/bit_configs_1 兜底分别给 34/177，96 HA 下两者锚点又变为 46/95 与 90/88，不能只靠换矩阵行数修好；msd sizeMsb 用 37/35/35；192 HA 需独立 daw.cfg + msd.cfg，并先修 TDaw.cpp:608 的 32 位移位
一.6 = HHA pipe 用 DAW symIdDMC（96 HA 下 = A[5] = addr[14]），(pa>>9)%2 = addr[9] 是 HHA bank 哈希的中间量，两者不等，两套都保留；TOP→COC/3DIO 应当按地址走 DAW，仓库 3DIO INTERLEAVE 模式对 REQ/SNP 已调用 getV2003dIoId(addr)
一.7 = 模式 A（子集包含）是仓库已确证路径；模式 B（同 line 不同 sector 扩展合并）在仓库不可确证，需 RTL 确认
二.1 = TLM 算子级模板扩展（不接 ChiWrapper）；AA/SMMU 固定延迟无仓库依据（SmmuDTlbLookupDelay/SmmuAwackDelay 是外部库自加），可对齐的只有 hha.conf:263-276 的每 bank 跨域延迟
二.2 = 每 top die 8 个 COC（16 个 ring port）；上侧 REQ/RSP/SNP=1、DAT=1，下侧 tx=4/4/4/1；支持 top_use_snp_channel_for_req；资源按整颗 COC 共享；DAT 128 B/cycle
二.3 = store-and-forward 可接受，物理 128 B/flit；max_credit2NOC=7 限制 BOTTOM RX 对 NOC 发放的 credit（p_bot_rx*=12）；跨频无异步 FIFO 延迟
二.4 = 3×512 set×10 way×256 B = 3.84 MB/HA（`hha.conf:367-368`）；仓库无独立 tag SRAM 延迟参数（`tag_latency=2` 属外部实现口径），写路径不另加 tag 延迟；写分配 + 写回；192/88/62 是共享池容量、每 group 按 /2 切分；MergeBuffer 合并同 line 写
二.5 = 若有 4 个独立端口就保留（已按 sub_port_cnt_list=1,2,1,2 拆子通道，512 bit flit）；参考工程 l2_fifolist_en=true，外部第一版可关；bank 哈希两套都保留（L2Buf 与 HHA 不同层）；tick 顺序宜按 recv→send→credit→tick；零延迟项为空管道配置
二.6 = 用参考工程 HBM ini（hbm3_9600M / 48BA_zhuque_hbm3_9600M / 12800M）；3 SID 与 HBM 121 映射 + ZHUQUE_BA_MODE；TDM 4 通道一组（每 2 DMC）；posted write 按模型保留，QoS 多级超时按 ini 取
二.7 = 手工配置可保留；CHI-lite 只补 RSP 链路的 CompAck；ESL 已有 af01 跑通数据（43120 周期）可作对齐起点
```

---

## 一、高优先级

### 1. L2Buffer 物理 bank 总数：8（2×4）
**结论：8。**

- 文档 `07_l2buffer.md` §3.3 / `08_interleaving.md` §3.7 的读法与配置一致：`bank_cnt` 是物理 bank 总数，`bank_group_cnt` 是组数。
- 仓库事实：`parameter_AI_bottom/L2Buf.csv:19-28` 为 `bank_log_size=6`、`bank_cnt=8`、`bank_group_cnt=2`、`bank_interleave_en=true`，即 8 个 64 B bank、2 组 × 4 bank。
- ESL 代码就是这么用的：`L2Buffer/src/TL2Config.cpp:191-193` 由 `m_phyBankCnt / m_bankGroupCnt` 得到 `m_bankCntPerGroup=4`；`TL2Txn.cpp:216` 用 `i / (phyBankCnt / bankGroupCnt)` 求 bank 组；bank 位图宽度就是 8（`TL2Txn.cpp:108-121`）。
- HHA 侧读入同一字段（`MATA/hha_common.cpp:561-562`）：`m_phyBankCnt = bank_cnt = 8`，因此 `peekAddrBank` 的 `phyBankCnt/(pipeCnt/directLinkL2Cnt)-1 = 3`（`hha_manage_l2_txn.cpp:155-156`），即每协议队列 4 bank × 2 队列 = 8。
- 外部实现的 `L2BufferConfig.h` / `l2b/BankMap.h` 若把 `bank_cnt` 当“每组数”，应改成 `banksPerGroup = bank_cnt / bank_group_cnt`，并把总 bank 数设为 `bank_cnt`。16 bank 会凭空放大 L2Buf bank 并发 2 倍、且与 HHA 的 bank 编号对不上。

> 参考工程 `hha.conf:728-731`（bufferless 段）也有 `bank_cnt=8 / bank_log_size=6` 与 `bank_frequency_ratio=4`，L2Buffer 实际读的是 `L2Buf.csv`（`TL2Config.cpp:340-354`），两者不冲突。

### 2. `bank_frequency_ratio=3`：不是“busy 3 周期”，读延迟不含额外 3 周期
**结论：** `ratio` 是 **bank 调度冲突窗口**：同一物理 bank 的相邻两次调度之间至少要有约 `ratio` 个 L2 周期的间隔（模型中每周期最多每个 bank 一条命令，且同一 bank 被 `ratio-1` 个历史周期位图挡住）。它**不是**“每次访问占 3 个周期”的 busy 计数，也不应叠加到读完成延迟上。读延迟只加 `l2_pipe_depth=12`（以及 `merge_buffer` / correlation 等待）。

- 仓库事实：`L2TxnMgr.cpp:124-131` 每周期把 `m_currSchdBankBitMap` 压入 `m_lastSchdBankBitMapRegs`（深度 `ratio-1`）；`isBankConflict()`（`TL2TxnMgr.cpp:1440-1456`）检查当前 bank 与最近 `ratio-1` 个周期下过命令的 bank 是否重叠——这是 8 个 bank 位图的循环寄存器近似，“等效间隔 ≈ `ratio` 个周期”。`TL2Buf.cpp:2389-2410` 是同一逻辑。`TL2Config.cpp:633` 的断言 `bankFrequencyRatio >= 1` 注释为 “sram must be slower than control”，语义是“同一 bank 的再访问被推迟”，不是每个周期都扣 1 次访问机会。
- 名字“frequency ratio”容易被误读为“bank 时钟 = L2 时钟 ÷ 3”。按模型行为，等效吞吐是“每个 bank 约每 3 个 L2 周期最多 1 条命令”（相邻约 2 个周期会被挡、第 3 个周期可再发），而不是“每 3 个周期整块 SRAM 停摆”；未冲突的 bank 仍可在相邻周期各自被调度。
- 延迟：读路径的 `l2_pipe_depth=12`（`L2Buf.csv:55`）已覆盖 L2 内部流水；bank 访问周期按该参数建模，**不再另加 3**。问题中外部代码的 `3 + 12 = 15` 属于口径错误，建议改回 12（外加 `rx_async_latency=0`）。
- `01_buffer_hierarchy.md` §2.3 的“bank 频率为核心 3 倍”是文字颠倒，应以本结论与 `L2Buf.csv` 为准；建议顺手修正文档措辞（“每条 bank 的命令间隔为 3 个 L2 周期”）。

### 3. HBM：每 DMC 38.4 GB/s（1 个 HBM3 pseudo-channel）
**结论：** 每个 HHA 下挂 2 个 DMC，即 2 个 HBM3 pseudo-channel，各 38.4 GB/s；文档 §5.1 的 307.2 GB/s 是把 DMC 内部 256 bit 数据通路当成 DRAM 位宽，算重了。

- 推导（基于参考工程 ini）：`parameter_base/HBM/hbm3_9600M.ini:1-8` 为 `JEDEC_DATA_BUS_BITS=32`、`BL=[8]`、`DMC_DATA_BUS_BITS=256`、`WCK2DFI_RATIO=4`、`tDFI=0.834 ns`。有效带宽 = 32 bit × BL8 / tDFI = 32 B / 0.834 ns = **38.37 GB/s**。`TopologyAndIDMap.cfg:43` 的 `hbm_dmc_clk_frequency=1.6 GHz` 对应 `DMC_RATE=12800`（12800/8=1600 MT/s）；注释掉的 9600M 对应 1.2 GHz，带宽相同（DDR 速率与 tDFI 在 ini 里是同一口径）。
- 每 HA：2 × 38.4 = 76.8 GB/s；96 HA ≈ **7.37 TB/s**（`hha.conf:762` 的注释 `44*2*1.8G*96=15T` 是 L2 侧 txdat 限流的“等效字节/周期”口径，不是 DMC DRAM 带宽）。
- `DMC_DATA_BUS_BITS=256` 是 DMC↔HBM PHY 的接口宽度（256 bit，经 `hbm_v121`/`HBM_121` 内部按 BL/多拍扇出到 32 bit DDR），用它乘 DDR 速率会得到 307.2 GB/s，这是接口位宽而不是 JEDEC 通道带宽。
- `mbridge_channels=2`（`parameter_AI_bottom/TopologyAndIDMap.cfg:22`）只对应 `chi_interface/src/chi_common.cpp:718-722` 的 `m_numChnnels`，`HBM_121/src/LPSystemTop.cpp:38` 用它创建 `num_channels` 个 `LPINTF`，并让 `chgrt_info` 按 `dmc_idx / 2` 成组（TDM）——即 **2 个 DMC 成一个 TDM 组**，与“2 个 pseudo-channel”一致。参考工程 `NUM_CHANS=1`（`parameter_base/HBM/zhuque_hbmsystem.ini:1`）是 DRAMSim 侧的旧字段，当前 HBM_121 路径不读它（`LPSystemTop.cpp:763` 的 `readSystemParameters()` 未被调用），不必对齐。

### 4. HHA 频率：TOP die 2.2 GHz，BOTTOM die 1.8 GHz
**结论：以 die 域为准——TOP die 的 HHA/L2B 是 2.2 GHz，BOTTOM die 的 HHA/L2B 是 1.8 GHz。** 回答“HHA 目标频率多少”时，96 HA 模型（HA 全在 bottom die）应取 **1.8 GHz**；`07_topology_node_tradeoff.md` §3 写的 2.2 GHz 对 TOP die 的 HHA 成立，并非文档笔误，只是没有标明是哪颗 die。

- 仓库事实（每颗 die 的配置路径由 `SoC_MD.cpp:198-206` 按 die 类型分派）：`TOP` → `ai_top_die_parameter_path`，`BOTTOM` → `ai_bottom_die_parameter_path`（`export_dv200_12top_2bot/soc_md.cfg:4-5` 分别指 `./parameter_AI_top/`、`./parameter_AI_bottom/`）。
- 频率值：`parameter_AI_top/TopologyAndIDMap.cfg:34,37,40` = `noc 2.5 / hha 2.2 / l2b 2.2`；`parameter_AI_bottom/TopologyAndIDMap.cfg:34,37,40` = `noc 1.8 / hha 1.8 / l2b 1.8`。其他导出里的 `parameter_base` 是 2.2、`parameter_IO` 是 2.0，说明这是每 die 参数，不是全局常量。
- 模型确实按 die 读取：`SoC.cpp:744` 用 `soc_param.cfgPath + "TopologyAndIDMap.cfg"` 初始化本 die 的 `SocCfg`，`chi_interface/src/chi_common.cpp:836-838,854-856` 把 `hha_clk_frequency` / `l2b_clk_frequency` 读入 `m_hhaFrequency` / `m_l2bFrequency`（`:1593-1596` 转成时钟周期）；`MATA/hha_common.cpp:63-64` 再把它们复制进 `m_hhaCfg`，HHA 日志的带宽/延迟换算都用这个值（`THhaCoreLog.cpp:967-968`）。
- HHA 与 NoC 的选频：`hha_core.cpp:970` 只在 `noc_freq >= hha_freq` 时用 HHA 侧 flit/credit 周期。TOP die（2.5 ≥ 2.2）与 BOTTOM die（1.8 = 1.8，取等号）都走 HHA 侧周期；BOTTOM die 的 noc 与 hha 同频，因此交换接口不额外引入跨频追赶。
- `hha.conf:548` 的 `p_hha_pipeline_clk_freq_ratio = 2` 是 HHA 流水再分频（TOP 1.1 GHz、BOTTOM 0.9 GHz），与 `hha_clk_frequency` 不矛盾；`p_MATA_backend_freq_ratio = 1`（`hha.conf:309`）表示 MATA 后端每周期都推进（`hha_core.cpp:865`）。
- 跨域延迟已按 bank 列表给出：`hha.conf:263-276` 的 `p_snp/p_dat/p_req/p_rsp_lat_tx*Buf_to_ifsky`（14/18/(15,13,16,14)/1，各 4 个 bank）是“4 banks cross clk domain lat”，模型换 die 时这些常量不需要改，但整套 HHA 的时钟要换。

### 5. 拓扑规模、IPoly 矩阵与 `msd_size_msb`

**结论 1：目标规模保持 1 bottom + 6 top（60 AIC / 96 HA）；12 top / 2 bot 作为后续扩展，用独立配置集。**（af01 的 `block_dim=120` 是 6 top × 20 AIC 的 block 并发，不是 HA 数。）
- 仓库事实（关键发现）：参考工程 `parameter_AI_bottom/daw.cfg:41` 的 HHA 条目是 `Cube_DAW_entry (HHA, 0, HA, CHIP, 2, …, 0x0, 188, …)` —— `188` 只是 `devCnt` 字段，随后只列了 **96 个 HA 端口 `0x200..0x25f`**；`:43 hha_home_remote_map_list` 只有 94 个（`0x200..0x25f` 去掉自己与对端）；`G_L2` 条目的 `0x300..0x35f` 也是 96 个 L2 实例。即**本工程实际交织 96 HA**，与 `noc-simulator/data/dv200/system.cfg` 的 96 HA 一致。
- 192 HA（2 bottom）需要 `Cube_DAW_entry (HHA, …, 192, 0x200..0x2bf)` 级别的端口表（`0x260..0x2bf` 是第二个 mem die 的 96 个 HA），外加 D2D SLLC 的 `sllc_d2d_*`（`daw.cfg:478-574`）。当前工程已有 D2D 段（die 0↔7、D2U die 14/15），说明 12 top / 2 bot 的骨架在，但默认 96 HA 模型不用它。

**结论 2：矩阵选择必须与“实际端口表/`devCnt`”绑定。** 188 HA 口径下生效的 8 行与硬件观测（`0x9D9D70000→47`、af01 首地址 `0x90C0000000→141`）一致，注释掉的 12 行/`bit_configs_1` 兜底只对上其中一条；但在 96 HA 下两者都不再复现这些锚点。不能靠“换 12 行”修 96 HA，要先把 `devCnt`/端口表/矩阵作为一组由设计确认。

- 行/位口径：`TDaw.cpp:546-556` 以“行号 i = 输出位 i”做 XOR，`tools/dv200_intlv` 的 `permute_level2()` 也是同一口径（`tools/dv200_intlv/daw.py:277-287`）；`_extract()` 取 `localHA + symIdDMC(1 bit) + symIdBA(4 bit)`（`daw.py:302-315`），与 `TDaw.cpp:798-801` 的 `m_DMCperHA=2`、`BASymIdBitNum=4`（zhuque）一致。
- 当前 8 行（`parameter_AI_bottom/daw.cfg:16-37`、`parameter_AI_top/daw.cfg:29-50`）的输出位是 `A[8], A[9], A[12], A[13], A[14], A[18], A[21], A[23]`；`localSymIdHa` 取被置换位 0..4、`asymIdHA = P % 3` 由全部 8 位共同决定。被注释掉的 12 行（同文件 `# 0 4 7 ...` 段）首元素 `i` 与输入位 `i` 重合，其余 11 个元素恰好是 `bit_configs_1` 那一行的输入位，等价于“`bit_configs_1` 的线性变换 + 把输出位 8..11 留作旧行号”，与 `TDaw.cpp:476-489` 的 11 行兜底**完全等价**（实测 22560 个 af01 地址 `ha_id` 逐一相同）。
- **实测差异（8 行 vs 12 行/兜底，`python3` 直接调用 `tools/dv200_intlv` 的 `load_project` / `DawAddressMap`）**：188 HA 口径下五个锚点里 `0x9C00000000`（56）、`0x9C00000200`（152）、`0x9080000000`（79）一致，`0x9D9D70000` 8 行给 **47**、12 行/兜底给 **34**（与 `tests/test_selftest.py` 的 ANCHORS 一致）；`0x90C0000000`（af01 首地址，noc trace `FLIT_EJT` 落 ring 14）8 行给 **141**、12 行/兜底给 **177**，8 行才与 trace 对上。即在 188 HA 口径下，8 行同时对上 `0x9D9D70000` 与 af01 首地址两条硬件观测，12 行/兜底只对上前者。af01 的 22560 个稠密地址在 188 HA 下两种矩阵都覆盖 188 个 `ha_id`，但分别有 11041 个落在 96..187（当前端口表只到 `0x25f`）；把 `devCnt` 裁成 96（`nWays=3`）后两者都覆盖 96 个 HA，但锚点变为 8 行 `0x9D9D70000→46`、`0x90C0000000→95`，兜底/12 行 `90 / 88`，与 188 HA 下的任何观测都不一致。**结论：8 行不是“错”，而是与 `bit_configs_1`/兜底不同的一套真实映射；本工程（端口表 96、`devCnt` 却写 188）的配置本身就是混搭，不能靠单独改矩阵行数修好。必须由设计确认 96 HA 的流片矩阵，并保证 `daw.cfg` 的 `devCnt`/端口表/矩阵三者在 TOP/BOTTOM 两侧与 `tools` 黄金模型一致。**
- **端口表口径（比矩阵更容易踩的坑）**：`daw.cfg` 的 HHA 条目 `devCnt=188`，但端口表实际仍是 192 个：96 个本地 `0x200..0x25f` + 96 个跨 die `0x702xx`（`daw.cfg:41`），`G_L2` 是 96 个（`0x300..0x35f`）。1 bottom die 的模型（`noc-simulator/data/dv200/system.cfg` 的 96 HA）应把 `devCnt`/`nWays`/端口表一起裁成 96/3/96；2 bottom die 才是 192（`0x200..0x2bf`）。当前 `188` 的 `nWays=47` 与 192 个端口/96 个 L2 实例也不自洽。`TDaw.cpp:1763-1776` 由 `devCnt` 求 `nWays`，`188 → 47`、`96/192 → 3`。
- `msd.cfg` 真实窗口：`msd_window_enable=0x3fff`（`parameter_base/msd.cfg:5`），生效窗口 `base=(0x8000000000, 0xC000000000, 0x0)`（`msd.cfg:17`）、`size=(0x2F00000000, 0xBC0000000, 0xBC0000000)`（`msd.cfg:18`），0x2F00000000 只有 bit37 置位 → `sizeMsb = 37 / 35 / 35`（与 `08_interleaving.md` §3.6 一致）；`addrLinearize(pa) = (pa & (chip_addr_offset-1)) - window.base`（窗口内偏移），`msd_interleave_way_cnt=376`（`msd.cfg:7`）是 DMC 宽交织，不影响 DAW 的 `sizeMsb`。**没有单一 16 GB / `msd_size_msb=34` 的窗口**，`dv200_daw.cfg` 的 34 应改为 37（最低窗口）。
- 188 HA（`nWays=47`）：`sizeMsb=37` → `sizeLsb = 37 - 6 + 1 = 32`，输入截断保留 `sizeLsb-9 = 23` 位（`TDaw.cpp:465-466`），与 `bit_configs_2` 的最大输入位 23 刚好卡边界；但 `TDaw.cpp:608` 的 `(1 << sizeLsb)` 是 32 位 `int` 移位，`sizeLsb=32` 属于未定义行为，**188 HA 在现有代码路径上无法安全运行**，必须先修成 `1ULL << sizeLsb`。`dv200_daw.cfg` 若仍写 `msd_size_msb=34`，则 `sizeLsb=28`、截断 19 位，第 20~23 位输入永远为 0。**96 HA 用 37；2-bottom 用 38；188 HA 暂不支持。**

> 注：`bit_configs_1`（AG，输入位到 26）与 `bit_configs_2`（PG，输入位到 23）由 `TDaw.cpp:529-530` 按 `hhaNum` 选表（96/192 → `bit_configs_1`，92/94/184/188 → `bit_configs_2`）；外部实现照此选表即可，不要按“矩阵行数”去猜拓扑。

### 6. DAW 与 HHA / COC / 3DIO 路由

**结论 1：HHA pipeId 以 DAW 的 `symIdDMC` 为准；`(pa>>9)%2` 不等于 `symIdDMC`，二者用于不同层。**
- DAW：`TDaw.cpp:852` `haPipId = symIdDMC`；96 HA（`localHASymIdBitNum=5`）时 `symIdDMC = extractBits(permuted_addr_512B, 5, 1)`=`permuted_addr_512B[5]`，若矩阵把输出位 5 映射到 `A[5]`（即注释 12 行/`bit_configs_1` 的写法），就是 `A=addr>>9` 的 bit5 → `addr[14]`；当前生效的 8 行只覆盖输出位 0..7、位 5 混入了 `A[13]`，所以**必须按配置的矩阵算**，不能硬编码 `addr[14]`。
- HHA：`peekAddrBank` 里 `pipeId = currInterAddr % m_pipeCnt`（`hha_manage_l2_txn.cpp:149-160`），`currInterAddr = baseAddr >> 9`，`m_pipeCnt=2` → `(pa>>9)%2` = `addr[9]`。
- 两者在 96 HA 下并不相等（`addr[14]` vs `addr[9]`）。但 `currInterAddr` 在算 bank 前已被“清零交织位再拼回”（`(((A/2)<<9) + (baseAddr & 0x1ff))`），所以 **HHA 内部 pipe 只是 bank 哈希的中间量，不决定 DMC 通道**；DMC 选择由 DAW 的 `haPipId` 通过端口 ID 与 HHA 配置决定。因此 external 模型应继续用 DAW 的 `symIdDMC`，`peekAddrBank` 保持仓库公式（两套都保留，不要合并成一套）。

**结论 2：TOP→BOTTOM 的 COC / 3DIO 应按地址走 DAW。**
- 仓库 3DIO 的 `INTERLEAVE` 模式（`parameter_base/3Dio.cfg:42`）对 REQ/SNP 已经调用 `m_tgtSocCfg.m_pDaw->getV2003dIoId(addr)`（`3DIO/src/3Dio.cpp:1240-1247`）；RSP/DAT 在非 xbar 下按子通道（`3Dio.cpp:1250-1266`）。COC 侧 `CoalesceBuf.cpp:2632-2689` 同样按 `getV2003dIoId(addr)` 取 IO 口。**即仓库默认路径已经是“地址 → DAW → COC/3DIO”**，问题中“`(dst.port + 7*dst.die) % n` 静态网关”不是本仓库参考工程的默认行为，建议外部实现对齐仓库而不是保留静态交织。
- `DawModes.cpp` 的 `partition = haId % 16; ioPortId = partition & 1` 与仓库不同：仓库 `getPartitionIdFromHaPortId` 走 `portId_to_partition_map`（`daw.cfg:262-336`，每 partition 6 个 HA port），COC/3DIO 由 `get3DioPortIdxByPartionId(partitionId, n3DioIndexId=symIdDMC&1, ...)`（`TDaw.cpp:3617-3623`、`:3755-3768`）决定。**`symIdDMC` 也是 3DIO 二选一的 selector**（`n3DioIndexId = symIdDMC & 1`），不能只用 `haId%16`。
- 仍有缺口（取决于是否实现 2-bottom 的 cross-domain DAW）：`daw.cfg:446-477` 的 `vring_detour_3dio_map`、`d2d_sllc_detour_*_ratio` 与 `3dio_port_by_sllcId`（`:337-445`）在 96 HA 默认路径不触发，外部实现不需要第一版就做。

### 7. COC 写合并：子集包含已确证；同 line 不同 sector 的扩展合并待 RTL 确认
**结论：** 以现在的仓库实现做基线（只允许“新请求的 sector 范围完全落在已有 entry 内”），可以作为功能正确性保证；但不要断言“硬件只能子集合并”。

- 仓库事实（COC 聚合，与 `LockTable` 是两层）：`TCoalesceBufTableEntry::canBeCoalesced()`（`TOP_DIE/COALESCE_BUFFER/src/CoalesceBufCommon.cpp:541-592`）要求 **`m_baseAddr == pReq->flit_addr` 且 `m_coalesceSectorRange == pReq->sectorIdRange`**，即地址、大小完全一致才合并（多核 AllReduce/读共享权重场景的典型“同地址同大小”请求）；`isMatchPrefetch()`（`:594-621`）则允许“sector 范围落在 prefetch 窗口内”。
- `reqWrSplit` / `reqRdSplit`（`CoalesceBufLockTable.cpp:447-555`）里 sector 状态匹配被 `if(1) //FIXME: we do not do any split at the moment, there is bug` 短接，`reqWrSectorStateMatch` 实际未执行——这说明仓库**目前不做“按 sector 的拆分/扩展”**，同 line 内不同 sector 的写会作为两组独立请求走锁表，遇到重叠时才进冲突缓冲（`CoalesceBufConflictBuf`）。
- 因此：外部实现可安全采用“完全匹配合并 + 子集包含合并”；若硬件支持“同 256 B line 内相邻 sector 的写扩展为更宽写”，需要在 RTL/设计输入里确认（问题里的 `partial_type=2` 等在 AIC 侧有类似概念，COC 侧未见对应参数）。建议按“模式 A 必做、模式 B 可开关”实现，把扩展合并作为 `p_coalesce_wr_sector_extend_en` 之类的显式开关，默认关，便于与 RTL 对比带宽。

---

## 二、分模块

### 1. AI Core

| 子问题 | 结论 |
| --- | --- |
| 抽象层级 | **维持 TLM 算子级**，按算子模板扩展（GEMM / Attention / Norm / MTE / AllReduce 等），不接 `ChiWrapper` + SMMU + AA。理由：ESL 参考核是 `libpem_davinci.so` 外部库，核内 ISA/STARS 细节不开放；`06_aicore.md` 决策 #7 的基线也是“同一外部核库跑 af01 比 PMU”，继续 TLM 才能与外部核库对比。若后续要做指令级，应另起“trace 驱动”模式，而不是把 TLM 改造成核内流水线。 |
| AA / SMMU 固定延迟 | 参考工程里 `m_AA2RingLatency / m_Ring2AALatency / m_AA2DeviceLatency` 在 `CoreAdapter` 中，属外部库内部；可对齐的量是 `hha.conf:263-276` 的 **每 bank 跨域延迟**：NoC→HHA RX `req 9 / dat 2 / snp 7 / rsp 2`，HHA→NoC TX `req (15,13,16,14) / dat 18×4 / snp 14,14,15,15 / rsp 1×4`，直接 L2 路径 `tx dat/req/rsp=5,5,5`。SMMU 的 `SmmuDTlbLookupDelay / SmmuAwackDelay` 每个 DMC 通道 `1/1` 是 core-simulator 自己加的，**没有仓库依据**，可保留为参数但不计入 ESL 对齐基线。 |
| 核内参数（L1/L0/UB 容量、MTE 256 B/cyc、Vector 128 elem/cyc、kick_latency=1） | 均为模型假设；仓库没有 DV200 核内吞吐的参考配置，`case/` 只有 af01/d03 两个二进制、核内行为在外部 `libpem_davinci.so` 中，核内指标只能来自 PMU 日志。建议保留为参数，由 PMU 回归标定；tile 容量约束**不要**在第一版强制（`06_aicore.md` §6 中基线只有一次 L1→L0 的 cube + 一次 `MOV_OUT_TO_L1`，容量约束对周期数影响小，无法校准）。 |
| 读/写 flit 宽度 2× 差异 | **不还原**。`06_aicore.md` §5.1 的“读 64 B = 2 flit”是 CHI-lite BIU 的 flit 口径（256 bit flit）；仓库 Ring 侧端口 `p_chi_data_width_noc=512`、`p_chi_data_max_flit_num_noc=2`（`hha.conf:112-115`、`TopologyAndIDMap.cfg` 的 `ai_flit_min_size=128/64`），实际按 512 bit = 64 B flit 计算。外部 BIU 只影响核侧发包粒度，在 Ring 入口会被拆分/合并，带宽不是 2 倍差异；**保持统一 64 B flit**，若需要与芯片 BIU 对齐，可在 BIU 模型内做“读拆 2 次”的计数而不改 Ring。 |
| `BIF_REV_LIMIT` 与 cbusy 参数 | 仓库没有 `BIF_REV_LIMIT` 字段；`hha.conf:58-77` 的 cbusy 是 **HHA 侧**的 ratio 阈值：`p_CBUSY_Threashold_PQ=1,1,1`、`p_CBUSY_Threashold_LockTable=1,1,1`、`p_CBUSY_Threashold_ReqMem=0.6,0.5,0.2`、`p_CBUSY_Rd_Ltab_Threashold=0.52,0.52,0.52`、`p_CBUSY_Dbuf_Threashold=2,2,2`，比值为 `depth/subPqCnt` 与 `locktable/pipe`（注释 `:70`）。AIC 侧 `cbusy_update_win_num / rd_ostd_waterline` 的“64 / 512,384,256,128”无对应仓库配置，建议保留默认、在 PMU 回归里再调。 |
| 双 CA 口、`partial_type=2`、`L2cacheFeatureSize` | 双 CA 口 `(addr/512)&1` 与 Ring 的 512 B 交织粒度一致，**保留**；`partial_type=2`（小写扩 128 B）在拓扑上由 HHA 的 write-allocate（见二.4）承担，建议 **BIU 侧不扩、HHA 侧合并**，避免两边重复扩宽；`L2cacheFeatureSize`（`NOT_ALLOC_*`/`PREFETCH_TGT`）属于 cache 行为，建议第一版不建模，用其余 cacheable 路径覆盖。 |
| 调度与并发 | 建议 **不**复刻 STARS `SM_BATCH/group_dim/group_slice` 的核内语义，但**可保留用例层的 `group_slice`（如 af01 `group_slice=60`）来分发 block**；Cube 与 Vector/MTE 的跨 tile 重叠由 `libpem_davinci.so` 内部决定，TLM 层不应伪造成串行。若需要重叠，改为“按 block 并发 + 每 block 内串行”已足够逼近（af01 的 120 核并发就是这一粒度）。 |

### 2. COC / L1.5

| 子问题 | 结论 |
| --- | --- |
| 每 top die 实例数 | **8 个 COC，每 COC 2 个 ring port（16 个 ring port `0x40..0x4f`）**。仓库事实：`manyring.csv:38-53` 的 `ConnectDev COC` 共 16 行（`0x40..0x4f`），每行 4 个 channel 都挂同一 NI；`coalesce_buffer.cfg:17-20` `p_ring_port_cnt=2`、`p_req/rsp/snp/dat_channel_ring_port_id_list=0,1`。`03_coc_coalesce_buffer.md` §1 的“16 个 COC”是把 ring port 数误当实例数。 |
| RX/TX 缓冲延迟 | **上侧（Ring 侧）RX=1、TX=4；DAT TX=1**。仓库 `coalesce_buffer.cfg:22-33`：`p_rx_buffer_{req,rsp,snp,dat}_lat=1`；`p_tx_buffer_req/rsp/snp_lat=4`、`p_tx_buffer_dat_lat=1`。下侧/后端再分频（`p_backend_frequency_ratio=2`，`coalesce_buffer.cfg:83`）；问题中“REQ/RSP/SNP=1 或 4，DAT=1”里的 4 是 TX 侧，不是 RX。 |
| `p_top_use_snp_channel_for_req=true` | **要支持**。仓库默认 `true`（`coalesce_buffer.cfg:7` 与 `:9` bottom 侧也为 true），通道位 `p_channel_interleave_bit=10`，按 `a[10]^a[15]^a[20]` 分到 REQ/SNP 两个子通道（`08_interleaving.md` §3.9）。外部 `CocConfig` 打开即可，带宽翻倍只影响 REQ 下行。 |
| 资源口径 | **整颗 COC 共享**（4 条 lane 共用一组）。仓库参数注释都是“local count”：`p_schedule_buffer_size=32`（`coalesce_buffer.cfg:57`）、`p_lock_table_capacity=96`（`:58`，注释即 `#local count`；HHA 才是 `lock_table/pipe`），`p_tx_req_buf_capacity=8`（`:59`）、`p_bypass_fifo_size=2`（`:60`）。HHA 侧 cbusy 注释 `hha.conf:70` 的“ltab = p_lock_table_capacity(192)/pipe; pq = per-group share (88/2)` 只适用于 HHA，不要套到 COC。 |
| DAT 吞吐 | **128 B/cycle（单向）**：`p_bus_size_in_bit=512` × `p_dat_flit_throughput=2` / 8 = 128 B/cycle（`coalesce_buffer.cfg:42-43`），NoC `2.5 GHz`（`TopologyAndIDMap.cfg:34`）→ 320 GB/s/COC/方向。这是 COC 内部总线；Ring 侧仍按 NI 的 `shareBufferDepth`（`port_coc.toml` dat 22）与 64 B flit 限流。 |
| 未建模项 | ① `p_coalesce_buffer_txdat_limit_*`：参考工程 `p_coalesce_buffer_txdat_limit_en=0`（`coalesce_buffer.cfg:104`），**默认不需要建模**，保留开关即可。② 独立冲突缓冲 `CoalesceBufConflictBuf`：仓库有类，当前 `LockTable` 同 line 不同 sector 不拆分（见一.7），建议保留“冲突继续占 ScheduleBuffer 槽”的简单模型。③ `p_schdbuf_full_policy`：参考工程 **0（bypass）**（`coalesce_buffer.cfg:138` `p_schdbuf_full_policy=0; # 0: bypass; 1: backpress ring`），**不要打开 1**，否则共享 ready 队列会堵 RSP/DAT，现有 `Bridge` 可能死锁。④ `p_strict_order_en=true`（`coalesce_buffer.cfg:85`）只影响不可缓存读的 `CompAck`，建议在 RSP 链路补 `CompAck`（见二.7）后再开。⑤ `p_coalesce_domain_core_cnt=20`（`coalesce_buffer.cfg:87`）的域大小：仓库按 `coalesceBufNum` 与 DAW 的 `cobSuperPipeId` 划分（`08_interleaving.md` §3.9），与“20 核”一致；外部不要单独再切一套域。⑥ `cob_set_id_bit_config`（矩阵在 `daw.cfg:55-62`，不在 `coalesce_buffer.cfg`）在 `p_tag_enable=false`（`coalesce_buffer.cfg:68`）时仍用于 `localSetId`（`08` §3.9），**要建模**，不是只有 tag 用。 |

### 3. 3DIO

| 子问题 | 结论 |
| --- | --- |
| 位宽与转发 | 物理链路 **128 B/flit** 是可靠口径（`3Dio.cfg:2` `p_frequency=2.5`，`:44` `p_sub_channel_cnt=1,2,1,2`，RSP/DAT 每通道 2 子通道 → 2×64 B = 128 B/cycle/链路；`3Dio.cpp:230-245` 的 `bottomDiePortNumPer3Dio=2`、`topDiePortNumPer3Dio=1`）。store-and-forward vs cut-through：仓库是 store-and-forward（整事务入 `m_rxBuf` 再转发），RTL 若为 cut-through，会在小事务、低负载时高估 3DIO 延迟；建议**保留 store-and-forward**（e2e 延迟差异小于跨频/缓冲的 6 周期 `p_dat_pipe_size=6`），把延迟按 `3Dio.cfg:32-40` 的 `p_*_trans_latency=4/5/4/5`、`p_rx_*_trans_latency=4` 计入，流水深度 `p_req_pipe_size/p_dat_pipe_size=6`（`:27,30`）。 |
| `p_max_credit2NOC=7` 与 `p_limit_enable` | 限制的是 **BOTTOM 侧 RX buffer 对 NOC 发放的 credit 窗口**。仓库 `3Dio.cpp:395-410` 用 `m_topRx*/m_botRx*BufSize` 初始化 `m_rxCredits` 与 `m_Credit2NOC`；`3Dio.cfg:18-21` 给 `p_bot_rx_req/rsp/snp/dat=12`、`p_max_credit2NOC=7`，故有效窗口 `min(12,7)=7`（`p_sub_channel` 等见 `3Dio.cfg:18-21,48`）。**不是** 3DIO→NoC 的发送窗口。 |
| cbusy 方向与编码 | 仓库 cbusy 是“**反向流量占用**”语义：`p_cbusy_req_txbuf_to_dat/rsp=false`、`p_cbusy_dat_txbuf_to_rsp=false`、`p_cbusy_dat_rxbuf_to_dat=true`、`p_cbusy_rsp_rxbuf_to_rsp=false`（`3Dio.cfg:49-54`），即**只有 DAT 被 RX 占用时计入 DAT 的 cbusy**；RSP 不受 txbuf 影响。外部“RSP=max(rxRsp,txReq,txDat)、DAT=max(rxDat,txReq)”比仓库更保守，会低估 RSP 带宽，建议按仓库开关实现；`flit_cbusy_src` 没有对应配置，不做。 |
| 非 xbar 细节 | 固定映射按 `tgtPort = m_3DioBottomTopPortIdMap[srcPort][ioPortId % size]`（`3Dio.cpp:1244-1247`），即“TOP 1 个口对 BOTTOM 2 个口按 `ioPortId` 取模”，`m_tgtPortSelectStrategy` 有三个值：`RR`（按 credit 计数排序）、`INTERLEAVE`（仓库默认，`3Dio.cfg:42` `p_tgt_port_select_strategy = INTERLEAVE`）、其它；`04_3dio.md` §4.6 的 REQ/SNP 通道互换在 `p_3dio_has_xbar=false`（`3Dio.cfg:45`）下不支持，仓库也没有 RR 汇总（`m_bot_rxbuf_rr=true` 是 BOTTOM RX 缓冲的 RR，不是 credit 汇总）。建议保留 INTERLEAVE，xbar 模式留空。 |
| 跨频 | 目前 **无异步 FIFO 额外延迟**（`SimKernel` 离散时间戳 + `LinkGateway` 在 `commit()` 采样）。仓库 `TopologyAndIDMap.cfg` 里 3DIO 2.5 GHz、Bottom NoC 1.8 GHz 的比例 `1.8/2.5=0.72` 未在链路配置里显式加延迟；`3Dio.cfg` 的 `p_*_trans_latency` 是 3DIO 内部周期。若要与 RTL 对齐，建议只在 `p_rx_dat_trans_latency` 基础上**按比例**加 1~2 个 3DIO 周期（≈ 0.4~0.8 ns），不要动 `LinkGateway` 的 store-and-forward 结构。 |

### 4. Home Agent / HHA

| 子问题 | 结论 |
| --- | --- |
| L2 容量与 `p_l2_cnt_per_hha=3` | **3.84 MB/HA**。仓库 `hha.conf:367` 注释 `p_dirSetCntPerL2=512; 12 DHA, 3 L2Buf per DHA, 20MB per L2Buf` 里的 “20MB” 是笔误/旧口径；按 `set=512 × way=10 × cacheline=256 B = 1.28 MB` × 3 = 3.84 MB/HA，96 HA 共 368.64 MB。`cacheline_size=256` 与 `p_l2CacheSnpLogSize=8`（`hha.conf:374`，256 B）一致；CHI flit 是 512 bit/64 B，一行 = 4 flit，不是“cacheline=512 B”。`p_mata_to_l2_interleave_strategy=0`（Exclusive）只改 set/way 分布（`08` §3.7），**用仓库公式即可**，不必像 Inclusive 那样参与 set 索引。 |
| `tag_latency=2` 是否要覆盖写 | 仓库 HHA 配置里没有独立的 `tag_latency` 字段（现有 `tag` 相关参数都是 way 锁：`p_l2CacheTagWayCnt=10`、`p_l2CacheTagWay*LockThreshold`，`hha.conf:369-373`），`tag_latency=2` 属外部实现自定的读侧延迟；写直接 `DBIDResp` + `writeDataIn` 1 周期，**不单独加 tag 延迟**。原因是 HHA 写走 `p_write_back_merge_enable / p_evict_merge_enable` 的合并路径，tag 访问与写数据缓冲并行；若外部把写也加 2 周期，会低估写聚合收益。ESL 读路径的固定开销是 `p_rd_cmd_timeout_cycle=8`（`:470`）之前的 pipeline 与 L2 的 `l2_pipe_depth=12`（`L2Buf.csv:55`），不要再叠一个 tag SRAM 延迟。 |
| 写分配 / 非分配写 / 直写 | **写分配 + 写回**（`l2_alloc_on_read_miss=1`，与 `readlast_notwriteback_rc_one_alloc_en=true` 一致，`hha.conf:362`）。仓库没有非分配写/直写开关；`hha.conf:666-672` 的 `p_wuptl_*` 是 atomic/wuptl 的合并优化，不是非分配写。外部可保留 `write_no_allocate` 参数默认关闭，便于将来对齐。 |
| 队列深度共享口径 | **按 group 共享，不是每 pipe 独占**。仓库 `hha.conf:70` 注释明确：“ltab = `p_lock_table_capacity(192)`/pipe; pq = per-group share of shared pq pool (`88/2=44`); dbuf = per-group share of shared dbuf pool (`256/2=128`)”，`p_protocol_que_depth=88`（`:367`）、`p_merge_buffer_capacity=62`、`p_merge_buffer_max_coalesce_cnt=62`（`:676-678`）。即 192 / 88 / 62 是**池容量**，每 group 看到 96 / 44 / 31。 |
| MergeBuffer 同 line 写合并 | **要支持**。`p_merge_buffer_enable=true`、`p_hit_merge_enable=true`（`hha.conf:674-675`）、`p_write_back_merge_enable=true`（`:707`）、`p_evict_merge_enable / p_evict_merge_normal_req_enable=true`（`:700-701`），且 `p_mix_queue_capacity=64` 的 `merge_buffer_cache_enable=false`（`L2Buf.csv`）只影响 L2Buf 侧；HHA 的 merge 是同 line 写的合并入口。外部只做配额计数会低估写带宽（af01 的写 2.36 MB 就有大量同 line 合并）。 |
| 未建模项 | 无 snoop / 无 `RETRY/PCrdGrant`：参考工程 `p_device_attr_en=false`、`p_protocol_que_depth=88`、`p_snp_buffer_depth=88`（`hha.conf:396-399`），即没有非法性目录，`p_l2CacheDirWayCnt=10`（`:368`）是 way 锁不是目录；**可以继续用 `canAccept=false` 反压**。`p_req_mem_size=512`（`:155`）是 REQ 缓冲条目数，仓库已用作 `p_req_mem_size` 容量，不存在“未用”；压缩（`p_dmc_compress_enable=false`，`:429`）与 `TMetaMem` 默认关，DMC 命令超时提权（`p_rd_cmd_timeout_cycle=8`，`:470`）不需要第一版。 |

### 5. L2Buffer

| 子问题 | 结论 |
| --- | --- |
| 4 port 并发 | **保留单串行口即可**。仓库 `L2Buffer` 的端口宽度是 512 bit（`bus_width=512`，`L2Buf.csv:12`），`sub_port_cnt_list=1 2 1 2`（`:14`）表示 RSP/DAT 各 2 个子通道，每子通道 64 B → 每周期最多 128 B（DAT 方向）；Rx/Tx 的 4 个 direct-link 端口在模型里是同一 NI 的 4 个 CHI 端口（`port_ha.toml` 的 `outLatency=2`），瓶颈在 HHA 侧的 `p_tx_dat_lat_direct_l2=5`（`hha.conf:269`）和 `p_protocol_que_depth=88`（`:367`），不在 L2Buf 的 1 条串行口。若外部 L2Buf 要扩 4 路并行，必须同步 `rx_dat_buf_capacity=512` 与 `tx_dat_buf_capacity=13`（`L2Buf.csv:41-42`），否则会在 HHA 的 5 周期发送延迟处排队。问题本身若已经有 4 个独立串行口，保留即可（不共享一个口），只需保证每条口内部按 `sub_port_cnt_list=1,2,1,2` 拆子通道。 |
| `l2_fifolist_en` | **默认关**。参考工程实际是 `L2Buf.csv:55` `l2_fifolist_en,true`（**不是关**），基础容量 `mix_queue_capacity,64` / `snp_fifo_capacity,64`（`:44-45`），fifolist 开启后额外占用 over-flow/fifo 存储（`07_l2buffer.md` §6）；外部实现第一版可以设 `false` 以简化（容量按 64 txn），外部实现第一版设 `false`（只有 64 txn），不影响 af01 的 miss 流。若要做大并发，先开 `l2_fifolist_en` 并把 `m_capacity_ext` 配成 128，再验证 `TL2TxnMgr` 的 `m_capacity+1..m_capacity_ext` 不会与 `m_rdTxnIdList` 的 `pid*protocolqCapacity` 冲突（`hha_manage_l2_txn.cpp:786`）。 |
| Bank 哈希 | **两套都保留，分属不同层**：L2Buf 实例内 `bank = (X ^ (X / phyBankCnt)) & (phyBankCnt-1)`（`TL2Txn.cpp:108-121`，`bank_intlv_correlate_pq_en=true` 时与 `bank_interleave_en` 联动）；HHA 侧 `peekAddrBank = (X ^ X>>1 ^ X>>2 ^ X>>3) & (phyBankCnt/(pipeCnt/directLinkL2Cnt)-1) + pq基址`（`hha_manage_l2_txn.cpp:155-156`）。`08_interleaving.md` §3.7 的 `X ^ X>>1 ^ X>>2 ^ X>>3` 是 HHA 公式，不是 L2Buf 公式；外部把两者合并成一套会改变 HHA→L2Buf 的 bank 映射，出现“同地址两边不同 bank”的伪错序。 |
| tick 顺序与零延迟项 | **建议改为 `recv → send → sendCredit → tick`**（`07_l2buffer.md` §4.3），仓库 `TL2TxnMgr::tick()` 当前的 `tx` 先于 `rx` 是 1 周期级的偏差；af01 的 miss 流中该偏差被 12 周期 pipe 掩盖，但小写/小读会差 1 周期。零延迟项（`l2_dat_latency=0`、`tx_rsp_latency=0`、`rx_async_latency=0`）是“管道内部已用 pipe/credit 计过延迟，不再叠加”的配置，**不是缺省值**；`sub_port_cnt_list=1,2,1,2` 的意思是 RSP 与 DAT 各有 2 个子通道（REQ/SNP 各 1），与 `bus_width=512` 组合即“每周期每子通道 1 个 64 B flit”，外部按 64 B × 2 实现即可；SNP/DAT 的 3 个 credit 是 `rx_async_latency=0` 时异步缓冲的初始值（主缓冲是 `tx_dat_buf_capacity=13`，`L2Buf.csv:42`），不要当成 credit 上限。 |

### 6. HBM / DMC

| 子问题 | 结论 |
| --- | --- |
| 时序来源 | **有**，参考工程 `parameter_base/HBM/` 下就是可替换的 ini：`hbm3_9600M.ini`（BA=16 默认）、`16/24/32/48/64BA_zhuque_hbm3_9600M.ini`、同系列 `_8000M/_12800M`，以及 `zhuque_hbmsystem.ini`（`DDR_TYPE="hbm3"`、`DMC_RATE=12800`、`EXEC_NUMBER=2`、`NUM_PFQS=1`、`QOS_POLICY=1`、`TIMEOUT_PRI_RD/WR=[256,1024,1536,2048,3072,3072,3072]`、`ADAPT_PRI_RD/WR=[0,48,…]`、`ODD_TDM=true`、`SBR_IDLE_EN=true`、`AREF_EN/PBR_EN=true`）。`public.ini:42` 的 `ZHUQUE_BA_MODE=48` 决定加载 `48BA_zhuque_hbm3_9600M.ini`。外部模型应**直接解析这些 ini**，不要用估算值：`tRAS=42`（48BA）/`41`（16BA），`tRRD_L=5`/`4`，`tRRD_S=2`/`3`，`tRPpb=25`/`23`，`tRFCab=336`/`492`，`tRFCpb=72`/`288`，`tFAW=8`/`12`，`RL=51`/`37`，`WL=7`/`9`；队列与 AXI 在 `zhuque_hbmsystem.ini` 的 `NUM_CHANS=1`、`NUM_PFQS=1`、`EXEC_NUMBER=2`（缺口：`TRANS_QUEUE_DEPTH` 注释掉、`TABLE_DEPTH` 注释掉，需按 `hbm_system.ini` 的 `TRANS_QUEUE_DEPTH=32`/`NUM_BANK_TABLE=32` 补默认）。 |
| 3-SID 约束 | 需要区分同 SID / 跨 SID。`48BA_zhuque_hbm3_9600M.ini` 已有 `tRRD_Sdlr=2`（different SID），`tCCD_S/tCCD_L/tCCD_L_WR` 与 `tFAW=8`；`ZHUQUE_BA_MODE=48`=3 SID × 4 BG × 4 bank，`24` 与 `32` 对应 `24BA/32BA` 两套 ini（`AddressMapping.cpp:127-175` 的 `sizeMsb/sizeLsb` 不同），具体 SID/BG/bank 排布以对应 ini 的 `MATRIX_ROW*` 为准。外部 `BankState` 展平 12 个 BG 会丢掉“同 SID 的 tCCD_L 与 tRRD_Sdlr”约束，建议按 `(sid, bg, bank)` 三维索引，并直接读 ini 的 `tRRD_Sdlr/tCCD_L/tFAW`。 |
| 地址映射 | `ZHUQUE_BA_MODE` 决定 `SizeMsb`：48→`sizeMsb_2nd=29/sizeLsb_2nd=28`、24→`28/27`、32→`28/29`（`AddressMapping.cpp:127-175`）。外部 `AddressMap` 的 `block ^ (block>>7) ^ (block>>13) ^ (block>>19) % 48` 只是 48 BA 下的一种 XOR 近似，**不是 HBM_121 的真实映射**；建议照搬 `AddressMapping.cpp` 的 `IPOLY_INTLV_MODE` 公式，或以 `ZHUQUE_BA_MODE` 选择 `HBM/{16,24,32,48,64}BA_zhuque_*` ini 的 `MATRIX_ROW*`。 |
| TDM 分组 | **4 通道一组（每 2 个 DMC 一个 group）**。仓库 `HBM_121/src/LPSystemTop.cpp:800-878` 的 `updateTDM()` 用 `chgrt_info.at(dmc_idx/2)` 一组状态，`chgrt_state` 是长度 4 的数组，阈值 `TDM_IDEL2BUSY_CH1/CH2/CH3=63/95/127`（`pi_tdm.ini:5-7`），对应同组第 1/2/3 个通道的唤醒；`pi_state_assign()`（`:1052-1057`）只在偶数 `dmc_idx` 上更新全组。问题里的“每个 HHA 只建 2 个通道”与仓库不符：**2 个 DMC = 1 个 TDM group，但 group 有 4 个通道槽位，CH1/CH2/CH3 会在 group 内依次唤醒**。外部实现应按 group 建 4 槽 TDM。 |
| Posted write 与 QoS | 写请求入 `wrQ_` 后 +1 个 DMC 周期返回 `B` 是模型简化，参考工程 `RDATA_TYPE=0`（first DDR CMD 回数据）与 `EXEC_NUMBER=2` 会让真实 posted write 的 `B` 与 `RData` 时序分开；建议保留“立即 `B`”以简化 AXI，但在 `wrQ_` 上加 drain 水位（`wr_drain_high=96/wr_drain_low=32` 是模型值，可改为 ini 的 `PERF_NG_HOLD_WR_CNT=48` 近似）。`TIMEOUT_PRI_RD/WR` 取数组第 0 项是错的，应按 **QoS 1~7 索引**（`TIMEOUT_PRI_RD=[256,1024,1536,2048,3072,3072,3072]`）；`EXEC_NUMBER=2`、`NUM_PFQS=1`、`QOS_POLICY=1`、`ECC_MERGE_ENABLE` 中前三个在 `zhuque_hbmsystem.ini` 有明确值，ECC 合并仓库未配置（默认关），建议在 HBM_121 侧保留 `ECC_MERGE_ENABLE` 开关、默认关。 |

### 7. NoC Ring 与性能对齐基线

| 子问题 | 结论 |
| --- | --- |
| 手工补的 Ring 配置 | **可保留，但要标注“未经原始导出核对”**。仓库 `port_sllc_d2d.toml:12` 与 `port_sllc_d2u.toml:13` 都是 `l1SwapDirection=2`（`HIGHWAY_DIRECTION_NUM=2`，即双向 swap）；`TPortConfig.cpp:56-63` 断言 `maxSplitNum==2` 时才允许 `l1SwapDirection==2`，两份都是 `maxSplitNum=2`，因此 `2` 是合法的，不应改成 `0`。`Network_parameter_common.csv:6` 的 `etagReserveCycle 10` 是仓库值。**结论：与原始导出核对 `port_sllc_*` 的 `l2SwapDuration`（参考 42）与 `wrrD2uWeight` 即可**，`l1SwapDirection` 无需改；普通 NI 的 `Bridge::kOutCap=2` 与 `port_aic.toml`/`port_coc.toml` 的 `shareBufferDepth`（14/22）是不同层次，2 是 NI 输出 credit 的入口深度，**保留**。 |
| CHI-lite 缺口 | **只需补 RSP 链路的 `CompAck`**（不可缓存读的严格序，`parameter_AI_top/coalesce_buffer.cfg:85` `p_strict_order_en=true`，`hha.conf:404` `p_compack_processed_by_ltab_enable=true`），其余可选：① `Snp*`：`p_device_attr_en=false`（`hha.conf:396`），权重/AllReduce 的共享权重走 ReadShared/Snoop 只在 `p_rs_compdata_uc=true` 时才需要，参考工程为 false，可**不补**；② `RETRY/PCrdGrant`：`p_protocol_que_depth=88` 与 `p_snp_buffer_depth=88` 足够大，仓库用 `canAccept=false` 即可，**不补**；③ `QoS` 字段：HHA 有 `p_QOS_merge_strategy=1`（`hha.conf:144`）与 DMC 的 `TIMEOUT_PRI_*`，但 NoC 链路没有 QoS 字段，af01 的 atomic=0 用不上，**不补**；④ 原子累加：`p_atomic_operation_strategy=HOME`（`hha.conf:629`）已覆盖 HOME 原子，外部只需实现 REQ 的 Atomic 类型，不需要 `CompAck` 之外的额外握手。 |
| 校准基线 | **有**，且已经不只是“空载/短跑”：`/home/luke/NPU_model/AF01_L2_REPORT.md` 记录 af01 在参考工程跑通（`whole system exit at cycles : 43120`，120 个 AIC block 全部完成，L2 TAG hit 37 + Dir hit 21、miss 321 489、命中率 0.018%，HBM 读 423,360 × 256 B = 108.4 MB，与理论值完全吻合；该次运行打了二进制补丁以匹配 ISA）。**对齐数据集**：周期数 43120、HBM 读 108.4 MB、L2 miss 321,489、HBM 写 2.36 MB（写远小于读，因写合并）；3DIO/Ring 利用率当前没有非零日志（`log/3DioLog`、`log/RingLog` 只证明计数口径），建议外部实现用 `AF01_L2_REPORT.md` 的数值作为 L2/HBM 对齐锚点，Ring/3DIO 用 `noc_trace/flit_trace_6000_a.csv` 的 flit 级 trace 做形状对比（分布而非绝对值）。`mbtest_d03_*` 可作为第二个用例补充写流量。 |

---

## 建议的仓库跟进项（供选）

1. **修文档**：`01_buffer_hierarchy.md` §2.3 的 “bank 频率为核心 3 倍”、`03_coc_coalesce_buffer.md` §1 的 “16 个 COC”、`07_topology_node_tradeoff.md` §3 的 “HHA 2.2 GHz”（需注明是 TOP die，BOTTOM die 为 1.8 GHz）、`02_ha_node.md` §2.2 的时钟行（只写了 1.8 GHz，未区分 TOP die）、`07_l2buffer.md` §5.1 的 “15 周期” 与本文结论不符，建议按本文修正。
2. **核对 `daw.cfg`**：① 把 `devCnt`/端口表/`nWays`/`ipoly_bit_config` 作为一组裁成与实际拓扑一致（96 HA → 96/96 端口/3；2 bottom → 192/192/3），不能只换矩阵行数；② 188 HA 下生效的 8 行能同时复现 `0x9D9D70000→47` 与 af01 首地址 `→141` 两条硬件观测，12 行/`bit_configs_1` 兜底只复现前一条，96 HA 的流片矩阵需由设计确认；③ TOP/BOTTOM 两侧、`tools/dv200_intlv` 与 RTL 必须用同一套；④ `dv200_daw.cfg` 的 `msd_size_msb`/`nWays` 统一为 37/3。
3. **加自测**：参考 `docs/dv200_external_impl/tools/` 的 `dv200_intlv` 已经能对 96/188 HA 做向量比对（`compare_daw`、`compare_vectors`），外部实现接入后先跑 `python3 -m unittest discover -s docs/dv200_external_impl/tools`，用 af01 的 22560 条地址向量做 DAW/COC/HHA/L2Buf bank 的逐位校验。

## 参考索引

| 结论 | 仓库依据 |
| --- | --- |
| 一.1 | `parameter_AI_bottom/L2Buf.csv:19-28`；`L2Buffer/src/TL2Config.cpp:191-193`；`TL2Txn.cpp:216`；`MATA/hha_common.cpp:561-562`；`hha_manage_l2_txn.cpp:155-156` |
| 一.2 | `L2TxnMgr.cpp:124-131,1440-1456`；`TL2Buf.cpp:2389-2410`；`TL2Config.cpp:633`；`L2Buf.csv:55` |
| 一.3 | `HBM/hbm3_9600M.ini:1-8`；`HBM/zhuque_hbmsystem.ini:1-5`；`TopologyAndIDMap.cfg:22,43`；`HBM_121/src/LPSystemTop.cpp:38,800-878` |
| 一.4 | `parameter_AI_top/TopologyAndIDMap.cfg:34,37,40`（2.5/2.2/2.2）；`parameter_AI_bottom/TopologyAndIDMap.cfg:34,37,40`（1.8/1.8/1.8）；`soc_md.cfg:4-5`；`SoC_MD.cpp:198-206`；`SoC.cpp:744`；`chi_common.cpp:836-838,854-856,1593-1596`；`MATA/hha_common.cpp:63-64`；`hha_core.cpp:865,970`；`hha.conf:263-276,309,548` |
| 一.5 | `daw.cfg:16-47,262-336`；`msd.cfg:5-7,17-18`；`TDaw.cpp:461-556,572-575,601-608,779-852,1763-1776`；`tools/dv200_intlv/{daw.py,tests/test_selftest.py}`；`08_interleaving.md` §3.4/§3.6 |
| 一.6 | `TDaw.cpp:852,3617-3623,3755-3768`；`3Dio.cpp:1240-1266`；`CoalesceBuf.cpp:2632-2689`；`hha_manage_l2_txn.cpp:147-160` |
| 一.7 | `CoalesceBufCommon.cpp:541-621`；`CoalesceBufLockTable.cpp:447-555`；`CoalesceBufConflictBuf.cpp` |
| 二.1 | `06_aicore.md` §5.1/§6；`hha.conf:112-115,263-276`；`TopologyAndIDMap.cfg` 的 `ai_flit_min_size` |
| 二.2 | `coalesce_buffer.cfg:7-120`；`manyring.csv:38-53`；`port_coc.toml`；`08_interleaving.md` §3.9 |
| 二.3 | `3Dio.cfg:2,10-54`；`3Dio.cpp:230-245,395-410,1240-1266` |
| 二.4 | `hha.conf:52-77,155,362-404,429,600-678,700-731`；`08_interleaving.md` §3.7 |
| 二.5 | `L2Buf.csv:12-55`；`TL2Txn.cpp:108-121`；`L2TxnMgr.cpp:39-58,124-131`；`TL2Config.cpp:101,409`；`hha.conf:269` |
| 二.6 | `public.ini:42`；`HBM/{16,24,32,48,64}BA_zhuque_hbm3_9600M.ini`；`HBM/zhuque_hbmsystem.ini:1-10,35-44,371`；`HBM_121/DDR_MST/AddressMapping.cpp:127-175`；`HBM_121/src/LPSystemTop.cpp:800-878,1040-1057`；`pi_tdm.ini` |
| 二.7 | `port_sllc_d2d.toml:11-22`；`port_sllc_d2u.toml:12-23`；`Ring/src/TPortConfig.cpp:54-63`；`Network_parameter_common.csv:6`；`parameter_AI_top/coalesce_buffer.cfg:68,85`；`AF01_L2_REPORT.md`；`noc_trace/README.md` |
