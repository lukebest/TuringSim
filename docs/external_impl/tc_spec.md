# DV200 MicroBench 用例规格说明（17 个用例）

**快速索引**

| ID | 位置 |
|----|------|
| `af01` | [§2.1 `af01`](#1-af01) |
| `af02` | [§2.2 `af02`](#2-af02) |
| `af03` | [§2.3 `af03`](#3-af03) |
| `g01` | [§2.4 `g01`](#4-g01) |
| `g02` | [§2.5 `g02`](#5-g02) |
| `bl00` | [§2.6 `bl00`](#6-bl00) |
| `bl01` | [§2.7 `bl01`](#7-bl01) |
| `bl04` | [§2.8 `bl04`](#8-bl04) |
| `b02` | [§2.9 `b02`](#9-b02) |
| `b03` | [§2.10 `b03`](#10-b03) |
| `o05` | [§2.11 `o05`](#11-o05) |
| `m11` | [§2.12 `m11`](#12-m11) |
| `ll17` | [§2.13 `ll17`](#13-ll17) |
| `d07` | [§2.14 `d07`](#14-d07) |
| `d08` | [§2.15 `d08`](#15-d08) |
| `e06` | [§2.16 `e06`](#16-e06) |
| `e07` | [§2.17 `e07`](#17-e07) |

逐用例细节在 §2（每条含“目录 / 内核 / SQ / 参数块 / 数据区 / 输入输出 / 参数槽表 / warmup / 内核行为”）。下面的 §0 是共性约定，§1 是同族横向分析，§3 是人工审视清单，附录是内核参数与 SRAM 分区。

> 用例来源：`esl/TOP/top_Davinci/export_dv200_6top_1bot/microbench_all/`
> 生成日期：2026-11-24
> 覆盖：`af01 af02 af03 g01 g02 bl00 bl01 bl04 b02 b03 o05 m11 ll17 d07 d08 e06 e07`
>
> 证据等级：
> - **【仓库事实】**：直接读 `mb_test_self_task.toml` / `mb_test_warmup_task.toml` / `mb_test_sq.toml` / `sq_top.toml` / `*.cce` 得到。
> - **【已验证】**：跨文件交叉核对一致（如 `para_offset` 语义、目录名 ↔ 参数槽数值、bin 副本 md5）。
> - **【待确认】**：仓库无法证明（warmup 触发条件、各用例在脚本里的开关、部分槽位到内核入参的映射），列出但不臆造。

0000`、`cq_base_addr=0x8010000000`、`sq_ns_swap_buffer_addr=0x8020000000`，`[[sq]] name="mb_test" id=0` |
| `test_*.cce` / `.S` | 内核源码 / 反汇编 |
| `test_*self.bin` / `test_*warmup.bin` | 内核二进制（g/bl/b/o/m 的 warmup bin 与对应的 self bin **md5 相同**，只有 e 族另载 `@0x9048000000`） |

### 0.2 参数数组语义【已验证】

- `para_offset` 是**参数槽序号**，参数块地址 = `hbm_para_addr + 8 × para_offset`（地址按 8 字节递增，af01 共 19 项 → 152 B，与 `DV200_WORKLOAD_MEMORY_CORE_QA_zh.md` 一致）。
- 全 17 个用例的 `input_para_array` 只有 **slot 0** 是绝对地址（`0x90c0000000` 输入基址），`para_type=0`；中间所有 slot 都是**小偏移/标量**（`addr` 字段即数值），`para_type=1`、`hbm_para_offset_en=1`；输出只有 `output_para_array` 里的一项（最后一个 slot），`para_type=0`，是绝对地址。
- 目录名里的 `req/stride/tsize/rd/wr/loop/atomic` 与该用例的 slot 数值**逐项相等**（如 af01：slot1=`0x100`=req256、slot2=`0x200`=stride512、slot5=`0xdc800`=rd903168、slot7=`0x1`=loop1、slot9=`0x0`=atomic0）；`aic_access` 内核例外：目录名 `loop` 对应 **slot8**（`repeats`），slot7 是 `instruction_offset`，目录名不包含它。
- slot 0 的 `size` = `block_dim × 每 block 访问字节`，17 个用例全部是 `120 × X`。
- `input_para_array` 与 `output_para_array` 的 `size` 必须相同（af01 `AF01_L2_REPORT.md` §2.2 已说明）。注意**每项的 `size` 都是同一个值**（该用例的声明数据区大小），不是该槽位自身的长度。
- `block_dim = 120` 由 HWTS（`Davinci_Software/common/hwts`）按 `block_dimen` 派发 120 个 block（`basic_qtask_slot.cc:696`），与内核的 `num_block`（slot12/11，= 0x78）取值一致；warmup 与 self 各派发一次。

### 0.3 目录名字段含义【已验证 5 个字段，其余推断】

| 字段 | 含义 | 证据 |
|------|------|------|
| `<fmt>` = `nz` / `nd` | 数据排布：NZ 分形 / ND 连续 | 内核名 `*_nz_*` / `*_nd*_` |
| `req<B>` | 单次拷贝指令的 burst 长度（`burst_len` / `req_size`） | slot1 |
| `stride<B>` / `srcd<B>` | 相邻 burst 起始地址间隔；新内核写作 `srcd` | slot2 |
| `tsize<B>` | 单 tile（单次指令搬运）大小 | slot3/4 |
| `rd<B>` / `wr<B>` | 每 block 读 / 写字节数；`=0` 表示该方向不发访存 | slot5/6 |
| `d<B>` / `srcd<B>` | 矩阵 `d_value`（最内维）与 `src_d`（行距） | slot3/slot2（v2/v3 内核） |
| `cuttype<N>` / `kcut<N>` | 横向/纵向切分类型 | slot11（v3）/ slot10-11（v2） |
| `loop<N>` | 整体重复次数 | slot7（v2/v3）、slot8（`aic_access`） |
| `atomic<N>` | `0` 普通读写；`1`/`2` atomic add f32/f16 | slot9 |

> 以下表为基础，`tsize/stride`≈每 tile 的 burst 数（af01: 64512/512 = 126 个 256 B 请求/tile，每 block 14 tile）。

### 0.4 三个内核家族【仓库事实】

| 内核 | 入参数 | 所在用例 | 关键行为 |
|------|--------|----------|----------|
| `test_double_buffer_nz_self` | 19 | af01-03、g01-02 | NZ 输入，`L1_A_BUF0/BUF1` 双缓冲、`L0A/L0B/L0C` ping-pong；每 tile：读 GM→L1 → 8 次 `mad` → L0C→GM |
| `test_aic_access_v310_self` | 24 | bl00/01/04、b02/03、d07/08、e06/07 | 通用访问内核；支持 `loop1_stride`（指令级 multi-tile）、`stride_backward`、`block_per_group`/`group_offset`、`half_shift`（1：奇偶块远近交替，2：半核空跑）、`barrier_all` |
| `test_double_buffer_nz_v2_self` | 19 | m11、ll17 | NZ + `cut_type`（0 纵向 / 1 横向）跨 block 切矩阵，`src_d` 决定块内切列数 |
| `test_double_buffer_ndnz_v3_self` | 16 | o05 | ND↔NZ 往返（`copy_gm_to_cbuf_multi_nd2nz` + `nz2nd` 写回），按 `d_value/src_d/cut_type` 行列切分 |

### 0.5 二进制与版本【仓库事实】

| 内核 | bin 大小 | 说明 |
|------|----------|------|
| `test_double_buffer_nz_self.bin` | 1136 B | 本包 30 个目录（含 af00–af03、g00–g04 及 g 的 warmup bin）**md5 完全相同**（`e84558a5…`），即**同一份二进制用不同参数跑** |
| `test_aic_access_v310_self.bin` | 1424 B | 本包 364 个目录共用（`893e0318…`），含 bl/b/d/e 全部用例及 e 族的 `_warmup.bin` |
| `test_double_buffer_nz_v2_self.bin` | 1384 B | 本包 140 个目录共用（`88b252cf…`），含 m11/ll17 以及 m11 的 `_warmup.bin`；另有 6 个目录用 `14277e3a…`（不在本文 17 个用例内） |
| `test_double_buffer_ndnz_v3_self.bin` | 1368 B | o05（`3cc481ef…`，本包 254 个目录共用）；`test_aic_access_v310_warmup.bin` 在同一包里有 4 种内容（108 个目录是 ndnz 的 `3cc481ef…`、207 个是 `893e0318…`、其余两种各 64/50 个），**o05 目录属于“warmup 文件内容 = ndnz 内核”的那 108 个** |

> 与 `export_dv200_12top_2bot/case/mbtest_af01_*/` 对比：那边的 `.cce` 与这里的 `.cce` md5 不同，但 `.bin.orig` 与本包的 af01 `.bin` **完全相同**（`e84558a5…`）。即 12top 工程里打补丁的 `.bin` 就是本包的标准二进制；**若 6top 侧 ISA 与 12top 打补丁前一致，需要给 af01/af02/af03/g01/g02 打同样的 8 处补丁**（详见 `AF01_L2_REPORT.md` §4.4，列为待确认项）。

### 0.6 任务级配置（17 个用例完全相同）【仓库事实】

```
sqe_type = "AIC"      latency = 1           block_dim = 120
schem = 1 (SM_BATCH)  group_dim = 2         group_slice = 60
simt_dcu_sm_size = "0x20000"                aic_icache_prefetch_cnt = 0
hbm_para_addr = "0x9080000000"   sub_hbm_para_addr = "0x9080000000"
```

`ticket_id = 0` 只出现在 `aic_access` 内核的用例里（bl00/bl01/bl04/b02/b03/d07/d08/e06/e07）。所有 warmup 任务都用 `hbm_para_addr = "0x9088000000"`（参数块后移 8 MB，避开 self 的参数块）；个别 slot（bl/b 族 slot8、g/o/m 族 slot7、e 族 slot4/13 与 size/输出）另有差异，见各用例小节。

### 0.7 平台配置【仓库事实，取 `export_dv200_6top_1bot/`】

| 项 | 值 | 文件（`file:line` 相对 `export_dv200_6top_1bot/`） |
|----|----|------|
| L2 缓存 | 开（`l2CacheModeEn = true`、`p_disable_L2 = false`） | `parameter_AI_bottom/hha.conf:278,353` |
| L1.5 / COC tag | 工程默认关（`p_tag_enable = false`、`p_tag_always_hit = false`）；`sim_start.sh` 会按用例前缀改写（`bl`/`ol`/`sl`：开且 always hit；`b`/`d`/`e`/`g`/`m`/`o`：关；其余：开但不 always hit），见 §3 第 11 条 | `parameter_AI_top/coalesce_buffer.cfg:68-69` |
| HA 预取 | 关（`p_prefetch_l2_en = false`）；`sim_start.sh` 不涉及预取开关 | `hha.conf:281` |
| L2 预热 | `p_l2_warm_up_type = 0`（不启用模型内置预热），因此用例自带 warmup 任务 | `hha.conf:750-753` |
| L2 容量 | 1.28 MB/L2Buf（512 set × 10 way × 256 B），3 个 L2Buf/DHA → 3.84 MB/DHA | `open_questions_answers.md:149`（`hha.conf` 的 “20MB/L2Buf” 为旧注释） |
| `parameter_base/CubeSmmu.csv` | 本 6top 工程**缺文件**（`ls parameter_base/` 无此 CSV），数据段是否 cacheable 需按 12top 的自查 |

### 0.8 运行与验收【仓库事实】

```csh
cd esl/TOP/top_Davinci/export_dv200_6top_1bot
cp -r microbench_all/mbtest_<id>_... case/          # 或整目录拷入
echo "chip0.die0 ./case/mbtest_<id>_.../ sq_top.toml" > case/top.toml
csh run.csh 0 run 16 [cycles]                       # 内部：./sim <cycles>
```

| 验收项 | 期望 |
|--------|------|
| 退出 | 日志 `whole system exit at cycles : <N>`，`EXIT=0` |
| 任务 | warmup（如存在）和 self 都出现 `TASK_DONE`；每个 block 有 `block_start`→`block_end` |
| L2 | `log/HALog/HA_*_state.txt` 的 `Pipeline sum` 段：`TAG hit`/`Dir hit`/`Miss` 求和（`L2cache_stats.log` 为空，属死代码） |
| HBM | `log/HBMCLog/HBMC_*_state.txt`：`Total 256B Read`/`Total 256B Write` 求和 |
| 带宽 | 只取 self 段（`parse_log.py` 两任务时取 test 段；`device.py` 自动检测 warmup 结束后的平稳段） |

### 0.9 用例总览表【仓库事实】

| ID | 目录名字段（`fmt/req/stride/tsize/rd/wr/loop/atomic`） | 内核 | warmup | 每 block 字节（声明） | 备注 |
|----|------------------------------------------------------|------|:------:|---------------|----------|
| `af01` | `nz_req256_stride512_tsize64512_rd903168_wr903168_loop1_atomic0` | `test_double_buffer_nz_self` | N | 1806336 | 唯一有实测基线的用例（43 120 cycle，12top） |
| `af02` | `nz_req128_stride512_tsize31744_rd888832_wr888832_loop1_atomic0` | `test_double_buffer_nz_self` | N | 3555328 |  |
| `af03` | `nz_req64_stride512_tsize31744_rd888832_wr888832_loop1_atomic0` | `test_double_buffer_nz_self` | N | 7110656 |  |
| `g01` | `nz_req256_stride512_tsize64512_rd516096_wr516096_loop4_atomic0` | `test_double_buffer_nz_self` | Y | 1032192 |  |
| `g02` | `nz_req128_stride512_tsize31744_rd507904_wr507904_loop4_atomic0` | `test_double_buffer_nz_self` | Y | 2031616 |  |
| `bl00` | `req512_stride4096_rd196608_wr0_loop10_atomic0` | `test_aic_access_v310_self` | Y | 1572864 |  |
| `bl01` | `req256_stride256_rd196608_wr0_loop10_atomic0` | `test_aic_access_v310_self` | Y | 196608 |  |
| `bl04` | `req64_stride4096_rd196608_wr0_loop10_atomic0` | `test_aic_access_v310_self` | Y | 12582912 |  |
| `b02` | `req256_stride4096_rd196608_wr0_loop10_atomic0` | `test_aic_access_v310_self` | Y | 3145728 |  |
| `b03` | `req128_stride4096_rd196608_wr0_loop10_atomic0` | `test_aic_access_v310_self` | Y | 6291456 |  |
| `o05` | `nd_tsize32768_rd786432_wr0_d256_srcd512_loop4_atomic0` | `test_double_buffer_ndnz_v3_self` | Y | 1572864 |  |
| `m11` | `nz_req128_srcd512_tsize131072_rd262144_wr0_cuttype1_loop8_atomic0` | `test_double_buffer_nz_v2_self` | Y | 262144 |  |
| `ll17` | `nz_req128_srcd262144_tsize131072_rd1835008_wr0_cuttype1_loop1_atomic0` | `test_double_buffer_nz_v2_self` | N | 7340032 | 声明 840 MB 数据区 |
| `d07` | `req256_stride256_rd0_wr1572864_loop1_atomic0` | `test_aic_access_v310_self` | N | 1572864 |  |
| `d08` | `req256_stride4096_rd0_wr1572864_loop1_atomic0` | `test_aic_access_v310_self` | N | 25165824 | 声明 2.75 GB 数据区（最大） |
| `e06` | `req256_stride4096_rd0_wr1048576_loop1_atomic0` | `test_aic_access_v310_self` | Y | 16777216 |  |
| `e07` | `req128_stride4096_rd0_wr524288_loop1_atomic0` | `test_aic_access_v310_self` | Y | 16777216 |  |

---

## 1. 用例族分析

### 1.1 af 族（`test_double_buffer_nz_self`，1:1 读写，无 warmup）

| ID | req | stride | tsize | rd / block | wr / block | loop | 每 block tile 数（rd/tsize） | 每 block 字节 |
|----|-----|--------|-------|------------|------------|------|------------------------------|---------------|
| `af01` | 256 | 512 | 64512 | 903168 | 903168 | 1 | 14 | 1806336 |
| `af02` | 128 | 512 | 31744 | 888832 | 888832 | 1 | 28 | 3555328 |
| `af03` | 64 | 512 | 31744 | 888832 | 888832 | 1 | 28 | 7110656 |

- 三者 `stride=512`、`rd=wr`、`loop=1`、`atomic=0` 相同；变化的是 `req`（256/128/64）和 `tsize`（af01 为 64512，af02/af03 同为 31744），即 **NZ 排布下的请求粒度扫描**。af01 每 tile 126 个请求（64512/512），af02/af03 每 tile 62 个请求；每 block tile 数 14 / 28 / 28。
- 同族 `af00` 为 `req512/tsize130048/rd=wr=910336/loop1`，bin 与三者同一 md5（同内核）。`copy_case.sh` 的 L2C 列表只点 af01–af03，af00 只存在于本包。
- 声明数据区（slot0 `size`）依次为 af01 216760320 B、af02 426639360 B、af03 853278720 B（每 block 1.73 / 3.39 / 6.78 MB，af03 最大）；输出地址 af01 `0x90d9d70000`，af02/af03 同为 `0x90d96e0000`。
- 实测基线只有 af01：`AF01_L2_REPORT.md` 记录 43 120 cycle、L2 TAG hit 37 + Dir hit 21 + Miss 321 489（命中率 0.018%）、HBM 读 423 360×256 B = 108 380 160 B（= 120 × 903168）、HBM 写 9 227×256 B = 2 362 112 B。af02/af03 的期望值未记录，可在 ESL 上以同命令各跑一次生成基线。
- 三个用例的 `[BIN]` md5 相同，运行的是同一份内核二进制，差异只在参数。`AF01_L2_REPORT.md` §4 的旧 ISA 补丁是否适用于本工程 6top 侧待确认。

### 1.2 g 族（`test_double_buffer_nz_self`，1:1 读写，**带 warmup**）

| ID | req | stride | tsize | rd / block | wr / block | loop | 每 block tile 数 | 每 block 字节 | 输出地址 |
|----|-----|--------|-------|------------|------------|------|-----------------|---------------|----------|
| `g01` | 256 | 512 | 64512 | 516096 | 516096 | 4 | 8 | 1032192 | `0x90cec40000` |
| `g02` | 128 | 512 | 31744 | 507904 | 507904 | 4 | 16 | 2031616 | `0x90ce880000` |

- 与 af 族的差别：**`loop=4`**（af 是 1），**warmup 任务先跑一遍同形状负载**。g01 的 req/tsize 与 af01 相同、g02 与 af02 相同；g01 `rd` 516096（af01 的 57%）、g02 `rd` 507904（af02 的 57%），即每 block 的 tile 数从 14→8、28→16。
- warmup 与 self 的数据形状完全相同（size/req/stride/tsize/rd/wr 一致），只有 `title`、`hbm_para_addr = 0x9088000000` 以及 slot7 由 `0x4` 改为 `0x1` 不同；warmup 与 self 的 bin md5 相同。作用是先把 L2 填热，使 self 段统计到的命中率是稳态值。
- self 的 slot7 = `0x4`，warmup 的 slot7 = `0x1`；在 `test_double_buffer_nz_self.cce` 中 slot7 对应 `block_offset`（非 0 时按 `block_idx × (num_req × req_stride / 2)` 偏移 `tensor_a`/`tensor_c`）。两值都不为 0，所以**两者都会做块间偏移**，只是偏移方式/数量不同；warmup 是否覆盖 self 的同一地址集需要确认（列在 §3 审视清单）。
- 与 g00/g03 对比：g00 `req512/tsize130048/rd=wr=520192/loop4`，g03 `req64/tsize31744/rd=wr=507904/loop4`——g 族是 **NZ 请求粒度的 4 档扫描**（512/256/128/64）。

### 1.3 b 族与 bl 族（`test_aic_access_v310_self`，**只读**，`wr=0`，**带 warmup**）

| ID | req | stride | rd / block | loop | instr_offset | 每 block burst 数 | 每 block 字节 | 备注 |
|----|-----|--------|------------|------|--------------|-------------------|---------------|------|
| `b02` | 256 | 4096 | 196608 | 10 | `0x80000` | 768 | 3145728 | |
| `b03` | 128 | 4096 | 196608 | 10 | `0x100000` | 1536 | 6291456 | |
| `bl00` | 512 | 4096 | 196608 | 10 | `0x40000` | 384 | 1572864 | |
| `bl01` | 256 | 256 | 196608 | 10 | `0x8000` | 768 | 196608 | |
| `bl04` | 64 | 4096 | 196608 | 10 | `0x200000` | 3072 | 12582912 | |

- 这 5 个用例的 `rd_size_per_block` 都等于 196608，差异在 **`req` 大小**：512 / 256 / 256 / 256 / 64；`stride` 为 4096（b02/b03/bl00/bl04）或 256（bl01）；`loop=10` 相同。它们在 toml 里声明的 `size` 从 `0x1680000`（bl01，1.5 MB）到 `0x5a000000`（bl04，1.5 GB），这是 baselib 为覆盖 120 个块 × 10 次循环的地址空间所做的**保守声明**，不是实际流量；实际每 block 流量 = `rd_size_per_block × loop = 196608 × 10`（b 族的读写顺序由内核决定）。
- 目录名里的 `bl` 前缀与 `b` 前缀**访问形状可以完全相同**：`bl01` 与 `b01` 参数一致（`req256/stride256/rd196608/loop10`），`bl00/bl04` 也与 `b00/b04` 一致；区别只在 `sim_start.sh` 的匹配分支：`bl*` 命中 `bl|ol|sl` → `ROC_en; ROC_alway_hit_en`（**开 L1.5 且 always hit**），`b*` 命中 `b|e|g|m|o|d` → `ROC_dis; ROC_alway_hit_dis`（**关 L1.5**）；`bl*` 的 bin 与 b* 同 md5，**`bl` 与 `b` 是同一访问形状、不同 L1.5 配置的对照**。用例目录本身不含该配置，需靠启动脚本注入（§3 第 11 条）。
- `instruction_offset`（slot7）：b02 `0x80000`、b03 `0x100000`、bl00 `0x40000`、bl01 `0x8000`、bl04 `0x200000`。内核 `num_burst_rd = rd_size_per_instr / burst_len`，`num_loop = rd_size_per_block / rd_size_per_instr`；这 5 个用例 `rd_size_per_instr = 0x8000 = 32768`、`rd_size_per_block = 0x30000 = 196608`，所以 **`num_loop = 6`**：每个 block 发 **6 条**读指令，每条 `num_burst = 32768 / burst_len`（bl00 64、b02 128、b03 256、bl01 128、bl04 512），指令间按 `instruction_offset` 递进，再由 `repeats = loop = 10` 重复 10 轮。例：b02 ⇒ 6 条指令 × 128 burst = 768 burst × 256 B = 196608 B/block/轮。
- 【已验证】`instruction_offset` 有两种写法都成立：`stride × num_burst / 6`，以及 `num_loop × stride / 6`；由于本组 `num_loop = 6`，二者等价于 `instruction_offset = stride`（b02/bl00/bl04 `0x1000` → 512 KB / 256 KB / 2 MB，bl01 `0x100` → 32 KB）。6 条读指令首尾相接正好覆盖 6 倍步长，`repeats=10` 时相邻轮只跳过 1 倍步长，重叠 5/6。外部实现应按“块内 6 条指令、指令间步进 + `instruction_offset` 跳转、轮间再跳 `instruction_offset`”建模型，不能把 10 轮当作 10 块不相交区域。
- 与 b00/b04/b01 对比：b00 `req512/stride4096/rd196608/loop10`，b04/b01 同形状，说明 b 族按目录名分段：b00–b05 只读 `req` 32–512 扫描、b06–b11 只写、b12–b17 只写 + `atomic1`、b18–b33 是不同 `rd`/`wr` 量级（如 b18 `rd524288/loop1`）。

### 1.4 o 族（`test_double_buffer_ndnz_v3_self`，ND↔NZ，只读，**带 warmup**）

- `o05`：`tile_size`（slot1）= 32768、`tile_offset`（slot2）= 256、`d_value`（slot3）= 256、`src_d`（slot4）= 512、`read_size_per_block`（slot5）= 786432、`write_size_per_block`（slot6）= 0、`repeats`（slot7）= 4、`block_per_group`（slot8）= 1、`k_cut_size`（slot10）= 1、`cut_type`（slot11）= 1。
- 每 block 读 786432 B = 24 个 `tile_size=32768` tile，`repeats=4` 时实际迭代数 = 内核 `num_tiles × repeats`；`wr=0`，只读。
- o 族的组织方式（`ls mbtest_o*` 已核对）：o00–o19 是只读、`rd=786432`、`srcd512`、`loop4`，**`d_value × tsize` 二维扫描**（d512/d256/d128/d64 × tsize 32768/49152/65536/98304/131072，5 个一档）；o05 是 **d256 档第一格**（`tsize=32768`）。o20–o28 是只写（`rd0/wr786432`），o29 起换成其它 `srcd`。
- `test_double_buffer_ndnz_v3_self.bin` 在 o 族等 90 个目录中共用同一 md5。

### 1.5 m 族与 ll 族（`test_double_buffer_nz_v2_self`，只读，`cut_type` 切分）

| ID | d_value | req_stride(slot2) | tsize(rd_tile) | wr_tile | rd / block | wr / block | loop | src_d(slot10) | cut_type(slot11) | 每 block 字节 | warmup |
|----|---------|-------------------|----------------|---------|------------|------------|------|---------------|------------------|---------------|--------|
| `m11` | 128 | 128 | 131072 | 8192 | 262144 | 0 | 8 | 512 | 1 | 262144 | Y |
| `ll17` | 128 | 512 | 131072 | 131072 | 1835008 | 0 | 1 | 262144 | 1 | 7340032 | N |

- `ll17`：`src_d = 262144`、`cut_type = 1`（横向切）、`rd = 1835008`、每 tile 131072 = 1 MB、`loop = 1`、无 warmup；`wr = 0` 只读。
- `m11`：`src_d = 512`、`cut_type = 1`、`rd = 262144`、`wr = 0`、`loop = 8`、带 warmup。同族 m10/m11/m12/m13/m14 的 `req/srcd/rd/loop/cuttype` 完全一致，只有 `tsize` 不同（`65536 / 131072 / 16384 / 32768 / 65536`），且 `req` 成对：m10/m11 为 128、m12/m13/m14 为 64——即 **m 族 = `tsize` 档位扫描**（m11 是 128 B 请求下、`rd/block = 262144` 的 256 KB 档）。
- 二者 bin 相同（`88b252cf…`），差别全在参数：`rd` 7 倍、`src_d` 512 倍、`loop` 8 倍、warmup 有/无。
- 官方分类：`ll17` 在 `copy_case.sh` 的 HBM 列表、`m11` 在 L2C 列表；但两者在本包落在 `L2C_microbench/` 和根目录（`HBM_microbench/` 只有 a/f/l），**实际拷入工程的路径以 `microbench_all/mbtest_ll17_*` 为准**。

### 1.6 d 族与 e 族（`test_aic_access_v310_self`，**只写**，`rd=0`）

| ID | req | stride | wr / block | loop | instr_offset | 每 block burst 数 | 每 block 字节 | 输出地址 | warmup |
|----|-----|--------|------------|------|--------------|-------------------|---------------|----------|:------:|
| `d07` | 256 | 256 | 1572864 | 1 | `0x2000` | 6144 | 1572864 | `0x90c0000000` | N |
| `d08` | 256 | 4096 | 1572864 | 1 | `0x20000` | 6144 | 25165824 | `0x90c0000000` | N |
| `e06` | 256 | 4096 | 1048576 | 1 | `0x20000` | 4096 | 16777216 | `0x90c0000000` | Y |
| `e07` | 128 | 4096 | 524288 | 1 | `0x40000` | 4096 | 16777216 | `0x90c0000000` | Y |

- `d07` 与 `d08` 只差 `stride`（256 vs 4096），用于对比 **写步长** 对 L2 写分配 / 合并的影响。声明数据区 `size` 分别为 `0xb400000`（180 MB）与 `0xb4000000`（2.75 GB），即 d08 声明了 16 倍大的输出区域，是 17 个用例中声明输出区最大的用例。
- `e06`/`e07` 每 block 写 1048576 / 524288 B，但 toml 里 `size` 都是 `0x78000000`（120 block × 16 MB），属于 baselib 的保守声明。
- e06、e07 的 warmup 与其他族不同：`size` 缩小为 `0xf000000`（e06）/ `0x7800000`（e07），输出改到 `0x91b0000000`，且在 `[BIN]` 里改用 `test_aic_access_v310_warmup.bin` @ `0x9048000000`（与 self 的 `test_aic_access_v310_self.bin` @ `0x9040000000` 不重叠）。【已验证】该 `_warmup.bin` 与 `_self.bin` 的 md5 相同（`893e0318…`），所以**代码相同、只是载入地址不同**。warmup 的访存形状与 self 不同，不能按“self 的缩小版”理解，需要确认它的具体参数（列在 §3）。
- 注意：d07/d08/e06/e07 的 `output_para_array` 地址都等于 `0x90c0000000`（与 `input` 基址相同），即 **写回输入区本身（in-place 写）**；而 `input_para_array` 里其它 slot 只承载标量。外部实现要按“输出基址 = 输入基址”处理，不能假设输出是独立缓冲区。
- d07/d08 是本包里 d 族的**只写**用例（`wr>0, rd=0`）；同族 d00/d01/d02 等则是**只读**（`rd>0, wr=0`），例如 d00 `req512/stride4096/rd1835008/wr0/loop1`。因此 d 族不能笼统描述成“只读”或“只写”，需按用例号区分。


---

## 2. 逐用例描述

> 每个用例给出目录、内核、SQ、参数块、数据区、输入/输出地址、参数槽表、warmup 与内核行为。
> 各内核签名对应的完整参数列表见 [附录 A](#附录-a内核参数表)；SRAM 位置约定见 [附录 B](#附录-bsram-分区)。
> 参数槽的 `addr` 是标量时按 hex 直接读；与内核入参的对应关系由 `*.cce` 函数签名推得，凡不唯一/不可判定处写“待确认”，已汇总到 §3。

### 2.1 `af01`

- **目录**：`mbtest_af01_nz_req256_stride512_tsize64512_rd903168_wr903168_loop1_atomic0`
- **内核**：`test_double_buffer_nz_self.bin` @ `0x9040000000`，19 个入参（目录内附同源 `.S` / `.cce`）
- **SQ**：`mb_test_self`(id=0)
- **`title` / `hbm_para_addr`**：`af01_self` / `0x9080000000`
- **参数块**：19 项（`para_offset` 0–18），共 152 B；参数块地址 = `hbm_para_addr + 8 × para_offset`
- **数据区（声明）**：`0xceb8000` = 216760320 B = 120 block × 1806336 B/block
- **输入 / 输出**：输入基址 `0x90c0000000`（`para_type=0`）；输出 `0x90d9d70000`（`para_offset=18`, `para_type=0`）

**定位**：NZ 读-改-写（1:1）baseline：最常见的 L2 冷 miss / clean-evict 基线，`AF01_L2_REPORT.md` 有完整实测。

<details><summary>参数槽表（`para_offset` → `addr` → 内核入参）</summary>

| para_offset | addr | 内核入参 |
|-------------|------|----------|
| 0 | `0x90c0000000` | `tensor_a`（输入基址） |
| 1 | `0x100` | req |
| 2 | `0x200` | stride |
| 3 | `0xfc00` | rd tsize |
| 4 | `0xfc00` | wr tsize |
| 5 | `0xdc800` | rd / block |
| 6 | `0xdc800` | wr / block |
| 7 | `0x1` | loop |
| 8 | `0x1` | block_offset |
| 9 | `0x0` | atomic |
| 10 | `0x200` | `src_d`（已废弃，内核仅注释声明、不使用；值 = slot2 `stride`） |
| 11 | `0x1` | cur_type（已废弃，填 1） |
| 12 | `0x78` | `compute_division`（0x78 = 120 = block_dim） |
| 13 | `0x1` | 1 |
| 14 | `0x8` | 0x8 |
| 15 | `0x1` | 1 |
| 16 | `0x0` | 0 |
| 17 | `0x0` | 0 |
| 18 | `0x90d9d70000` | `tensor_c`（输出基址） |

</details>

**warmup 任务**：无（仅 `mb_test_self`，id=0）。

**内核行为**：NZ 输入；`L1_A_BUF0/BUF1` 双缓冲、`L0A/L0B/L0C` ping-pong；每 tile 一次 `copy_gm_to_cbuf_align_v2` 读 + 8 次 `mad`（`8/compute_division`）+ 一次 `copy_matrix_cc_to_gm` 写。

### 2.2 `af02`

- **目录**：`mbtest_af02_nz_req128_stride512_tsize31744_rd888832_wr888832_loop1_atomic0`
- **内核**：`test_double_buffer_nz_self.bin` @ `0x9040000000`，19 个入参（目录内附同源 `.S` / `.cce`）
- **SQ**：`mb_test_self`(id=0)
- **`title` / `hbm_para_addr`**：`af02_self` / `0x9080000000`
- **参数块**：19 项（`para_offset` 0–18），共 152 B；参数块地址 = `hbm_para_addr + 8 × para_offset`
- **数据区（声明）**：`0x196e0000` = 426639360 B = 120 block × 3555328 B/block
- **输入 / 输出**：输入基址 `0x90c0000000`（`para_type=0`）；输出 `0x90d96e0000`（`para_offset=18`, `para_type=0`）

**定位**：af01 的 **req 减半**（256→128）变体，tsize 同步减半；数据区 ×2。

<details><summary>参数槽表（`para_offset` → `addr` → 内核入参）</summary>

| para_offset | addr | 内核入参 |
|-------------|------|----------|
| 0 | `0x90c0000000` | `tensor_a`（输入基址） |
| 1 | `0x80` | req |
| 2 | `0x200` | stride |
| 3 | `0x7c00` | rd tsize |
| 4 | `0x7c00` | wr tsize |
| 5 | `0xd9000` | rd / block |
| 6 | `0xd9000` | wr / block |
| 7 | `0x1` | loop |
| 8 | `0x1` | block_offset |
| 9 | `0x0` | atomic |
| 10 | `0x200` | `src_d`（已废弃，内核仅注释声明、不使用；值 = slot2 `stride`） |
| 11 | `0x1` | cur_type（已废弃，填 1） |
| 12 | `0x78` | `compute_division`（0x78 = 120 = block_dim） |
| 13 | `0x1` | 1 |
| 14 | `0x8` | 0x8 |
| 15 | `0x1` | 1 |
| 16 | `0x0` | 0 |
| 17 | `0x0` | 0 |
| 18 | `0x90d96e0000` | `tensor_c`（输出基址） |

</details>

**warmup 任务**：无（仅 `mb_test_self`，id=0）。

**内核行为**：NZ 输入；`L1_A_BUF0/BUF1` 双缓冲、`L0A/L0B/L0C` ping-pong；每 tile 一次 `copy_gm_to_cbuf_align_v2` 读 + 8 次 `mad`（`8/compute_division`）+ 一次 `copy_matrix_cc_to_gm` 写。

### 2.3 `af03`

- **目录**：`mbtest_af03_nz_req64_stride512_tsize31744_rd888832_wr888832_loop1_atomic0`
- **内核**：`test_double_buffer_nz_self.bin` @ `0x9040000000`，19 个入参（目录内附同源 `.S` / `.cce`）
- **SQ**：`mb_test_self`(id=0)
- **`title` / `hbm_para_addr`**：`af03_self` / `0x9080000000`
- **参数块**：19 项（`para_offset` 0–18），共 152 B；参数块地址 = `hbm_para_addr + 8 × para_offset`
- **数据区（声明）**：`0x32dc0000` = 853278720 B = 120 block × 7110656 B/block
- **输入 / 输出**：输入基址 `0x90c0000000`（`para_type=0`）；输出 `0x90d96e0000`（`para_offset=18`, `para_type=0`）

**定位**：af01 的 **req 再减半**（→64）变体，tsize 与 af02 相同；数据区再 ×2。

<details><summary>参数槽表（`para_offset` → `addr` → 内核入参）</summary>

| para_offset | addr | 内核入参 |
|-------------|------|----------|
| 0 | `0x90c0000000` | `tensor_a`（输入基址） |
| 1 | `0x40` | req |
| 2 | `0x200` | stride |
| 3 | `0x7c00` | rd tsize |
| 4 | `0x7c00` | wr tsize |
| 5 | `0xd9000` | rd / block |
| 6 | `0xd9000` | wr / block |
| 7 | `0x1` | loop |
| 8 | `0x1` | block_offset |
| 9 | `0x0` | atomic |
| 10 | `0x200` | `src_d`（已废弃，内核仅注释声明、不使用；值 = slot2 `stride`） |
| 11 | `0x1` | cur_type（已废弃，填 1） |
| 12 | `0x78` | `compute_division`（0x78 = 120 = block_dim） |
| 13 | `0x1` | 1 |
| 14 | `0x8` | 0x8 |
| 15 | `0x1` | 1 |
| 16 | `0x0` | 0 |
| 17 | `0x0` | 0 |
| 18 | `0x90d96e0000` | `tensor_c`（输出基址） |

</details>

**warmup 任务**：无（仅 `mb_test_self`，id=0）。

**内核行为**：NZ 输入；`L1_A_BUF0/BUF1` 双缓冲、`L0A/L0B/L0C` ping-pong；每 tile 一次 `copy_gm_to_cbuf_align_v2` 读 + 8 次 `mad`（`8/compute_division`）+ 一次 `copy_matrix_cc_to_gm` 写。

### 2.4 `g01`

- **目录**：`mbtest_g01_nz_req256_stride512_tsize64512_rd516096_wr516096_loop4_atomic0`
- **内核**：`test_double_buffer_nz_self.bin` @ `0x9040000000`，19 个入参（目录内附同源 `.S` / `.cce`）
- **SQ**：`mb_test_warmup`(id=0), `mb_test_self`(id=1)
- **`title` / `hbm_para_addr`**：`g01_self` / `0x9080000000`
- **参数块**：19 项（`para_offset` 0–18），共 152 B；参数块地址 = `hbm_para_addr + 8 × para_offset`
- **数据区（声明）**：`0x7620000` = 123863040 B = 120 block × 1032192 B/block
- **输入 / 输出**：输入基址 `0x90c0000000`（`para_type=0`）；输出 `0x90cec40000`（`para_offset=18`, `para_type=0`）

**定位**：af01 形状的 **loop=4 + warmup** 版本，`rd` 降为 516096（每 block 8 tile），用来测 **warmup 之后的稳态 L2 行为**。

<details><summary>参数槽表（`para_offset` → `addr` → 内核入参）</summary>

| para_offset | addr | 内核入参 |
|-------------|------|----------|
| 0 | `0x90c0000000` | `tensor_a`（输入基址） |
| 1 | `0x100` | req |
| 2 | `0x200` | stride |
| 3 | `0xfc00` | rd tsize |
| 4 | `0xfc00` | wr tsize |
| 5 | `0x7e000` | rd / block |
| 6 | `0x7e000` | wr / block |
| 7 | `0x4` | loop |
| 8 | `0x1` | block_offset |
| 9 | `0x0` | atomic |
| 10 | `0x200` | `src_d`（已废弃，内核仅注释声明、不使用；值 = slot2 `stride`） |
| 11 | `0x1` | cur_type（已废弃，填 1） |
| 12 | `0x78` | `compute_division`（0x78 = 120 = block_dim） |
| 13 | `0x1` | 1 |
| 14 | `0x8` | 0x8 |
| 15 | `0x1` | 1 |
| 16 | `0x0` | 0 |
| 17 | `0x0` | 0 |
| 18 | `0x90cec40000` | `tensor_c`（输出基址） |

</details>

**warmup 任务**：`g01_warmup`（SQ id=0，先于 self）

- 参数块 `hbm_para_addr = 0x9088000000`；bin `test_double_buffer_nz_self.bin` @ `0x9040000000`
- 与 self 的差异：slot 7 `0x4` → `0x1`
- 作用：正式统计前预热 L2；带宽、命中率统计只取 self 段（`parse_log.py`、`device.py` 的 warmup 处理）。

**内核行为**：NZ 输入；`L1_A_BUF0/BUF1` 双缓冲、`L0A/L0B/L0C` ping-pong；每 tile 一次 `copy_gm_to_cbuf_align_v2` 读 + 8 次 `mad`（`8/compute_division`）+ 一次 `copy_matrix_cc_to_gm` 写。

### 2.5 `g02`

- **目录**：`mbtest_g02_nz_req128_stride512_tsize31744_rd507904_wr507904_loop4_atomic0`
- **内核**：`test_double_buffer_nz_self.bin` @ `0x9040000000`，19 个入参（目录内附同源 `.S` / `.cce`）
- **SQ**：`mb_test_warmup`(id=0), `mb_test_self`(id=1)
- **`title` / `hbm_para_addr`**：`g02_self` / `0x9080000000`
- **参数块**：19 项（`para_offset` 0–18），共 152 B；参数块地址 = `hbm_para_addr + 8 × para_offset`
- **数据区（声明）**：`0xe880000` = 243793920 B = 120 block × 2031616 B/block
- **输入 / 输出**：输入基址 `0x90c0000000`（`para_type=0`）；输出 `0x90ce880000`（`para_offset=18`, `para_type=0`）

**定位**：af02 形状的 loop=4 + warmup 版本，`rd` 降为 507904（16 tile）。

<details><summary>参数槽表（`para_offset` → `addr` → 内核入参）</summary>

| para_offset | addr | 内核入参 |
|-------------|------|----------|
| 0 | `0x90c0000000` | `tensor_a`（输入基址） |
| 1 | `0x80` | req |
| 2 | `0x200` | stride |
| 3 | `0x7c00` | rd tsize |
| 4 | `0x7c00` | wr tsize |
| 5 | `0x7c000` | rd / block |
| 6 | `0x7c000` | wr / block |
| 7 | `0x4` | loop |
| 8 | `0x1` | block_offset |
| 9 | `0x0` | atomic |
| 10 | `0x200` | `src_d`（已废弃，内核仅注释声明、不使用；值 = slot2 `stride`） |
| 11 | `0x1` | cur_type（已废弃，填 1） |
| 12 | `0x78` | `compute_division`（0x78 = 120 = block_dim） |
| 13 | `0x1` | 1 |
| 14 | `0x8` | 0x8 |
| 15 | `0x1` | 1 |
| 16 | `0x0` | 0 |
| 17 | `0x0` | 0 |
| 18 | `0x90ce880000` | `tensor_c`（输出基址） |

</details>

**warmup 任务**：`g02_warmup`（SQ id=0，先于 self）

- 参数块 `hbm_para_addr = 0x9088000000`；bin `test_double_buffer_nz_self.bin` @ `0x9040000000`
- 与 self 的差异：slot 7 `0x4` → `0x1`
- 作用：正式统计前预热 L2；带宽、命中率统计只取 self 段（`parse_log.py`、`device.py` 的 warmup 处理）。

**内核行为**：NZ 输入；`L1_A_BUF0/BUF1` 双缓冲、`L0A/L0B/L0C` ping-pong；每 tile 一次 `copy_gm_to_cbuf_align_v2` 读 + 8 次 `mad`（`8/compute_division`）+ 一次 `copy_matrix_cc_to_gm` 写。

### 2.6 `bl00`

- **目录**：`mbtest_bl00_req512_stride4096_rd196608_wr0_loop10_atomic0`
- **内核**：`test_aic_access_v310_self.bin` @ `0x9040000000`，24 个入参（目录内附同源 `.S` / `.cce`）
- **SQ**：`mb_test_warmup`(id=0), `mb_test_self`(id=1)
- **`title` / `hbm_para_addr`**：`bl00_self` / `0x9080000000`
- **参数块**：24 项（`para_offset` 0–23），共 192 B；参数块地址 = `hbm_para_addr + 8 × para_offset`
- **数据区（声明）**：`0xb400000` = 188743680 B = 120 block × 1572864 B/block
- **输入 / 输出**：输入基址 `0x90c0000000`（`para_type=0`）；输出 `0x90c1e00000`（`para_offset=23`, `para_type=0`）

**定位**：只读、`req512` 的 bl 对照组（`sim_start.sh` 对 `bl*` 走“开 L1.5 且 always hit”分支，见 §3 第 11 条）。

<details><summary>参数槽表（`para_offset` → `addr` → 内核入参）</summary>

| para_offset | addr | 内核入参 |
|-------------|------|----------|
| 0 | `0x90c0000000` | `tensor_a`（输入基址） |
| 1 | `0x200` | req |
| 2 | `0x1000` | stride |
| 3 | `0x30000` | rd / block |
| 4 | `0x0` | wr / block |
| 5 | `0x8000` | rd_size_per_instr |
| 6 | `0x2000` | wr_size_per_instr |
| 7 | `0x40000` | instr_offset |
| 8 | `0xa` | loop |
| 9 | `0x0` | atomic |
| 10 | `0x0` | barrier_all |
| 11 | `0x78` | block_dim |
| 12 | `0x1` | group_offset |
| 13 | `0x0` | block_offset_en |
| 14 | `0x0` | group_offset |
| 15 | `0x1` | stride_backward_en |
| 16 | `0x200` | stride_backward_unit（= `stride`） |
| 17 | `0x0` | shift_block |
| 18 | `0x0` | loop1_stride |
| 19 | `0x0` | pre_allocate |
| 20 | `0x0` | rd_l2_cache_hint |
| 21 | `0x0` | wr_l2_cache_hint |
| 22 | `0x0` | half_shift |
| 23 | `0x90c1e00000` | `tensor_c`（输出基址） |

</details>

**warmup 任务**：`bl00_warmup`（SQ id=0，先于 self）

- 参数块 `hbm_para_addr = 0x9088000000`；bin `test_aic_access_v310_self.bin` @ `0x9040000000`
- 与 self 的差异：slot 8 `0xa` → `0x1`
- 作用：正式统计前预热 L2；带宽、命中率统计只取 self 段（`parse_log.py`、`device.py` 的 warmup 处理）。

**内核行为**：通用 GM 访问内核：`copy_gm_to_cbuf_align_v2` 读入 L1，`copy_matrix_cc_to_gm` 从 L0C 写出；可选 `loop1_stride`（指令级 multi-tile）、`stride_backward`、`block_per_group`/`group_offset`、`half_shift`（1：奇偶块远近交替；2：半核空跑）、`barrier_all`。

### 2.7 `bl01`

- **目录**：`mbtest_bl01_req256_stride256_rd196608_wr0_loop10_atomic0`
- **内核**：`test_aic_access_v310_self.bin` @ `0x9040000000`，24 个入参（目录内附同源 `.S` / `.cce`）
- **SQ**：`mb_test_warmup`(id=0), `mb_test_self`(id=1)
- **`title` / `hbm_para_addr`**：`bl01_self` / `0x9080000000`
- **参数块**：24 项（`para_offset` 0–23），共 192 B；参数块地址 = `hbm_para_addr + 8 × para_offset`
- **数据区（声明）**：`0x1680000` = 23592960 B = 120 block × 196608 B/block
- **输入 / 输出**：输入基址 `0x90c0000000`（`para_type=0`）；输出 `0x90c1680000`（`para_offset=23`, `para_type=0`）

**定位**：只读、`req256/stride256`（同 b01 形状）的 bl 对照组。

<details><summary>参数槽表（`para_offset` → `addr` → 内核入参）</summary>

| para_offset | addr | 内核入参 |
|-------------|------|----------|
| 0 | `0x90c0000000` | `tensor_a`（输入基址） |
| 1 | `0x100` | req |
| 2 | `0x100` | stride |
| 3 | `0x30000` | rd / block |
| 4 | `0x0` | wr / block |
| 5 | `0x8000` | rd_size_per_instr |
| 6 | `0x2000` | wr_size_per_instr |
| 7 | `0x8000` | instr_offset |
| 8 | `0xa` | loop |
| 9 | `0x0` | atomic |
| 10 | `0x0` | barrier_all |
| 11 | `0x78` | block_dim |
| 12 | `0x1` | group_offset |
| 13 | `0x0` | block_offset_en |
| 14 | `0x0` | group_offset |
| 15 | `0x1` | stride_backward_en |
| 16 | `0x100` | stride_backward_unit（= `stride`） |
| 17 | `0x0` | shift_block |
| 18 | `0x0` | loop1_stride |
| 19 | `0x0` | pre_allocate |
| 20 | `0x0` | rd_l2_cache_hint |
| 21 | `0x0` | wr_l2_cache_hint |
| 22 | `0x0` | half_shift |
| 23 | `0x90c1680000` | `tensor_c`（输出基址） |

</details>

**warmup 任务**：`bl01_warmup`（SQ id=0，先于 self）

- 参数块 `hbm_para_addr = 0x9088000000`；bin `test_aic_access_v310_self.bin` @ `0x9040000000`
- 与 self 的差异：slot 8 `0xa` → `0x1`
- 作用：正式统计前预热 L2；带宽、命中率统计只取 self 段（`parse_log.py`、`device.py` 的 warmup 处理）。

**内核行为**：通用 GM 访问内核：`copy_gm_to_cbuf_align_v2` 读入 L1，`copy_matrix_cc_to_gm` 从 L0C 写出；可选 `loop1_stride`（指令级 multi-tile）、`stride_backward`、`block_per_group`/`group_offset`、`half_shift`（1：奇偶块远近交替；2：半核空跑）、`barrier_all`。

### 2.8 `bl04`

- **目录**：`mbtest_bl04_req64_stride4096_rd196608_wr0_loop10_atomic0`
- **内核**：`test_aic_access_v310_self.bin` @ `0x9040000000`，24 个入参（目录内附同源 `.S` / `.cce`）
- **SQ**：`mb_test_warmup`(id=0), `mb_test_self`(id=1)
- **`title` / `hbm_para_addr`**：`bl04_self` / `0x9080000000`
- **参数块**：24 项（`para_offset` 0–23），共 192 B；参数块地址 = `hbm_para_addr + 8 × para_offset`
- **数据区（声明）**：`0x5a000000` = 1509949440 B = 120 block × 12582912 B/block
- **输入 / 输出**：输入基址 `0x90c0000000`（`para_type=0`）；输出 `0x90cf000000`（`para_offset=23`, `para_type=0`）

**定位**：只读、`req64` 的 bl 对照组（开 L1.5 且 always hit），**声明数据区 1.5 GB**，是本组地址跨度最大的一个。

<details><summary>参数槽表（`para_offset` → `addr` → 内核入参）</summary>

| para_offset | addr | 内核入参 |
|-------------|------|----------|
| 0 | `0x90c0000000` | `tensor_a`（输入基址） |
| 1 | `0x40` | req |
| 2 | `0x1000` | stride |
| 3 | `0x30000` | rd / block |
| 4 | `0x0` | wr / block |
| 5 | `0x8000` | rd_size_per_instr |
| 6 | `0x2000` | wr_size_per_instr |
| 7 | `0x200000` | instr_offset |
| 8 | `0xa` | loop |
| 9 | `0x0` | atomic |
| 10 | `0x0` | barrier_all |
| 11 | `0x78` | block_dim |
| 12 | `0x1` | group_offset |
| 13 | `0x0` | block_offset_en |
| 14 | `0x0` | group_offset |
| 15 | `0x1` | stride_backward_en |
| 16 | `0x40` | stride_backward_unit（= `stride`） |
| 17 | `0x0` | shift_block |
| 18 | `0x0` | loop1_stride |
| 19 | `0x0` | pre_allocate |
| 20 | `0x0` | rd_l2_cache_hint |
| 21 | `0x0` | wr_l2_cache_hint |
| 22 | `0x0` | half_shift |
| 23 | `0x90cf000000` | `tensor_c`（输出基址） |

</details>

**warmup 任务**：`bl04_warmup`（SQ id=0，先于 self）

- 参数块 `hbm_para_addr = 0x9088000000`；bin `test_aic_access_v310_self.bin` @ `0x9040000000`
- 与 self 的差异：slot 8 `0xa` → `0x1`
- 作用：正式统计前预热 L2；带宽、命中率统计只取 self 段（`parse_log.py`、`device.py` 的 warmup 处理）。

**内核行为**：通用 GM 访问内核：`copy_gm_to_cbuf_align_v2` 读入 L1，`copy_matrix_cc_to_gm` 从 L0C 写出；可选 `loop1_stride`（指令级 multi-tile）、`stride_backward`、`block_per_group`/`group_offset`、`half_shift`（1：奇偶块远近交替；2：半核空跑）、`barrier_all`。

### 2.9 `b02`

- **目录**：`mbtest_b02_req256_stride4096_rd196608_wr0_loop10_atomic0`
- **内核**：`test_aic_access_v310_self.bin` @ `0x9040000000`，24 个入参（目录内附同源 `.S` / `.cce`）
- **SQ**：`mb_test_warmup`(id=0), `mb_test_self`(id=1)
- **`title` / `hbm_para_addr`**：`b02_self` / `0x9080000000`
- **参数块**：24 项（`para_offset` 0–23），共 192 B；参数块地址 = `hbm_para_addr + 8 × para_offset`
- **数据区（声明）**：`0x16800000` = 377487360 B = 120 block × 3145728 B/block
- **输入 / 输出**：输入基址 `0x90c0000000`（`para_type=0`）；输出 `0x90c3c00000`（`para_offset=23`, `para_type=0`）

**定位**：只读、`req256/stride4096`，属于 b 族“按 req 扫只读”的第 3 档。

<details><summary>参数槽表（`para_offset` → `addr` → 内核入参）</summary>

| para_offset | addr | 内核入参 |
|-------------|------|----------|
| 0 | `0x90c0000000` | `tensor_a`（输入基址） |
| 1 | `0x100` | req |
| 2 | `0x1000` | stride |
| 3 | `0x30000` | rd / block |
| 4 | `0x0` | wr / block |
| 5 | `0x8000` | rd_size_per_instr |
| 6 | `0x2000` | wr_size_per_instr |
| 7 | `0x80000` | instr_offset |
| 8 | `0xa` | loop |
| 9 | `0x0` | atomic |
| 10 | `0x0` | barrier_all |
| 11 | `0x78` | block_dim |
| 12 | `0x1` | group_offset |
| 13 | `0x0` | block_offset_en |
| 14 | `0x0` | group_offset |
| 15 | `0x1` | stride_backward_en |
| 16 | `0x100` | stride_backward_unit（= `stride`） |
| 17 | `0x0` | shift_block |
| 18 | `0x0` | loop1_stride |
| 19 | `0x0` | pre_allocate |
| 20 | `0x0` | rd_l2_cache_hint |
| 21 | `0x0` | wr_l2_cache_hint |
| 22 | `0x0` | half_shift |
| 23 | `0x90c3c00000` | `tensor_c`（输出基址） |

</details>

**warmup 任务**：`b02_warmup`（SQ id=0，先于 self）

- 参数块 `hbm_para_addr = 0x9088000000`；bin `test_aic_access_v310_self.bin` @ `0x9040000000`
- 与 self 的差异：slot 8 `0xa` → `0x1`
- 作用：正式统计前预热 L2；带宽、命中率统计只取 self 段（`parse_log.py`、`device.py` 的 warmup 处理）。

**内核行为**：通用 GM 访问内核：`copy_gm_to_cbuf_align_v2` 读入 L1，`copy_matrix_cc_to_gm` 从 L0C 写出；可选 `loop1_stride`（指令级 multi-tile）、`stride_backward`、`block_per_group`/`group_offset`、`half_shift`（1：奇偶块远近交替；2：半核空跑）、`barrier_all`。

### 2.10 `b03`

- **目录**：`mbtest_b03_req128_stride4096_rd196608_wr0_loop10_atomic0`
- **内核**：`test_aic_access_v310_self.bin` @ `0x9040000000`，24 个入参（目录内附同源 `.S` / `.cce`）
- **SQ**：`mb_test_warmup`(id=0), `mb_test_self`(id=1)
- **`title` / `hbm_para_addr`**：`b03_self` / `0x9080000000`
- **参数块**：24 项（`para_offset` 0–23），共 192 B；参数块地址 = `hbm_para_addr + 8 × para_offset`
- **数据区（声明）**：`0x2d000000` = 754974720 B = 120 block × 6291456 B/block
- **输入 / 输出**：输入基址 `0x90c0000000`（`para_type=0`）；输出 `0x90c7800000`（`para_offset=23`, `para_type=0`）

**定位**：只读、`req128/stride4096`，b 族只读扫描第 4 档。

<details><summary>参数槽表（`para_offset` → `addr` → 内核入参）</summary>

| para_offset | addr | 内核入参 |
|-------------|------|----------|
| 0 | `0x90c0000000` | `tensor_a`（输入基址） |
| 1 | `0x80` | req |
| 2 | `0x1000` | stride |
| 3 | `0x30000` | rd / block |
| 4 | `0x0` | wr / block |
| 5 | `0x8000` | rd_size_per_instr |
| 6 | `0x2000` | wr_size_per_instr |
| 7 | `0x100000` | instr_offset |
| 8 | `0xa` | loop |
| 9 | `0x0` | atomic |
| 10 | `0x0` | barrier_all |
| 11 | `0x78` | block_dim |
| 12 | `0x1` | group_offset |
| 13 | `0x0` | block_offset_en |
| 14 | `0x0` | group_offset |
| 15 | `0x1` | stride_backward_en |
| 16 | `0x80` | stride_backward_unit（= `stride`） |
| 17 | `0x0` | shift_block |
| 18 | `0x0` | loop1_stride |
| 19 | `0x0` | pre_allocate |
| 20 | `0x0` | rd_l2_cache_hint |
| 21 | `0x0` | wr_l2_cache_hint |
| 22 | `0x0` | half_shift |
| 23 | `0x90c7800000` | `tensor_c`（输出基址） |

</details>

**warmup 任务**：`b03_warmup`（SQ id=0，先于 self）

- 参数块 `hbm_para_addr = 0x9088000000`；bin `test_aic_access_v310_self.bin` @ `0x9040000000`
- 与 self 的差异：slot 8 `0xa` → `0x1`
- 作用：正式统计前预热 L2；带宽、命中率统计只取 self 段（`parse_log.py`、`device.py` 的 warmup 处理）。

**内核行为**：通用 GM 访问内核：`copy_gm_to_cbuf_align_v2` 读入 L1，`copy_matrix_cc_to_gm` 从 L0C 写出；可选 `loop1_stride`（指令级 multi-tile）、`stride_backward`、`block_per_group`/`group_offset`、`half_shift`（1：奇偶块远近交替；2：半核空跑）、`barrier_all`。

### 2.11 `o05`

- **目录**：`mbtest_o05_nd_tsize32768_rd786432_wr0_d256_srcd512_loop4_atomic0`
- **内核**：`test_double_buffer_ndnz_v3_self.bin` @ `0x9040000000`，16 个入参（目录内附同源 `.S` / `.cce`）
- **SQ**：`mb_test_warmup`(id=0), `mb_test_self`(id=1)
- **`title` / `hbm_para_addr`**：`o05_self` / `0x9080000000`
- **参数块**：16 项（`para_offset` 0–15），共 128 B；参数块地址 = `hbm_para_addr + 8 × para_offset`
- **数据区（声明）**：`0xb400000` = 188743680 B = 120 block × 1572864 B/block
- **输入 / 输出**：输入基址 `0x90c0000000`（`para_type=0`）；输出 `0x90c5a00000`（`para_offset=15`, `para_type=0`）

**定位**：ND→NZ→ND 内核、只读，`tile_size=32768`、`d_value=256`、`src_d=512`，属于 o 族 `d_value × tsize` 二维扫描中 d256 档的第一格（`tsize=32768`）。

<details><summary>参数槽表（`para_offset` → `addr` → 内核入参）</summary>

| para_offset | addr | 内核入参 |
|-------------|------|----------|
| 0 | `0x90c0000000` | `tensor_a`（输入基址） |
| 1 | `0x8000` | tile_size |
| 2 | `0x100` | tile_offset |
| 3 | `0x100` | d_value |
| 4 | `0x200` | src_d |
| 5 | `0xc0000` | rd / block |
| 6 | `0x0` | wr / block (=0) |
| 7 | `0x4` | loop |
| 8 | `0x1` | block_per_group |
| 9 | `0x0` | atomic |
| 10 | `0x1` | k_cut_size |
| 11 | `0x1` | cut_type |
| 12 | `0x1` | pre_allocate |
| 13 | `0x0` | 0 |
| 14 | `0x0` | 0 |
| 15 | `0x90c5a00000` | `tensor_c`（输出基址） |

</details>

**warmup 任务**：`o05_warmup`（SQ id=0，先于 self）

- 参数块 `hbm_para_addr = 0x9088000000`；`[BIN]` 指向 `test_double_buffer_ndnz_v3_self.bin` @ `0x9040000000`（文件名为 `test_aic_access_v310_warmup.bin`，与 self 同代码同地址，见 §0.5、§3 第 2 条）
- 与 self 的差异：slot 7 `0x4` → `0x1`
- 作用：正式统计前预热 L2；带宽、命中率统计只取 self 段（`parse_log.py`、`device.py` 的 warmup 处理）。

**内核行为**：ND→NZ→ND 往返：`copy_gm_to_cbuf_multi_nd2nz` 读入 / 重排，`copy_matrix_cc_to_gm` 以 `nz2nd` 写回；按 `d_value/src_d/cut_type` 做行/列切分。

### 2.12 `m11`

- **目录**：`mbtest_m11_nz_req128_srcd512_tsize131072_rd262144_wr0_cuttype1_loop8_atomic0`
- **内核**：`test_double_buffer_nz_v2_self.bin` @ `0x9040000000`，19 个入参（目录内附同源 `.S` / `.cce`）
- **SQ**：`mb_test_warmup`(id=0), `mb_test_self`(id=1)
- **`title` / `hbm_para_addr`**：`m11_self` / `0x9080000000`
- **参数块**：19 项（`para_offset` 0–18），共 152 B；参数块地址 = `hbm_para_addr + 8 × para_offset`
- **数据区（声明）**：`0x1e00000` = 31457280 B = 120 block × 262144 B/block
- **输入 / 输出**：输入基址 `0x90c0000000`（`para_type=0`）；输出 `0x90c7800000`（`para_offset=18`, `para_type=0`）

**定位**：v2 内核（横向 `cut_type=1` 跨 block 切矩阵）、只读，`tsize=131072`、`src_d=512`、`loop=8`、带 warmup。

<details><summary>参数槽表（`para_offset` → `addr` → 内核入参）</summary>

| para_offset | addr | 内核入参 |
|-------------|------|----------|
| 0 | `0x90c0000000` | `tensor_a`（输入基址） |
| 1 | `0x80` | d_value |
| 2 | `0x80` | req_stride（旧槽） |
| 3 | `0x20000` | tsize |
| 4 | `0x2000` | wr_tile（=8192/131072） |
| 5 | `0x40000` | rd / block |
| 6 | `0x0` | wr / block (=0) |
| 7 | `0x8` | loop |
| 8 | `0x1` | 0x0（废弃） |
| 9 | `0x0` | atomic |
| 10 | `0x200` | src_d |
| 11 | `0x1` | cut_type |
| 12 | `0x78` | 0x200 |
| 13 | `0x1` | 1 |
| 14 | `0x8` | 0x78 |
| 15 | `0x1` | 1 |
| 16 | `0x0` | 0x8 |
| 17 | `0x0` | 1 |
| 18 | `0x90c7800000` | `tensor_c`（输出基址） |

</details>

**warmup 任务**：`m11_warmup`（SQ id=0，先于 self）

- 参数块 `hbm_para_addr = 0x9088000000`；bin `test_double_buffer_nz_v2_self.bin` @ `0x9040000000`
- 与 self 的差异：slot 7 `0x8` → `0x1`
- 作用：正式统计前预热 L2；带宽、命中率统计只取 self 段（`parse_log.py`、`device.py` 的 warmup 处理）。

**内核行为**：NZ + 跨 block 切分：`cut_type=0` 纵向、`cut_type=1` 横向，块间按 `outer/inner offset` 拼矩阵；`src_d` 决定块内切列数，`wr=0` 时只读、不改写输出区。

### 2.13 `ll17`

- **目录**：`mbtest_ll17_nz_req128_srcd262144_tsize131072_rd1835008_wr0_cuttype1_loop1_atomic0`
- **内核**：`test_double_buffer_nz_v2_self.bin` @ `0x9040000000`，19 个入参（目录内附同源 `.S` / `.cce`）
- **SQ**：`mb_test_self`(id=0)
- **`title` / `hbm_para_addr`**：`ll17_self` / `0x9080000000`
- **参数块**：19 项（`para_offset` 0–18），共 152 B；参数块地址 = `hbm_para_addr + 8 × para_offset`
- **数据区（声明）**：`0x34800000` = 880803840 B = 120 block × 7340032 B/block
- **输入 / 输出**：输入基址 `0x90c0000000`（`para_type=0`）；输出 `0x90f4800000`（`para_offset=18`, `para_type=0`）

**定位**：v2 内核、只读、**无 warmup**，`src_d=262144`（大行距）、`tsize=131072`、`loop=1`，属于 ll 族（本包 ll00–ll56 共 57 个，按 `tsize`/`srcd` 扫描）。

<details><summary>参数槽表（`para_offset` → `addr` → 内核入参）</summary>

| para_offset | addr | 内核入参 |
|-------------|------|----------|
| 0 | `0x90c0000000` | `tensor_a`（输入基址） |
| 1 | `0x80` | d_value |
| 2 | `0x200` | req_stride（旧槽） |
| 3 | `0x20000` | tsize |
| 4 | `0x20000` | wr_tile（=8192/131072） |
| 5 | `0x1c0000` | rd / block |
| 6 | `0x0` | wr / block (=0) |
| 7 | `0x1` | loop |
| 8 | `0x1` | 0x0（废弃） |
| 9 | `0x0` | atomic |
| 10 | `0x40000` | src_d |
| 11 | `0x1` | cut_type |
| 12 | `0x78` | 0x200 |
| 13 | `0x1` | 1 |
| 14 | `0x8` | 0x78 |
| 15 | `0x1` | 1 |
| 16 | `0x0` | 0x8 |
| 17 | `0x0` | 1 |
| 18 | `0x90f4800000` | `tensor_c`（输出基址） |

</details>

**warmup 任务**：无（仅 `mb_test_self`，id=0）。

**内核行为**：NZ + 跨 block 切分：`cut_type=0` 纵向、`cut_type=1` 横向，块间按 `outer/inner offset` 拼矩阵；`src_d` 决定块内切列数，`wr=0` 时只读、不改写输出区。

### 2.14 `d07`

- **目录**：`mbtest_d07_req256_stride256_rd0_wr1572864_loop1_atomic0`
- **内核**：`test_aic_access_v310_self.bin` @ `0x9040000000`，24 个入参（目录内附同源 `.S` / `.cce`）
- **SQ**：`mb_test_self`(id=0)
- **`title` / `hbm_para_addr`**：`d07_self` / `0x9080000000`
- **参数块**：24 项（`para_offset` 0–23），共 192 B；参数块地址 = `hbm_para_addr + 8 × para_offset`
- **数据区（声明）**：`0xb400000` = 188743680 B = 120 block × 1572864 B/block
- **输入 / 输出**：输入基址 `0x90c0000000`（`para_type=0`）；输出 `0x90c0000000`（`para_offset=23`, `para_type=0`）

**定位**：**只写**、`stride=256`（小块、密集写），输出与输入同址（in-place），无 warmup。

<details><summary>参数槽表（`para_offset` → `addr` → 内核入参）</summary>

| para_offset | addr | 内核入参 |
|-------------|------|----------|
| 0 | `0x90c0000000` | `tensor_a`（输入基址） |
| 1 | `0x100` | req |
| 2 | `0x100` | stride |
| 3 | `0x0` | rd / block |
| 4 | `0x180000` | wr / block |
| 5 | `0x8000` | rd_size_per_instr |
| 6 | `0x2000` | wr_size_per_instr |
| 7 | `0x2000` | instr_offset |
| 8 | `0x1` | loop |
| 9 | `0x0` | atomic |
| 10 | `0x0` | barrier_all |
| 11 | `0x78` | block_dim |
| 12 | `0x1` | group_offset |
| 13 | `0x0` | block_offset_en |
| 14 | `0x0` | group_offset |
| 15 | `0x1` | stride_backward_en |
| 16 | `0x100` | stride_backward_unit（= `stride`） |
| 17 | `0x0` | shift_block |
| 18 | `0x0` | loop1_stride |
| 19 | `0x0` | pre_allocate |
| 20 | `0x0` | rd_l2_cache_hint |
| 21 | `0x0` | wr_l2_cache_hint |
| 22 | `0x0` | half_shift |
| 23 | `0x90c0000000` | `tensor_c`（输出基址） |

</details>

**warmup 任务**：无（仅 `mb_test_self`，id=0）。

**内核行为**：通用 GM 访问内核：`copy_gm_to_cbuf_align_v2` 读入 L1，`copy_matrix_cc_to_gm` 从 L0C 写出；可选 `loop1_stride`（指令级 multi-tile）、`stride_backward`、`block_per_group`/`group_offset`、`half_shift`（1：奇偶块远近交替；2：半核空跑）、`barrier_all`。

### 2.15 `d08`

- **目录**：`mbtest_d08_req256_stride4096_rd0_wr1572864_loop1_atomic0`
- **内核**：`test_aic_access_v310_self.bin` @ `0x9040000000`，24 个入参（目录内附同源 `.S` / `.cce`）
- **SQ**：`mb_test_self`(id=0)
- **`title` / `hbm_para_addr`**：`d08_self` / `0x9080000000`
- **参数块**：24 项（`para_offset` 0–23），共 192 B；参数块地址 = `hbm_para_addr + 8 × para_offset`
- **数据区（声明）**：`0xb4000000` = 3019898880 B = 120 block × 25165824 B/block
- **输入 / 输出**：输入基址 `0x90c0000000`（`para_type=0`）；输出 `0x90c0000000`（`para_offset=23`, `para_type=0`）

**定位**：**只写**、`stride=4096`（跨行写），与 d07 对照；输出同址，无 warmup，声明数据区 2.75 GB。

<details><summary>参数槽表（`para_offset` → `addr` → 内核入参）</summary>

| para_offset | addr | 内核入参 |
|-------------|------|----------|
| 0 | `0x90c0000000` | `tensor_a`（输入基址） |
| 1 | `0x100` | req |
| 2 | `0x1000` | stride |
| 3 | `0x0` | rd / block |
| 4 | `0x180000` | wr / block |
| 5 | `0x8000` | rd_size_per_instr |
| 6 | `0x2000` | wr_size_per_instr |
| 7 | `0x20000` | instr_offset |
| 8 | `0x1` | loop |
| 9 | `0x0` | atomic |
| 10 | `0x0` | barrier_all |
| 11 | `0x78` | block_dim |
| 12 | `0x1` | group_offset |
| 13 | `0x0` | block_offset_en |
| 14 | `0x0` | group_offset |
| 15 | `0x1` | stride_backward_en |
| 16 | `0x100` | stride_backward_unit（= `stride`） |
| 17 | `0x0` | shift_block |
| 18 | `0x0` | loop1_stride |
| 19 | `0x0` | pre_allocate |
| 20 | `0x0` | rd_l2_cache_hint |
| 21 | `0x0` | wr_l2_cache_hint |
| 22 | `0x0` | half_shift |
| 23 | `0x90c0000000` | `tensor_c`（输出基址） |

</details>

**warmup 任务**：无（仅 `mb_test_self`，id=0）。

**内核行为**：通用 GM 访问内核：`copy_gm_to_cbuf_align_v2` 读入 L1，`copy_matrix_cc_to_gm` 从 L0C 写出；可选 `loop1_stride`（指令级 multi-tile）、`stride_backward`、`block_per_group`/`group_offset`、`half_shift`（1：奇偶块远近交替；2：半核空跑）、`barrier_all`。

### 2.16 `e06`

- **目录**：`mbtest_e06_req256_stride4096_rd0_wr1048576_loop1_atomic0`
- **内核**：`test_aic_access_v310_self.bin` @ `0x9040000000`，24 个入参（目录内附同源 `.S` / `.cce`）
- **SQ**：`mb_test_warmup`(id=0), `mb_test_self`(id=1)
- **`title` / `hbm_para_addr`**：`e06_self` / `0x9080000000`
- **参数块**：24 项（`para_offset` 0–23），共 192 B；参数块地址 = `hbm_para_addr + 8 × para_offset`
- **数据区（声明）**：`0x78000000` = 2013265920 B = 120 block × 16777216 B/block
- **输入 / 输出**：输入基址 `0x90c0000000`（`para_type=0`）；输出 `0x90c0000000`（`para_offset=23`, `para_type=0`）

**定位**：**只写**、`req256`、每轮 1 MB/block，带 **缩小版 warmup**（同一内核载入到 `0x9048000000`，参数单独一套）。

<details><summary>参数槽表（`para_offset` → `addr` → 内核入参）</summary>

| para_offset | addr | 内核入参 |
|-------------|------|----------|
| 0 | `0x90c0000000` | `tensor_a`（输入基址） |
| 1 | `0x100` | req |
| 2 | `0x1000` | stride |
| 3 | `0x0` | rd / block |
| 4 | `0x100000` | wr / block |
| 5 | `0x8000` | rd_size_per_instr |
| 6 | `0x2000` | wr_size_per_instr |
| 7 | `0x20000` | instr_offset |
| 8 | `0x1` | loop |
| 9 | `0x0` | atomic |
| 10 | `0x0` | barrier_all |
| 11 | `0x78` | block_dim |
| 12 | `0x1` | group_offset |
| 13 | `0x0` | block_offset_en |
| 14 | `0x0` | group_offset |
| 15 | `0x0` | stride_backward_en |
| 16 | `0x100` | stride_backward_unit（= `stride`） |
| 17 | `0x0` | shift_block |
| 18 | `0x0` | loop1_stride |
| 19 | `0x0` | pre_allocate |
| 20 | `0x0` | rd_l2_cache_hint |
| 21 | `0x0` | wr_l2_cache_hint |
| 22 | `0x0` | half_shift |
| 23 | `0x90c0000000` | `tensor_c`（输出基址） |

</details>

**warmup 任务**：`e06_warmup`（SQ id=0，先于 self）

- 参数块 `hbm_para_addr = 0x9088000000`；bin `test_aic_access_v310_warmup.bin` @ `0x9048000000`
- 与 self 的差异：slot 4 `0x100000` → `0x200000`；slot 13 `0x0` → `0x1`；slot 15 `0x1` → `0x0`；slot 23（输出）`0x90c0000000` → `0x91b0000000`（同时 `size` `0x78000000` → `0xf000000`）
- 作用：正式统计前预热 L2；带宽、命中率统计只取 self 段（`parse_log.py`、`device.py` 的 warmup 处理）。

**内核行为**：通用 GM 访问内核：`copy_gm_to_cbuf_align_v2` 读入 L1，`copy_matrix_cc_to_gm` 从 L0C 写出；可选 `loop1_stride`（指令级 multi-tile）、`stride_backward`、`block_per_group`/`group_offset`、`half_shift`（1：奇偶块远近交替；2：半核空跑）、`barrier_all`。

### 2.17 `e07`

- **目录**：`mbtest_e07_req128_stride4096_rd0_wr524288_loop1_atomic0`
- **内核**：`test_aic_access_v310_self.bin` @ `0x9040000000`，24 个入参（目录内附同源 `.S` / `.cce`）
- **SQ**：`mb_test_warmup`(id=0), `mb_test_self`(id=1)
- **`title` / `hbm_para_addr`**：`e07_self` / `0x9080000000`
- **参数块**：24 项（`para_offset` 0–23），共 192 B；参数块地址 = `hbm_para_addr + 8 × para_offset`
- **数据区（声明）**：`0x78000000` = 2013265920 B = 120 block × 16777216 B/block
- **输入 / 输出**：输入基址 `0x90c0000000`（`para_type=0`）；输出 `0x90c0000000`（`para_offset=23`, `para_type=0`）

**定位**：**只写**、`req128`、每轮 0.5 MB/block，带缩小版 warmup。

<details><summary>参数槽表（`para_offset` → `addr` → 内核入参）</summary>

| para_offset | addr | 内核入参 |
|-------------|------|----------|
| 0 | `0x90c0000000` | `tensor_a`（输入基址） |
| 1 | `0x80` | req |
| 2 | `0x1000` | stride |
| 3 | `0x0` | rd / block |
| 4 | `0x80000` | wr / block |
| 5 | `0x8000` | rd_size_per_instr |
| 6 | `0x2000` | wr_size_per_instr |
| 7 | `0x40000` | instr_offset |
| 8 | `0x1` | loop |
| 9 | `0x0` | atomic |
| 10 | `0x0` | barrier_all |
| 11 | `0x78` | block_dim |
| 12 | `0x1` | group_offset |
| 13 | `0x0` | block_offset_en |
| 14 | `0x0` | group_offset |
| 15 | `0x0` | stride_backward_en |
| 16 | `0x80` | stride_backward_unit（= `stride`） |
| 17 | `0x0` | shift_block |
| 18 | `0x0` | loop1_stride |
| 19 | `0x0` | pre_allocate |
| 20 | `0x0` | rd_l2_cache_hint |
| 21 | `0x0` | wr_l2_cache_hint |
| 22 | `0x0` | half_shift |
| 23 | `0x90c0000000` | `tensor_c`（输出基址） |

</details>

**warmup 任务**：`e07_warmup`（SQ id=0，先于 self）

- 参数块 `hbm_para_addr = 0x9088000000`；bin `test_aic_access_v310_warmup.bin` @ `0x9048000000`
- 与 self 的差异：slot 4 `0x80000` → `0x100000`；slot 13 `0x0` → `0x1`；slot 15 `0x1` → `0x0`；slot 23（输出）`0x90c0000000` → `0x91b0000000`（同时 `size` `0x78000000` → `0x7800000`）
- 作用：正式统计前预热 L2；带宽、命中率统计只取 self 段（`parse_log.py`、`device.py` 的 warmup 处理）。

**内核行为**：通用 GM 访问内核：`copy_gm_to_cbuf_align_v2` 读入 L1，`copy_matrix_cc_to_gm` 从 L0C 写出；可选 `loop1_stride`（指令级 multi-tile）、`stride_backward`、`block_per_group`/`group_offset`、`half_shift`（1：奇偶块远近交替；2：半核空跑）、`barrier_all`。

---

## 3. 人工审视清单

以下每条都给出**依据**与**需要确认的问题**，按优先级排列；每条都标出影响的用例。

1. **af/g 族旧 ISA 兼容性**（影响 af01–af03、g01–g02 及其 warmup）
   - 依据：`export_dv200_12top_2bot/case/mbtest_af01_*/test_double_buffer_nz_self.bin.orig` 与本包 af01 `.bin` 的 md5 完全相同（`e84558a5…`）；12top 的 `.bin` 是打过 8 处 4 字节补丁的版本（`AF01_L2_REPORT.md` §4.4）。
   - 问题：本 6top 工程（`USE_SUPER_CUBE=1`）的 AIC 模型是否需要同样补丁？这五个用例共用同一份 bin，g 的 warmup 也受影响。

2. **o05 的 warmup bin 命名**（影响 o05）
   - 依据：`mbtest_o05_*/test_aic_access_v310_warmup.bin` 的 md5 = `test_double_buffer_ndnz_v3_self.bin`（`3cc481ef…`），与文件名暗示的 `aic_access` 不一致；该目录 `mb_test_warmup_task.toml` 的 `[BIN]` 指向这个文件 @ `0x9040000000`（与 self 同址）。
   - 问题：warmup 任务实际就是再跑一遍 ndnz 内核（与 self 同代码、同地址、参数另有一套），还是打包时文件名/文件放错了？若是前者，warmup 与 self 的参数差异也要一并确认（见 §2.11）。

3. **g 族 warmup 与 self 的 slot7 差异**（影响 g01–g02）
   - 依据：self slot7=`0x4`，warmup slot7=`0x1`；slot7 是 `block_offset`，非 0 时 `a/c += block_idx × (num_req × stride / 2)`。
   - 问题：warmup 与 self 的块间偏移倍数不同（1 倍 vs 4 倍），是否仍按同一地址集预热？

4. **e06/e07 的 warmup 形状**（影响 e06–e07）
   - 依据：self `size = 0x78000000`；warmup `size` 缩为 `0xf000000`（e06）/ `0x7800000`（e07），输出改到 `0x91b0000000`，`wr_size_per_instr` ×2（slot4）、`block_offset_en` 0→1（slot13）、`stride_backward_en` 1→0（slot15）；`[BIN]` 载入 `0x9048000000`，但与 self 的 md5 相同（`893e0318…`）。
   - 问题：上述 warmup 参数是有意设计（例如只预热部分通道、只写一遍）还是自动生成？外部实现需要原样支持这套参数，还是可以只按 self 建模型？

5. **b/bl 族 slot 7（`instruction_offset`）的语义**（影响 bl00/01/04、b02/03）
   - 依据：5 个只读用例 `num_loop = rd_size_per_block / rd_size_per_instr = 196608 / 32768 = 6`，5 条 `instruction_offset` 都等于 `stride`（b02 512 KB、b03 1 MB、bl00 256 KB、bl01 32 KB、bl04 2 MB）；即块内 6 条读指令首尾相接覆盖 6 倍步长，`repeats=10` 时相邻轮重叠 5/6。
   - 问题：这是有意的“重复读同一区域”设计，还是 baselib 的推导结果？外部实现按“每 block 6 条 32768 B 读指令、轮间错开 `instruction_offset`”建模型是否等同上游？

6. **`size` 字段与实际流量不一致**（影响全部 17 个用例）
   - 依据：b02 实际每 block 读 196608 B × 10 轮，但 `size = 0x16800000`；d08 声明 2.75 GB，实际只写 1.5 MB/block；af/g/b/bl/o/m/ll/d/e 全部是 `120 × X` 的保守声明。
   - 问题：`size` 是地址表的覆盖范围还是真实缓冲区？SMMU / 页表 / 地址交织若按 `size` 分配会过大，请确认以哪个为准。

7. **`output_para_array` 与输入同址（d/e 族）**（影响 d07–d08、e06–e07）
   - 依据：这 4 个用例的 `output_para_array.addr` 都等于输入基址 `0x90c0000000`。
   - 问题：是 in-place 写（读-改-写同一区域），还是 baselib 默认“输入=输出”的填充？in-place 与独立缓冲区的 L2 行为不同（同 line 读写）。

8. **同族其它用例作对照**（影响全部 17 个用例）
   - 依据：根目录里还有 af00–af03、g00–g04、o00–o60、m00–m28、ll00–ll56、b00–b33、bl00–bl33、d00–d47、e00–e33，且同族共用 bin。
   - 问题：人工审视时请一并确认本文 17 个用例在族内的位置，例如 g 族：g00 `req512`、g01 `req256`、g02 `req128`、g03 `req64`、g04 为另一档；bl 族：bl00 `req512`、bl01 `req256/stride256`、bl04 `req64`。

9. **跨工程一致性**（影响 af01 的基线数据）
   - 依据：本 6top 包的 af01 `.cce` 与 12top `case/` 的 `.cce` md5 不同（`59149ce7…` vs `2ab71feb…`），但 bin 与 12top 的 `.orig` 相同；`AF01_L2_REPORT.md` 的 43 120 cycle 基线测于 12top `export_dv200_12top_2bot`；本工程是 `6top_1bot` 拓扑 + `USE_SUPER_CUBE=1`。
   - 问题：6top 与 12top 的期望值能否共用？不能共用则需在 6top 上重跑 af01 生成新基线。

10. **观测口径（统计源）**（影响全部用例的验收）
    - 依据：`log/L2cache_stats.log` 在本版本为空（`THhaL2CacheLog::update()` 无调用点），可用统计在 `log/HALog/HA_*_state.txt` 的 `Pipeline sum`。
    - 问题：外部实现的比对表请统一使用 HA `Pipeline sum` 的 `TAG hit / Dir hit / Miss` 与 `HBMCLog/*_state.txt` 的 `Total 256B Read/Write`，不要引用 `L2cache_stats.log`。

11. **b 与 bl 是否真的用不同配置跑**（影响 bl00/01/04 对照 b00/b01/b04）
    - 依据：`bl00/bl01/bl04` 与 `b00/b01/b04` 的参数与 bin 完全一致（只有 `title` 前缀不同）；`sim_start.sh` 对 `bl*` 执行 `ROC_en; ROC_alway_hit_en`（L1.5 开且 always hit），对 `b*` 执行 `ROC_dis; ROC_alway_hit_dis`（L1.5 关）。
    - 问题：默认 `export_dv200_6top_1bot` 配置是 L1.5 关（§0.7），单跑 `bl*` 会退化成与 `b*` 相同；是否必须经 `sim_start.sh` 注入配置？外部实现是否需要支持 `p_tag_enable` / `p_tag_always_hit` 切换？

---

## 附录 A：内核参数表【仓库事实，取自用例目录内 `.cce` 的 `matmul` 签名】

`para_offset` ⇔ 内核形参下标一一对应（`tensor_a` = 0，`tensor_c` = 最后一个），参数块按 8 B 一项顺序写入。

**A.1 `test_double_buffer_nz_self`（19 项，af01–03、g01–02）**

| slot | 形参 | 说明 |
|------|------|------|
| 0 | `tensor_a` | 输入基址（绝对地址） |
| 1 | `req_size` | 单次拷贝 burst 长度（`burstLen`） |
| 2 | `req_stride` | 相邻 burst 起始地址间隔（`srcStride`） |
| 3 | `rd_tile_size` | 单 tile 读大小 |
| 4 | `wr_tile_size` | 单 tile 写大小 |
| 5 | `read_size_per_block` | 每 block 读字节 |
| 6 | `write_size_per_block` | 每 block 写字节 |
| 7 | `repeats` | 整段重复次数（目录名 `loop`） |
| 8 | `block_offset` | 非 0：`a/c += block_idx × (num_req × stride / 2)`；为 0：块间不偏移 |
| 9 | `atomic_type` | 0 普通 / 1 f32 / 2 f16 |
| 10 | `src_d` | **deprecated**，内核不使用（填值 = slot2） |
| 11 | `cur_type` | **deprecated**，内核不使用（填 1） |
| 12 | `num_block` | = `block_dim` = 120 |
| 13 | `block_per_group` | = 1 |
| 14 | `compute_division` | = 0x78（120），`mad` 次数 = `8 / compute_division` |
| 15 | `pre_allocate` | = 1 |
| 16 | `rd_l2_cache_hint` | = 0 |
| 17 | `wr_l2_cache_hint` | = 0 |
| 18 | `tensor_c` | 输出基址（绝对地址） |

**A.2 `test_aic_access_v310_self`（24 项，bl/b/d/e）**

| slot | 形参 | 本组 9 个用例取值 |
|------|------|-------------------|
| 0 | `tensor_a` | `0x90c0000000` |
| 1 | `burst_len` | 64/128/256/512，同目录名 `req` |
| 2 | `stride` | 256/4096，同目录名 `stride` |
| 3 | `rd_size_per_block` | 只读用例 196608；只写用例 0 |
| 4 | `wr_size_per_block` | 只读用例 0；写用例 = 目录名 `wr` |
| 5 | `rd_size_per_instr` | 全 9 个用例 = `0x8000`（32768） |
| 6 | `wr_size_per_instr` | 全 9 个用例 = `0x2000`（8192；只读用例此值不产生写） |
| 7 | `instruction_offset` | 目录名未列出，见各用例表 |
| 8 | `repeats` | = 目录名 `loop`（10 或 1；warmup 为 1） |
| 9 | `atomic_type` | 全 0 |
| 10 | `barrier_all` | 全 0 |
| 11 | `block_dim` | 全 0x78（120） |
| 12 | `block_per_group` | 全 1 |
| 13 | `block_offset_en` | self 全 0；e 族 warmup 为 1 |
| 14 | `group_offset` | 全 0 |
| 15 | `stride_backward_en` | 全 1（bl/b/d 族；e 族见各用例表） |
| 16 | `stride_backward_unit` | = `stride` |
| 17 | `shift_block` | 全 0 |
| 18 | `loop1_stride` | 全 0 |
| 19 | `pre_allocate` | 全 0 |
| 20 | `rd_l2_cache_hint` | 全 0 |
| 21 | `wr_l2_cache_hint` | 全 0 |
| 22 | `half_shift` | 全 0 |
| 23 | `tensor_c` | 绝对地址（d/e 族 = 输入基址） |

**A.3 `test_double_buffer_nz_v2_self`（19 项，m11、ll17）**

| slot | 形参 | 说明 |
|------|------|------|
| 0 | `tensor_a` | 输入基址 |
| 1 | `d_value` | 最内维（目录名 `req`） |
| 2 | `req_stride` | **deprecated**（目录名 `srcd` 取此值，内核不用） |
| 3 | `rd_tile_size` | 目录名 `tsize` |
| 4 | `wr_tile_size` | 目录名 `tsize` 组第 2 个值（m11 8192、ll17 131072） |
| 5 | `read_size_per_block` | 目录名 `rd` |
| 6 | `write_size_per_block` | **deprecated**，全 0 |
| 7 | `repeats` | 目录名 `loop` |
| 8 | `deprecated_block_offset` | **deprecated**，全 0 |
| 9 | `atomic_type` | **deprecated**，全 0 |
| 10 | `src_d` | 有效：行距 |
| 11 | `cut_type` | 0 纵向 / 1 横向（本组全 1） |
| 12 | `num_blocks` | 0x78 = 120 |
| 13 | `block_per_group` | 1 |
| 14 | `compute_division` | 0x78 |
| 15 | `pre_allocate` | 1 |
| 16 | `rd_l2_cache_hint` | 0 |
| 17 | `wr_l2_cache_hint` | 0 |
| 18 | `tensor_c` | 输出基址 |

**A.4 `test_double_buffer_ndnz_v3_self`（16 项，o05）**

| slot | 形参 | o05 取值 |
|------|------|----------|
| 0 | `tensor_a` | `0x90c0000000` |
| 1 | `tile_size` | 32768 |
| 2 | `tile_offset` | 256 |
| 3 | `d_value` | 256 |
| 4 | `src_d` | 512 |
| 5 | `read_size_per_block` | 786432 |
| 6 | `write_size_per_block` | 0 |
| 7 | `repeats` | 4 |
| 8 | `block_per_group` | 1 |
| 9 | `atomic_type` | 0 |
| 10 | `k_cut_size` | 1 |
| 11 | `cut_type` | 1（横向） |
| 12 | `pre_allocate` | 1 |
| 13 | `rd_l2_cache_hint` | 0 |
| 14 | `wr_l2_cache_hint` | 0 |
| 15 | `tensor_c` | `0x90c5a00000` |

---

## 附录 B：SRAM 分区【仓库事实，取自 `#define`】

| 内核 | L1_A_BUF0 | L1_A_BUF1 | L1_B_BUF0 | L1_B_BUF1 | L0A | L0B | L0C |
|------|-----------|-----------|-----------|-----------|-----|-----|-----|
| `nz`（af/g） | `0x0` | `0x40000` | — | — | `0x0` / `0x8000` | `0x0` / `0x8000` | `0x0` / `0x20000` |
| `v310`（bl/b/d/e） | `0x0` | `0x20000` | `0x40000` | `0x60000` | `0x0` / `0x8000` | `0x0` / `0x8000` | `0x0` / `0x10000` |
| `v2`（m/ll） | `0x0` | `0x40000` | — | — | `0x0` / `0x8000` | `0x0` / `0x8000` | `0x0` / `0x20000` |
| `ndnz_v3`（o） | `0x0` | `0x20000` | `0x40000` | `0x60000` | `0x0` / `0x8000` | `0x0` / `0x8000` | `0x0` / `0x20000` |

- L1（`__cbuf__`）容量 512 KB，L0C（`__cc__`）容量 256 KB；L1_B_* 仅给 ND 源（`v310`、`ndnz_v3`）使用。
- 只写用例（d07/d08/e06/e07）不读 L1_A，只经由 L0C 写 GM；只读用例不写 L0C。

---

## 4. 参考文件

| 内容 | 路径 |
|------|------|
| 全部用例实体 | `esl/TOP/top_Davinci/export_dv200_6top_1bot/microbench_all/`（根目录平铺 + `HBM_microbench/` + `L2C_microbench/`） |
| af01 完整实测报告 | `AF01_L2_REPORT.md` |
| 用例清单与分类脚本 | `esl/TOP/top_Davinci/script_tools/bw_script/copy_case.sh`、`sim_start.sh`、`bw_script/sim_start.sh` |
| 日志解析 / warmup 处理 | `esl/TOP/top_Davinci/export_dv200_12top_2bot/script/parse_log.py`、`esl/TOP/top_Davinci/script_tools/bw_script/bw_script/parser/device.py` |
| 平台配置 | `export_dv200_6top_1bot/parameter_AI_bottom/hha.conf`、`parameter_AI_top/coalesce_buffer.cfg` |
| L2 / 交织外部实现口径 | `docs/dv200_external_impl/open_questions_answers.md`、`docs/dv200_external_impl/06_aicore.md` |
| 用例 12top 侧对应实体（对照） | `esl/TOP/top_Davinci/export_dv200_12top_2bot/case/mbtest_af01_*/`、`mbtest_d03_*/` |
