# DV200 自适应源端流控（dfw.auto）最终方案 —— 目标 ESL 移植规格

> 读者：在内部 cycle-accurate ESL 仿真器上做移植的实现 agent。
> 对应报告：`docs/noc_source_flow_control_report.html`（17 个 microbench 用例，全部 makespan 优于基线）。
> 目标库与本仓库的 NoC 结构基本相同、但代码不逐行一致；core / COC / 3DIO / L2Buffer / HHA 都有对应模块。
> 本文按**功能职责**组织，不按本仓库的文件名/类名组织。文中本仓库符号只用于解释语义，不要照抄结构。
>
> **核心约定：关闭（`dfw.enable=0`）时，所有新增路径必须完全不执行，行为与原 ESL 逐周期一致。打开时按 §4 的预设工作。**

---

## 0. 给实现 agent 的工作方式（必读）

分阶段执行，每个阶段只有在上一个阶段通过后才能继续。不要一次改完所有模块。

| 阶段 | 做什么 | 交付 | 通过条件 |
|---|---|---|---|
| P0 测绘 | 在目标库定位 §2 的挂点，确认 6 项能力（§2.4） | 填好的挂点表 + 能力结论 | 每个挂点都用临时计数器验证过 |
| P1 纯逻辑 | 把 §5–§6 的算法放进**无依赖**的独立模块/头文件 | 逻辑模块 + 表驱动单测 | §11.1 手算用例全过 |
| P2 侧带 | 在协议/传输层加 4 个字段并全程透传；接 3DIO monitor、COC 打标、HHA noAlloc | 关闭态回归 + 字段透传自测 | 关闭态与原模型完全一致 |
| P3 接线 | 接 NI 准入、响应钩子、队列调度、自动预设 | 打开态集成测试 | §11.2、§11.3 全过 |
| P4 预设逐个开 | 按 §10 的顺序打开 8 组预设并回归 | 每组的方向性结果 | 每组不变量成立、无死锁、方向正确 |

硬规则：

1. **一次只接一个模块/一个预设**；每接完先跑关闭态回归，再跑打开态。
2. 参数不可自行修改。§3 表之外、且最终预设未使用的实验参数（`fair_slack`、`cell_cred`、`stagger_*`、`rd_serial`、`wr_defer_*`、`lat_target/pool_max/pool_step/pool_int`、`wlat_target/wtot_max`、`lcred/lborrow/lgate`、`read_ahead`、`write_skip`、`wr_first`、`wr_off_with_reads`、`lookahead` 以外的调参）**不要实现**。
3. 不做顺手重构，不改名，不动原有网络/信用/cbusy/数据位宽模型。
4. 找不到挂点或目标库不支持某项能力时：**停下来，记录"查了哪些地方、用了什么关键词、为什么找不到/不支持"**，不要猜一个位置硬改，也不要自行降级语义。
5. 所有修改必须能被开关屏蔽。关闭态回归是每个阶段的硬门槛。

---

## 1. 机制总览

最终方案 = 基础源端流控（v3）+ 自动预设选择（`dfw.auto=1`）+ 三类源端调度增强：

1. **窗口 / 信用准入**（保护 3DIO 与 COC 锁表）
   - 读：3DIO 每链路私有窗口 `priv` + 每核共享池 `pool`；L1.5 每链路组窗口 `lwin` + 共享池 `lpool`；3DIO 欠账等级门控 `hold`。
   - 写：每链路写窗口 `wwin` + 全核上限 `wtot` + 未发数据量 `wbusy`；可选写请求信用 `wcnt` 与 COC 锁表水位门控 `wgate/wlow`。
2. **源端请求排序 / 合并**（减少请求数、展平链路与 lane 热点）
   - 连续地址读合并 `merge`、写合并 `wmerge`（含 `wmw/wmt` 等待窗）、
   - 队列前瞻链路均衡 `balance`（可带通道 tie-break）、
   - 按 COC local-pipe lane 的地址相位错开 `rdrot/rdsh`（可仅 warmup `warmonly`）、
   - 按 home HA 分组的写突发 `wgroup/wgrmix/wgt`。
3. **响应反馈与提示**
   - 3DIO top 端 owed-beat 计数器 → 读 DAT 上 2-bit `dfwLevel`；
   - COC 在 L1.5 命中数据上打 1-bit `dfwSrc=3`；
   - COC 锁表占用率 → 上行响应 2-bit `lockLevel`（`locksensor`）；
   - 源端读请求 1-bit `noAlloc` 提示，HHA 读 miss 时不分配 L2。

数据流：

```
核请求队列
  → NI（Core 准入 + 合并/均衡/相位/写分组）        ← 本文的 Core / DfwCore
  → ring / highway（只透传侧带，不改调度）
  → COC ──L1.5 命中──→ 本地回数据（dfwSrc=3, dfwLevel=0, lockLevel）
        │                    └──────────────→ NI → 核
        └─未命中──→ 3DIO top（Monitor 计数，读 DAT 打 dfwLevel, lockLevel 透传）
                       → bottom → HHA / L2Buffer（noAlloc 时不填充 L2）
```

---

## 2. 模块职责与挂点

| 目标模块 | 新增内容 | 状态归属 | 是否必须改 |
|---|---|---|---|
| **NI / 核请求出口** | 准入状态机、合并、发射调度、响应钩子 | `Core` 每核 1 份；`Txn` 每在途事务 1 条 | 是 |
| **3DIO（top / 请求端一侧）** | owed-beat Monitor；读 DAT 打 `dfwLevel` | 每物理链路 1 份（只 top 侧） | 是 |
| **COC** | L1.5 命中打 `dfwSrc=3`；锁表水位打 `lockLevel`；合并时 noAlloc 按 AND 合并 | 锁表占用读取 + 2-bit 标记 | 是 |
| **HHA / L2Buffer** | 读 miss 且 `noAlloc=1` 时不分配/不填充 L2；NoC/NoC-DAT 侧带透传 | 每 HHA 请求 1 bit | 是 |
| **ring / highway / bridge** | 透传 `dfwLevel / dfwSrc / lockLevel / noAlloc` | 无 | 是（只加字段） |
| 端口、credit、cbusy、数据位宽 | 不改 | — | 否 |

组号（`link` / 链路组 G）：固定 **8 组，0..7**，与物理链路数无关。

- 有 DAW 且地址走 top 3DIO 路由时：用已有的 COC/3DIO 选路结果中的链路/superPipe 索引（0..7）。
- 否则：按目标内存口在该 die 的第一跳链路/port 映射，对 8 取模。
- **必须复用目标库已有的地址映射/选路函数**，不要自己发明 hash。
- `lane`（仅 g02 相位与 `cell_cred` 用）：COC local-pipe lane（DAW 的 `cobLocalPipeId`，取低 2 位）。若目标库取不到，g02 相位功能需按 §2.4 报告后处理。

### 2.1 挂点表（P0 先填完）

| 编号 | 语义 | 验证方法 |
|---|---|---|
| H1 | NI 从队列取一笔**读**、决定是否发射、随后注入 REQ | 计数 == COC 收到（含合并后的）读请求数 |
| H2 | NI 从队列取一笔**写**、决定是否发射 | 计数 == 下行写 REQ 数 |
| H3 | 读 DAT 到达 NI（CompData 交给核/写回核缓冲） | 按 64B 拍数 == 读字节 / 64 |
| H4 | 写 DBID 到达；写完成（Comp / CompDBIDResp）到达 | 计数 == 写事务数 |
| H5 | 写数据的一拍被本核端口接收 | 拍数 == 写字节 / 64 |
| H6 | 3DIO top：下行读 REQ 被接受；上行 CompData 离开 top 侧交给请求端 | 下行读 ≈ 未命中数；上行拍数与 miss 读字节一致；结算时 monitor 计数回 0 |
| H7 | COC 本地 L1.5 命中、构造并回送 CompData（不经 IO port） | 仅命中时触发；与非命中读互斥 |
| H8 | COC 锁表占用读取点（能拿到当前已用条目数与容量） | 占用值随请求单调变化、完成释放 |
| H9 | HHA 读 miss 分配/填充 L2 的位置 | 加日志确认 noAlloc=1 时该路径被跳过、仍正常返回数据 |
| H10 | COC 合并把成员请求并入同一 DownReq 的位置 | 合并成功时能拿到所有成员 |
| H11 | 核 block 结束（该 block 的全部写已入队）；warmup 结算点 | 日志确认触发时机 |

### 2.2 关键词线索

- H1/H2：`issue`、`pop`、`dequeue`、`ReadNoSnp`、`WriteUnique`、`inject`、`outstanding`。
- H3：`CompData`、`onData`、`recvData`、`returnData`、`datFlit`（是最终交给核的那一步，不是 COC 收到数据那一步）。
- H4/H5：`DBIDResp`、`CompDBIDResp`、`Comp`；写数据 credit 返还处或 TX 缓冲 pop 处。
- H6：3DIO 模块里"上行 flit 离开 top 侧 / 下行读 REQ 被接受"的函数；**只放 top 侧**。
- H7：COC 里搜 `coalesce`、`hit`、`local`、`bypass`，自己构造 CompData 且不经过 IO port 的地方。
- H8/H10：COC 合并缓冲的锁表（lock table / schedule table）容器与 `size()` / 容量配置。
- H9：HHA 的读 miss 分支、`allocate`、`fill`、`L2 alloc`。

### 2.3 单位与时钟

- **内部统一按 64B 记账**：`beats = max(1, ceil(bytes / 64))`。若目标库 flit 为 128B，1 flit = 2 beats；若按字节记账，全部参数先 / 64 转换，不要混用。
- 1 拍读数据 = 64B 的 1 beat；参数里所有窗口/池/门限单位都是 64B beats（除 `t1/t2/t3` 还要乘 `level_unit`，见 §5.1）。
- `hold_div`、`ltmo_cycles`、`wgate_tmo`、`merge_tmo`、`wmerge_tmo`、`wgroup_tmo` 单位是 **NI/核时钟周期**，不是 ns：

```
hold_div     = round(32 ns × f_NI_GHz)      默认值 48 @1.5GHz
ltmo_cycles  = round(64 ns × f_NI_GHz)      默认值 96 @1.5GHz
```

先确认内部 ESL 的 NI/核时钟频率 f_NI，再填入。Monitor 计数在 3DIO 域，其余都在 NI 域，不要跨域共用计数器。

### 2.4 P0 必须确认的 6 项能力（不支持就停下来报告）

1. **大请求尺寸**：CHI/NI 能否发 128B / 256B / 512B 的读、写请求（合并后会到 512B）。不支持 `merge`/`wmerge` 对应的尺寸就记录并报告，不要偷偷拆回小请求。
2. **写数据时机**：目标库是否在收到 DBID/CompDBIDResp 之后才发写数据（对应 `wq_at_dbid=1`）。若 REQ 后立刻发数据，记录并报告，不要自行把 `wq_at_dbid` 改成 0。
3. **COC 锁表可观测性**：能否读到 `lockUsed` 与 `lockCapacity`。容量一般 = 每 pipe 锁表条目 × pipe/lane 数（本仓库参考 96 × 4 = 384）；必须取目标库配置，**不要硬编码 384**。
4. **HHA 读 miss 填充 L2 的点**：能否在 miss 分配处读取 noAlloc 并跳过。
5. **侧带传递**：请求/响应事务对象和 flit 能否加 1–2 bit 字段并跨 ring/bridge/COC/3DIO 传递；跨多 flit 时的合并规则见 §7。
6. **block/warmup 边界**：目标库能否识别"一个 block 的写全部已入队"（wgroup 提前释放、merge 延迟发射用）和 warmup 结算（g02 的 warmonly）。不能识别时记录并报告，用最接近的"核一次发射脉冲/周期批处理"边界，但不要随意替换语义。

---

## 3. 参数、默认值与自动预设

### 3.1 基础默认值（`dfw.enable=1`，未设 `auto` 时；也是 auto 的起点）

| 参数 | 默认 | 单位 | 含义 |
|---|---:|---|---|
| enabled | false | — | 总开关 |
| priv | 24 | beats | 每核每组 3DIO 读私有窗口 |
| pool | 192 | beats | 每核 3DIO 读共享池 |
| gate | 1 | — | 锁存等级 ≥ gate 视为忙 |
| hold | 4 | — | 忙一次令该组 hold=4 |
| hold_div | round(32·f) | NI 周期 | 每 hold_div 周期 hold 减 1 |
| t1 / t2 / t3 | 40 / 64 / 128 | ×level_unit beats | 等级门限 |
| level_unit | 8 | beats | level_of 先右移/除以 8 再比门限 |
| cnt_max | 4095 | beats | monitor 计数饱和 |
| wwin | 32 | beats | 每核每组写私有窗口；0=写不受窗口限制 |
| wtot | 384 | beats | 全核写拍上限（借用条件） |
| wbusy | 64 | beats | 未发写数据 > wbusy 且无读在飞时禁止借用 |
| wq_at_dbid | 1 | — | 写数据从收到 DBID 起计入未发 |
| lwin | 32 | beats | 每核每组 L1.5 读窗口；0 = 关闭 L1.5 分类 |
| lfloor | 3 | beats | L1.5 读权重 = max(beats, lfloor) |
| lpool | 36 | beats | 每核 L1.5 共享池；0 = 不借用 |
| mark_reset_l15 | 1 | — | 组标记初值为"当成 L1.5"（v3 lpred=2） |
| ltmo_cycles | round(64·f) | NI 周期 | 未确认组超时 |
| ltmode | 1 | — | 只对未确认组启动定时器 |
| lsize | 2 | beats | 未确认组上 beats ≥ lsize 的读走 3DIO 窗口 |
| l15_open | 0 | beats | >0 时已确认组上 ≤l15_open 的读不受 L1.5 窗口限制（最终预设不使用，保持 0） |
| lookahead | 16 | 项 | 写发射向前看的窗口深度 |
| no_alloc | 0 | — | 读请求 noAlloc 提示；0 关、1 开（对无 warmup/测量段都开） |
| lock_sensor | 0 | — | COC 打锁表水位 |
| lk1 / lk2 / lk3 | 50 / 75 / 90 | % | 锁表水位百分比门限（必须 lk1 < lk2 < lk3） |
| wgate_tmo | 600 | NI 周期 | 写被锁水位挡住后的防饥饿超时；仅 `wlow==0` 时走此分支（默认值，auto 不改） |
| 其余辅助 | 0 | — | `wcnt/wlow/wgate/merge/mw/mt/balance/rdrot/rdsh/wrrot/wrsh/warmonly/postwarm/wgroup/wgrmix/wgt/wmerge/wmw/wmt` 默认 0/false |

### 3.2 自动预设解码（`dfw.auto=1`）

输入特征来自**第一个非 warmup 的测量任务**（若目标库没有任务表，则用配置文件/用例描述提供等价的 5 个字段）：

```
readBytes  > 0   该测量任务总读字节
writeBytes > 0   该测量任务总写字节
hasWarmup        是否存在 warmup 阶段
reqSize          单笔请求字节数（64 / 128 / 256）
reqStride        连续请求地址步长
```

先按 §3.1 装默认值，再按下面规则覆盖。定义辅助动作 `open_()`：

```
open_():  lwin = 0; lpool = 0; priv = 8192; pool = 0; wwin = 0
          // 即读几乎不限、写窗口关闭；不修改 gate/hold/门限/mark/ltmo/lsize/wtot/wbusy/lookahead
```

| 分支 | 条件 | 覆盖参数 | 代表用例 |
|---|---|---|---|
| A 只读流式 | `readBytes>0 && writeBytes==0`，且不是 B | 解析器里先判断"warmup && reqSize==256 && reqStride==4096"属 B；否则 `merge_max = (reqSize<=64 ? 512 : 256); priv=32; pool=384; wwin=0`（保留默认 `lwin=32,lpool=36` 与 v3 分类器） | bl00, bl01, bl04, b03, o05, m11, ll17 |
| B 只读大 stride | `readBytes>0 && writeBytes==0 && hasWarmup && reqSize==256 && reqStride==4096` | `open_(); priv=64; pool=0; balance=256` | b02 |
| C 只写无 warmup | `writeBytes>0 && readBytes==0 && !hasWarmup` | `open_(); wmerge_max=512; wmerge_wait=512; wmerge_tmo=20000` | d07, d08 |
| D 只写有 warmup 大请求 | `writeBytes>0 && readBytes==0 && hasWarmup && reqSize>128` | 只设 `lwin=0; lpool=0; priv=8192; pool=0`；**保留 `wwin=32`**（及 `wtot=384,wbusy=64`） | e06 |
| E 只写有 warmup 小请求 | `writeBytes>0 && readBytes==0 && hasWarmup && reqSize<=128` | `open_(); lock_sensor=true; wcnt=128; wlow=16; wgate=2`（`wgate_tmo` 保持默认 600） | e07 |
| F 混合无 warmup | `readBytes>0 && writeBytes>0 && !hasWarmup && reqSize!=128` | `open_(); no_alloc=1` | af01, af03 |
| G 混合无 warmup 128B | 同上且 `reqSize==128` | `open_(); no_alloc=1; wgroup=128; wgroup_mixed=true; wgroup_tmo=2000` | af02 |
| H 混合有 warmup 大请求 | `readBytes>0 && writeBytes>0 && hasWarmup && reqSize>128` | `open_(); balance=64` | g01 |
| I 混合有 warmup 小请求 | `readBytes>0 && writeBytes>0 && hasWarmup && reqSize<=128` | `open_(); warm_only=true; balance=256; rd_rot=4; rd_shift=15` | g02 |

注意：

- 解码顺序严格按上表分支判断；`open_()` 之后可再被同分支后面的字段覆盖（如 B 的 `priv=64` 覆盖 8192）。
- d07/d08 的 `wmerge_wait=512, wmerge_tmo=20000` 与 `merge_max` 无关；两者单位不同（`wmerge_wait` 是队列项数，`wmerge_tmo` 是 NI 周期）。
- 没有 warmup 时 `warm_only` 无实际影响；g02 有 warmup。
- 建议同时提供显式预设覆盖（`dfw.preset=A..I`）便于在内部 ESL 上没有任务描述字段时直接按用例名选预设；自动规则保留给有特征的用例。

### 3.3 配置字段（建议最小集合）

```
dfw.enable=0/1            dfw.auto=0/1               dfw.preset=A..I（可选）
dfw.priv dfw.pool dfw.wwin dfw.wtot dfw.wbusy
dfw.lwin dfw.lfloor dfw.lpool dfw.lpred=1/2 dfw.ltmo_ns dfw.ltmode dfw.lsize dfw.l15open
dfw.gate dfw.hold dfw.hold_div dfw.t1 dfw.t2 dfw.t3
dfw.merge dfw.rmw dfw.rmt
dfw.balance dfw.rdrot dfw.rdsh dfw.warmonly dfw.postwarm
dfw.wmerge dfw.wmw dfw.wmt
dfw.wgroup dfw.wgrmix dfw.wgt
dfw.noalloc（0/1/2；2 表示 warmup 后打开）
dfw.locksensor dfw.lk1 dfw.lk2 dfw.lk3
dfw.wcnt dfw.wlow dfw.wgate dfw.wtmo dfw.lookahead
```

---

## 4. 状态与数据结构

### 4.1 Monitor（3DIO top，每物理链路 1 个）

```
cnt : 0..cnt_max       未还读拍数
```

### 4.2 Core（NI，每核 1 个；数组长度固定 8，下标 = link 组）

```
prescaler               NI 周期计数，初值 0
rd[8], rd_pool          3DIO 读窗口 / 共享池占用（beats）
l15[8], l15_pool        L1.5 读窗口 / 共享池占用（beats）
wr[8], wsum             写窗口 / 全核写占用（beats）
wq                      已许可发送、尚未发出的写数据拍
rdc[8], wrc[8]          每组的在飞读/写请求数（锁信用 / 写信用）
wblock_since[8]         该组写门关闭时的 prescaler 值，初值 0
mark[8]                 组标记（true=L1.5, false=3DIO），初值 = mark_reset_l15
confirmed[8]            已确认位，初值 false
armed[8], deadline[8]   定时器，初值未装定
cb_lv[8]                锁存的 3DIO 等级，初值 0
cb_new[8]               本周期看到的最高非 L1.5 等级，初值 -1
hold[8]                 门控 hold，初值 0
lock_lv[8]              锁存的 COC 锁表等级，初值 0
lk_new[8]               本周期看到的最高锁表等级，初值 -1
read_issued_            本核是否发过读（wgroup 混合判断用）
pool_cap, wtot_cap      共享池/写上限（最终预设不用自适应，等于 pool/wtot）
```

### 4.3 Txn（每笔已发射未完成请求 1 条）

```
link    : 0..7        发射时确定
kind    : DioRead | L15Read | Write
beats   : 发射时拍数
left    : 读剩余 DAT 拍（初值 beats）
cell    : 预留（最终预设不使用 cell_cred，填 0）
```

用目标库已有的 CHI txn id / request id 作 key。读合并后的单笔事务由 NI 自己保存子请求列表（§6.1），完成时逐个通知。

### 4.4 队列项（NI 发射队列）

```
op { addr, size, kind, channel, owner/sub-id ... }
link            入队时按地址映射算出
chan            通道选择结果（合并要求同 chan）
partners/subs   合并时保存原始子请求（用于完成通知）
queuedAt        入队时刻（wgroup 超时、wmerge 超时）
home            目标 HA 的 (die, port) key（wgroup 分组用；不需要时填 0）
```

---

## 5. 纯逻辑语义（DfwCore + Monitor）

以下所有函数在 `enabled=false` 时不得被调用或直接返回"放行/无操作"。

### 5.1 等级与 Monitor

```
level_of(p, owed):
    u = p.level_unit ? p.level_unit : 1
    if owed >= p.t3*u: return 3
    if owed >= p.t2*u: return 2
    if owed >= p.t1*u: return 1
    return 0

Monitor.on_read_req(beats):  cnt = min(cnt_max, cnt + beats)
Monitor.level():             return level_of(p, cnt)
Monitor.on_read_dat():       if cnt>0: cnt -= 1
```

- 只有**读 REQ 被接受下行**时加；只有**一拍读 DAT 真的离开 top 侧/被请求端接受**时减；被 credit 挡住时不得减。
- 多拍事务：每一拍发送前先读 `level()`，再 `on_read_dat()`，取这些拍的最大等级，写到该事务 `dfwLevel = max(原值, maxLv)`。
- 被 COC L1.5 命中、不经过 3DIO 的读不改变 monitor 计数，也不由 monitor 打等级。

### 5.2 读分类与窗口权重

```
excess(n,w) = n > w ? n - w : 0
sub(a,b)    = a > b ? a - b : 0

read_kind(link, beats):
    if !lwin || !mark[link]: return DioRead
    b = max(1, beats)
    if lsize && b >= lsize && !confirmed[link]: return DioRead
    return L15Read

weight(kind, beats):
    b = max(1, beats)
    return kind == L15Read ? max(b, lfloor) : b
```

### 5.3 读准入（无副作用）

```
can_issue_read(link, beats):
    k = read_kind(link, beats)
    w = weight(k, beats)
    if k == L15Read:
        if l15_open && confirmed[link] && beats <= l15_open: return true
        n = l15[link]
        if !(n < lwin || (lpool && l15_pool + w <= lpool)): return false
        return lock_ok(link)
    n = rd[link]
    take = excess(n + w, priv) - excess(n, priv)
    if !(n + w <= priv || (rd_pool + take <= pool_cap && gate_open(link))): return false
    return lock_ok(link)

gate_open(link) = hold ? hold[link] == 0 : cb_lv[link] < gate
```

注意：L1.5 窗口条件故意是 `n < lwin`（不是 `n + w <= lwin`）；3DIO 私有窗口是 `n + w <= priv` 且不看门控。最终预设中 `lcred=0`，因此 `lock_ok` 恒为真（实现仍保留 `rdc` 计数，见 §5.5）。

`on_issue_read(link, beats)`（读真正发射后调用，返回发射时确定的 kind，存入 Txn）：

```
read_issued_ = true
k = read_kind(link, beats); w = weight(k, beats)
if k == L15Read:
    if ltmo_cycles && !(ltmode==1 && confirmed[link]):
        若 !armed[link]: armed=true; deadline = prescaler + ltmo_cycles
    l15_pool += excess(l15[link]+w, lwin) - excess(l15[link], lwin)
    l15[link] += w
else:
    rd_pool += excess(rd[link]+w, priv) - excess(rd[link], priv)
    rd[link] += w
rdc[link] += 1
return k
```

`on_read_beat(link, level, src)`（每拍读数据到达；src==3 表示 COC L1.5）：

```
coc = (src == 3)
if !coc:
    lv = min(level,3)
    cb_new[link] = max(cb_new[link], lv)     // -1 表示本周期还没有
if ltmo_cycles: armed[link] = false
if coc: confirmed[link] = true
if mark[link] == coc: return false(未翻转)
mark[link] = coc
if !coc: confirmed[link] = false
return true(翻转)
```

- COC 命中拍的 `level` 由调用方传 0（`dfwSrc==3 ? 0 : dfwLevel`）。
- 每一拍都要调用；最后一拍之后调用 `on_read_done`。

`on_read_done(link, kind, beats)`（完成时必须用**发射时存下的 kind/beats**，不要用当前 mark 重新分类）：

```
w = weight(kind, beats)
if kind == L15Read:
    l15_pool -= min(l15_pool, excess(l15[link], lwin) - excess(sub(l15[link], w), lwin))
    l15[link] = sub(l15[link], w)
else:
    rd_pool -= min(rd_pool, excess(rd[link], priv) - excess(sub(rd[link], w), priv))
    rd[link] = sub(rd[link], w)
rdc[link] = sub(rdc[link], 1)
```

### 5.4 周期推进与定时器

```
begin_cycle():
    fire = hold && hold_div && ((prescaler % hold_div) == hold_div - 1)
    if fire: 对每个 link: if hold[link]>0: hold[link] -= 1
    prescaler += 1

expire_timers(now_prescaler):
    if !ltmo_cycles: return 0
    for each link:
        if armed[link] && now >= deadline[link]:
            armed[link] = false
            if mark[link]: mark[link] = false; confirmed[link] = false; 计入超时翻转
```

- 周期顺序：`end_cycle()`（上一周期锁存）→ `begin_cycle()`（prescaler 变为本周期值）→ `expire_timers(prescaler)` → 处理待扣写数据拍 → 发读 → 发写。第 0 周期不调用 `end_cycle`。
- `end_cycle()` 把 `cb_new` 锁存进 `cb_lv`：若 `cb_new>=0`：`cb_lv=cb_new`，若 `cb_lv>=gate && hold` 则 `hold[link]=min(hold,255)`；清 `cb_new=-1`。`lk_new` 同理锁存进 `lock_lv`（不涉及 hold）。
- `mark` 翻转计数、超时计数用于统计，不影响判定。

### 5.5 写准入、信用与锁水位

```
can_issue_write(link, beats):
    w = weight(Write, beats)        // 即 max(1,beats)
    if wq_cap && wsum + wq + w > wq_cap: return false      // 最终预设 wq_cap=0
    wwin_on = wwin && !(wr_off_with_reads && read_issued_) // 最终预设 wr_off_with_reads=false
    if !wwin_on || wr[link] < wwin: return true
    reads = sum(rd[l] + l15[l] for l in 0..7)
    if wbusy && wq > wbusy && reads == 0: return false
    return wtot_cap && (wsum + w <= wtot_cap)

lock_ok(link):
    if !lcred: return true              // 最终预设恒 true
    if l15_free && confirmed[link]: return true
    return rdc[link] < lcred || (rdc[link] < lcred + lborrow && lock_lv[link] < lgate)

lock_ok_write(link):                    // 写没有任何无状态前置；调用时可能修改 wblock_since
    if wcnt && wrc[link] >= wcnt: return false
    if lock_lv[link] < wgate:
        wblock_since[link] = 0
        return true
    if wlow: return wrc[link] < wlow
    if wgate_tmo && wblock_since[link] && prescaler - wblock_since[link] >= wgate_tmo:
        return true
    if !wblock_since[link]: wblock_since[link] = prescaler ? prescaler : 1
    return false
```

注意：`wwin=0` 时 `can_issue_write` 在第一条就返回 true，但 `lock_ok_write` 仍要单独检查（e07 的 `wcnt`/`wgate` 就工作在 `wwin=0` 下）。另外，`wlow>0` 的分支在 `wgate_tmo` 之前直接返回，因此 **e07（wlow=16）不会走超时放行分支**：锁水位高时只允许 `wrc < wlow`，其余等待锁水位回落到 `wgate` 以下（或由 `wcnt` 上限挡住）。

写完请求/响应钩子：

```
on_issue_write(link, beats):
    w = beats; wr[link]+=w; wsum+=w; wrc[link]+=1; wblock_since[link]=0
    if !wq_at_dbid: wq += beats

on_write_dbid(beats):  if wq_at_dbid: wq += beats
on_write_beat_sent():  if wq>0: wq -= 1

on_write_done(link, beats):
    w = beats
    wsum = sub(wsum, min(wr[link], w))
    wr[link] = sub(wr[link], w)
    wrc[link] = sub(wrc[link], 1)

on_lock_level(link, level):  lk_new[link] = max(lk_new[link], min(level,3))
on_write_level = on_lock_level
```

- 写请求发射时调用 `on_issue_write`；DBID/CompDBIDResp 到达时调用 `on_write_level(lockLevel)` 与 `on_write_dbid`；写完成（Comp 或 CompDBIDResp 合并完成）调用 `on_write_done`。
- 写数据一拍被本核端口接收时，记 pending，在本周期/下一 DFW 边沿前逐拍 `on_write_beat_sent`。
- `on_issue_read` 中 `rdc` 已计数；读完成 `on_read_done` 中减。最终预设 `lcred=0` 时不影响准入，但计数保留用于统计。

### 5.6 不变量

每次改完状态都成立：

```
rd_pool  == Σ excess(rd[i], priv)
l15_pool == Σ excess(l15[i], lwin)
wsum     == Σ wr[i]
```

`rd_pool` 可短暂超过 `pool`（池上限只限制新借用，已在飞的不回收）；相比本仓库旧版文档，v3 的 `l15_pool` 也允许超过 `lpool`（小请求绕过窗口但仍计账）。仿真结束时：每核所有窗口/池/在飞事务清零；每条链路 `cnt==0`。

---

## 6. 源端调度算法（NI）

### 6.1 读合并（`merge_max > 0`）

**何时允许合并**（`tryMergeRead(head, partner)`，返回合并后 op）：

- `head.op.kind == Read`，非 partial，size ∈ {64,128,256}，且 `msize = size*2 <= merge_max`。
- 在队列中按地址索引找相邻项：先找 `addr + size`（向后），再找 `addr - size`（向前，地址足够时）。找到的候选 `partner` 必须：
  - 同为 Read、非 partial、`size == head.size`、`chan == head.chan`、`link == head.link`；
  - 合并基址 `base = min(addr_a, addr_b)` 满足 `base % msize == 0`；
  - 不是 head 自身。找到第一个满足的即可（队列里可能有多个同地址项，按索引顺序遍历）。
- 合并结果：`op.addr = base`，`op.size = msize`，一次发一个请求，记录两个子请求（按地址从小到大），完成时两个子请求都要各通知一次。

**读合并的等待窗**（最终预设未设 `rmw/rmt`，为 0；仅当设置了才需要）：

- 若队头没有 partner、且 `(merge_wait && queue.size() < merge_wait)` 且（`merge_tmo==0` 或队头等待未到 `merge_tmo*period`）→ 暂不发射队头（return）。
- 支持合并的发射循环里，对每个被考虑的候选都用合并后的尺寸/拍数做准入判断与计数。

**发射延迟（pump defer）**：

- 当 `merge_max>0` 时，同一核在一个发射泵/同一周期内可能连续产生多笔读请求。若不延迟发射，第一笔会立刻发出，后面的同批请求来不及进队列配对。
- 要求在 `merge_max>0` 时，核的一次请求产生/泵循环内**先把这一批新读全部入队，再统一执行读发射**（本仓库做法：pump 开始设 defer 标志，pump 结束后调用一次读/写发射）。关闭态不改变原发射时机。

### 6.2 读发射与 `balance` / `rdrot`

默认严格 FIFO（只看队头；`balance=0` 且 `read_ahead=0`）。

当 `balance > 0` 且调度相位开启（`warmSchedOn`，见 §6.5）时，在队列前 `balance` 项内（访问计数到 `balance` 即停）挑选：

```
for 每个候选 it（最多 balance 项）:
    若 it 不满足 lock_ok(it.link) 或 !can_issue_read(it.link, candBeats): 跳过
    若配置了 cell_cred 再检查（最终预设未用）
    load = rd_inflight(it.link) + l15_inflight(it.link)
    tie  = (it.link + 8 - (coreId % 8)) % 8
    if rd_rot > 0:
        unit  = 1 << rd_shift
        phase = (it.op.addr / unit) % rd_rot
        cur   = (coreId + rdRotSeq) % rd_rot
        tie   = (phase + rd_rot - cur) % rd_rot     // 用 tie 取代 load 比较
        选 tie 最小者；若 tie == 0 提前结束扫描
    else:
        选 load 最小者；load 相同选 tie 最小者
若没有任何候选满足: 本周期不发射
```

- `rdRotSeq`：每发射一笔读（无论哪种模式）若 `rd_rot>0` 就 +1。只有 `balance>0` 且当前调度相位开启时才会走上面的旋转逻辑；否则 `rd_rot` 不生效。
- 同一候选命中的 partner（合并）一并带入：按合并后尺寸检查准入与计拍。
- 还要满足原有核级上限：读在飞数 < ROB 深度、64B 读在飞 + 本次拍数 <= 读上限、原 cbusy/节流限制（最终预设不绕过这些）。
- 发射后：emit 请求（合并则带子请求），`on_issue_read`，写 Txn。若是合并，把 partner 从队列和地址索引移除；移除 head。
- 写 `balance` 只用于读；`balance` 在 g01=64、g02=256、b02=256。

### 6.3 写合并（`wmerge_max > 0`，d07/d08）

合并规则与读相同：size ∈ {64,128,256}、`msize=size*2 <= wmerge_max`、相邻地址、`base % msize == 0`、同 `link`、同 `chan`、非 partial、同 size；写入请求合并后带两个子请求完成。

写发射循环（`wgroup==0` 时）：

```
while 队列非空:
    head = 队头
    if mergeOn:
        if tryMergeWrite(head, partner):
            用合并后 beats 检查 lock_ok_write(link) && can_issue_write(link, beats)
            不满足则 break（整条循环停）
            移除 head 与 partner，emit 合并写（子请求按地址升序），on_issue_write，记录 Txn
            continue
        else:
            hold = false
            if wmerge_wait && queue.size() < wmerge_wait: hold = true
            if wmerge_tmo && head.queuedAt && (now - head.queuedAt) < wmerge_tmo*period: hold = true
            if hold: break        // 等凑批/等超时
    // 未合并：前瞻扫描
    limit = min(lookahead, queue.size())
    遍历前 limit 项:
        从第 2 项起，只考虑 link == head.link 的项（最终预设未开 write_skip/wr_rot）
        找第一个满足 lock_ok_write(it.link) && can_issue_write(it.link, beats) 的项
        找不到: break
        emit 该项，on_issue_write，记录 Txn
```

注意等待窗两个条件在代码里是**独立判断、任一为真就 hold**：队列不足 `wmw` 或队头未超时都会 hold；只有队列已 ≥`wmw` **且** 队头年龄 ≥`wmt` 才在无 partner 时放单笔。`wmerge_tmo=20000` 是 NI/核周期，按 f_NI 换算成实际时间。

### 6.4 按 home 写突发（`wgroup > 0`，af02）

当 `wgroup>0` 且（`!read_issued_ || wgroup_mixed`）时，写发射改为突发模式：

1. **等待窗口**：`full = writeQueue.size() >= wgroup`；`tmo = wgroup_tmo && queue 非空 && (now - front.queuedAt >= wgroup_tmo*period)`；若 `!full && !flushWrites && !tmo` → 本周期不发射。
   - `flushWrites`：当该 block/任务的**全部写都已入队**时置位并立刻调用一次写发射（block 结束提前释放窗口）。必须在弱 agent 能力检查 §2.4-6 中确认此边界 hook。
2. **取批**：把当前 writeQueue 里的所有项取出。若同时开了 `wmerge_max`，先在其中做配对合并（按地址索引，不复用已用项）；否则逐项保留。每项记录 `{op, link, home, subs}`。
3. **按 home 分组排序**：
   - `home` = 目标 HA 的 `(die, port)` key（用目标库地址映射函数的输出，不要自己算）。
   - 对每个 home 做与 coreId 相关的 64-bit 混淆：`x = h ^ ((coreId+1) * 0x9e3779b97f4a7c15)`，再做 splitmix64 finalizer（`x ^= x>>33; x *= 0xbf58476d1ce4e5b9; x ^= x>>33; x *= 0x94d049bb133111eb; x ^= x>>33`）。
   - 按 `(mix(home), home)` 做**稳定排序**（相同 mix/home 保持原顺序）。
4. **按排序顺序发射**：依次检查 `lock_ok_write(link) && can_issue_write(link, beats)` 及（如配置）cell；首个不满足即停止；已发射项 emit、`on_issue_write`、记录 Txn；把剩余项按当前排序放回 writeQueue（`queuedAt = now`，重置年龄），并在必要时恢复地址索引。若队列已空，清 `flushWrites`。
5. 读 `read_issued_` 在第一次成功发射读后置 true。`wgroup_mixed=false` 时纯写核才启用突发；`wgroup_mixed=true`（af02）允许混合核使用。

### 6.5 warmup 边界与 `warmonly`

- warmup 与测量段使用**同一套** DFW 参数与状态。warmup 结束时（warmup 已排空、测量段开始）只清统计计数与在飞表，**不要重置 DfwCore 的窗口、池、mark、hold、lock_lv**（否则测量段从冷状态重新收敛，性能会变差）。
- 只有两件事在结算点变化：
  - 若 `no_alloc == 2`：打开 noAlloc（auto 用 1，不使用 2）；
  - 调度相位：`warmSchedOn` 初始化 = `!post_warm`；warmup 结算时若 `warm_only` → `warmSchedOn=false`；若 `post_warm` → `warmSchedOn=true`；重置 `rdRotSeq=wrRotSeq=0`。
- `warmSchedOn=false` 时：`balance` 不扫描（严格 FIFO），`rdrot` 不参与；g02 即"warmup 内相位错开、测量段恢复顺序 FIFO"。
- auto 的 g02 同时设 `warm_only=true` 和 `balance=256, rd_rot=4, rd_shift=15`。

### 6.6 响应处理

读响应（CompData 到达 NI）：

- 用 tag 查 Txn；找不到或是写则忽略（不计 DFW）。
- 若是该事务第一拍：`on_lock_level(link, txn.lockLevel)`（取整事务合并后的 lockLevel）。
- 计算传给逻辑的 level：`dfwSrc == 3 ? 0 : dfwLevel`；调用 `on_read_beat(link, lv, dfwSrc)`，记录 flip。
- `left` 减 1；最后一拍时：记录 mispredict（实际 L15 = `dfwSrc==3`，预测 L15 = Txn.kind==L15Read），调用 `on_read_done(link, Txn.kind, Txn.beats)`，删 Txn；若是合并读，对每个子请求调用原完成回调（按原地址/大小/owner）。
- 注意：合并事务只对应一条 DFW Txn（beats=合并后拍数）；子请求完成通知不要重复触发 DFW 记账。

写响应：

- DBIDResp / CompDBIDResp：若匹配写 Txn：先 `on_write_level(link, txn.lockLevel)`，再 `on_write_dbid(beats)`；若数据未发则按原流程发数据（写数据仍由原写数据路径发送）。CompDBIDResp 同时按完成处理。
- Comp（或完成时）：`on_write_done(link, beats)`，删 Txn；合并写逐个通知子请求完成。
- 写数据拍被端口接受：累加 pending，随后逐拍 `on_write_beat_sent()`。

---

## 7. 侧带字段与传输层规则

| 字段 | 位置 | 位宽 | 含义 |
|---|---|---|---|
| `noAlloc` | 读请求 REQ（源端→COC→HHA） | 1 bit | HHA 读 miss 时不分配/不填充 L2 |
| `dfwLevel` | 读数据 DAT（3DIO top→请求端） | 2 bit | 链路 owed-beat 等级 0..3 |
| `dfwSrc` | 读数据 DAT | 1 bit | 3 = COC L1.5 本地命中，否则 0 |
| `lockLevel` | 上行响应（COC→请求端：CompData/Comp/DBIDResp/CompDBIDResp） | 2 bit | COC 锁表占用等级 0..3 |

透传规则（若目标库按多 flit 拆分再拼装）：

- `lockLevel`：取各 flit 最大值。
- `dfwLevel`：取各 flit 最大值（3DIO 侧已按事务拍取 max，跨 hop 也取 max）。
- `dfwSrc`：只有**所有** flit 都是 3 才保留 3，否则为 0（有任意一拍不是 L1.5 就算 0）。
- `noAlloc`：请求只有一个；COC 合并时见 §8.1。HHA 读到/转发响应不需要回传 noAlloc。
- 每跳/ring/bridge/3DIO 转发时必须把字段复制到 flit 并回填到事务；不要在跨模块拷贝中被清零。

---

## 8. 3DIO / COC / HHA 接线

### 8.1 3DIO（只在 top / 请求端一侧）

- 每物理链路 1 个 Monitor（8 组与物理链路数无关；这里按物理链路对象实例化）。只放 top 侧，不要 bottom 侧或两侧都放。
- 下行：读 REQ 被接受发往对端时，`on_read_req(beats)`（按 64B 拍，含大请求 512B=8 拍）。
- 上行：读 CompData 每拍离开 top 侧（且真正发出去，不是被 credit 阻塞时）先读 `level()` 再 `on_read_dat()`；整事务取 max 写入 `dfwLevel`（与已有值取 max）。若 128B flit：按 2 拍循环两次。
- 不要动 cbusy 或既有信用模型。

### 8.2 COC

1. **L1.5 命中打标**：在 COC 本地命中并自己构造 CompData 的地方，给**每一拍**写 `dfwSrc=3, dfwLevel=0`（在复制数据之后写，避免被覆盖）。未命中转发的数据 `dfwSrc=0`，`dfwLevel` 原样保留（本仓库 `dfwEnabled ? t->dfwLevel : 0`；打开时不要清零）。
2. **锁表水位（`locksensor`）**：
   - 读取锁表当前占用 `lockUsed` 与容量 `lockCapacity = lockTable × pipeLanes`（取目标 COC 配置，不要硬编码）。
   - `pct = lockUsed * 100 / lockCapacity`（整数除法）；`lockLevel = (pct>=lk1) + (pct>=lk2) + (pct>=lk3)`，默认 50/75/90，要求 lk1<lk2<lk3。
   - 在 COC 构造**每一个上行响应**时（CompData / Comp / DBIDResp / CompDBIDResp）写入 `lockLevel`；未启用时写 0。同时可统计各等级响应次数。
   - 注意锁表占用在请求被授予锁条目时增加、数据下行/完成释放时减少；按目标库实际锁表生命周期读取即可。
3. **noAlloc 合并**：COC 合并缓冲把成员并入同一 DownReq 时：
   - 新建 DownReq 时 `noAlloc = leader.noAlloc`；
   - 每并入一个成员：`down.noAlloc = down.noAlloc && member.noAlloc`（只有全部成员都要求不分配才保留）。
   - 转发到 HHA 的请求携带该 bit。
4. 打开 dfw 不得改变 COC 原合并、锁表、限流、调度行为。

### 8.3 HHA / L2Buffer

- 请求进入 HHA 时保存 `noAlloc`。
- 读 miss 分配/填充 L2 的所有路径（至少：响应处理里的 miss fill、dispatch/fetch 路径里的 fill 判定）在 `noAlloc=1` 时跳过分配/填充，但读数据仍正常从 HBM/下级取回并返回。
- 读命中不受影响（照常返回数据）；写路径不受 noAlloc 影响。
- 若目标库 HHA 的 L2 fill 只有一处或结构不同，按语义在"读 miss 会写入 L2 行/发起 fill"的每个点加 `&& !noAlloc`，并记录位置。

---

## 9. NI 周期时序（打开时）

1. 每个 NI 周期边沿（`dfwEdge`）：若到了新周期：上一周期锁存 `end_cycle()` → `begin_cycle()` → `expire_timers()`（可能翻转 mark/confirmed）→ 统计。
2. 处理已记下、端口接收的写数据拍：逐拍 `on_write_beat_sent()`。
3. 发射决策（事件驱动，不必等下一个边沿）：当流水线/队列有可发请求时：
   - 读：按 §6.1–6.2 选择并准入；`on_issue_read`；存 Txn。
   - 写：按 §6.3–6.4 选择并准入；`on_issue_write`；存 Txn。
   - 顺序默认先读后写（最终预设未开 `wr_first`）。
   - 打开时**不再受**原有"每 N 周期发一个请求/令牌桶"的节拍限制；一个周期可以发多笔，但只受 SD 窗口、队列/核在飞上限和网络原有 credit 约束。端口/credit/cbusy 模型仍照常限制，不得绕过。
4. 响应到达立即处理（不等周期边沿）：读每拍 `on_read_beat` / 最后一拍 `on_read_done`；写 DBID/Comp 见 §6.6；写数据拍被端口接受记 pending。
5. 核侧 block 结束：若开了 `wgroup`，调用 flushQueuedWrites 的等价动作。

> 周期级细节提示：本仓库把 DFW 状态机（窗口/定时器/hold）按核周期推进，但请求发射本身在产生请求的立即时刻完成；不要把发射额外拖到下一个边沿。合并开启时同一 pump 内先收集再发射（§6.1）。若目标库是离散事件仿真，按其周期边界触发同样的顺序即可。

---

## 10. 建议移植顺序（P3/P4 细化）

每步都先跑关闭态回归：

1. **基础读准入**（默认参数、不合并）：只接 `can_issue_read/on_issue_read`、响应 `on_read_beat/on_read_done`、3DIO monitor、COC dfwSrc。验证只读用例方向正确（如 bl00/bl01 若有）。
2. **基础写准入**（默认 wwin=32/wtot/wbusy）：接 `can_issue_write/on_issue_write` 与 DBID/写完成/写拍钩子。验证只写用例（d07/e06）。
3. **自动预设 + 读流式预设 A/B**：接 `dfw.auto` 解码；先 A（窗口+merge），再接 pump defer；再 B（balance）。
4. **写流式预设 C/D**：C 接读合并（wmerge）与等待窗；D 只是参数覆盖（验证 open 读窗口 + 默认写窗口）。
5. **混合预设 F/H/I**：F 接 noAlloc 全链路（COC AND、HHA skip）；H 接 balance=64；I 接 `warmonly` + `rdrot/rdsh`（需要 lane/地址相位与 warmup 边界 hook）。
6. **锁水位预设 E**：接 COC lockLevel 打标+透传、NI `on_lock_level/lock_ok_write/wcnt/wlow/wgate`；验证 e07。
7. **写分组预设 G**：接 wgroup、home key、稳定排序、block 结束 flush。
8. 全部 8 组预设一起回归；检查 stats 和不变量。

---

## 11. 验收测试

### 11.1 纯逻辑单测（手算断言）

基础参数（§3.1 默认，1.5GHz → hold_div=48, ltmo_cycles=96）：

1. 等级：`level_of(319)=0, 320=1, 511=1, 512=2, 1023=2, 1024=3`；saturate：monitor 加 4000、再加 200 → 4095，level=3。
2. 默认 `mark_reset_l15=true`，未确认组：`read_kind(0,1)=L15Read, (0,2)=DioRead, (0,8)=DioRead`；`weight(L15,1)=3, (L15,8)=8, (Dio,1)=1`。
3. L1.5 窗口：连续 11 次发射 (link0, 1 beat) 后 `l15[0]=33, l15_pool=1`；第 12 次仍可发（`n<lwin` 不成立，但 `l15_pool+3=4<=lpool=36`）；再连续 11 次后 `l15[0]=66, l15_pool=34`，此时 `can_issue_read(0,1)` 为假（`34+3=37>36`）。若 `lpool=0`，投满 `l15[0]>=32` 后不能再发。
4. v3 定时器：未确认组发射 1-beat L1.5 读后 `armed=true`；96 周期后未收到读数据 → `mark=false, confirmed=false`；若期间收到任何读数据先清 armed；`ltmode=1` 时已确认组发射不再装定时器。
5. 翻转：收到 `src=3` 拍 → `confirmed=true, mark=true`；收到非 COC 拍（level 1）→ `cb_new=1, mark=false, confirmed=false`；`end_cycle` 后 `cb_lv=1`，`hold=4`；`begin_cycle` 在第 48、96、144、192 次调用后令 hold 依次 3、2、1、0（`gate_open` 在第 192 周期后为真）。
6. 3DIO 私有窗口：reset 默认参数，link0 连续发射 3×8 beats：`rd[0]=24, rd_pool=0`；第 4 次 8 beats：`rd[0]=32, rd_pool=8`；再 23 次 8 beats 后 `rd_pool=192`，下一次 8/1 beats 均不可发；`on_read_done(0,DioRead,8)` 后 `rd_pool=184`，且 `invariant_ok()`。`rd[0]=24` 且 `hold[0]>0` 时再发 8 beats 被门控挡住；但 `rd[0]=0` 时 8 beats 仍可发（私有窗口不看门控）。
7. 写默认：`wwin=32, wtot=384, wbusy=64`：`wr[0]=0` 可发任意；`wr[0]>=32, wq=65, reads=0` 时不可发；`wq=64` 且 `wsum+beats<=384` 可发。`on_issue_write` 后 `wr,wsum` 增加、`wrc` +1；`wq_at_dbid=1` 时 `on_issue_write` 不增加 wq，`on_write_dbid` 才加；每个 `on_write_beat_sent` 减 1；`on_write_done` 释放窗口。
8. e07 写门控（`wcnt=128, wlow=16, wgate=2, wwin=0`）：`lock_lv=1` 时只要 `wrc<128` 放行；`lock_lv=2` 时 `wrc<16` 放行，`wrc>=16` 被挡住（因 `wlow>0`，不走 `wgate_tmo` 超时）；`wrc>=128` 任何锁水位下都不放行（`wcnt` 硬上限）。只有 `wlow=0` 时才会在 `wblock_since` 记录后等待 `wgate_tmo` 周期放行。
9. 合并：两个 64B 请求 addr 0x0/0x40 → 合并成 128B@0x0；addr 0x40/0x80 → base=0x40 不是 128 对齐 → 不合并；两个 128B 0x100/0x180 → 不合并（0x100 对 256 不对齐），0x0/0x80 → 256B@0x0；两个 256B 且 base 512 对齐 → 512B。不同 link 或 chan → 不合并。`merge_max=256` 时 256+256 不合并。
10. 写合并等待窗：两个条件任一为真就 hold——`(wmerge_wait && size < wmerge_wait)` 或 `(wmerge_tmo && age < wmerge_tmo*period)`。因此只设 `wmerge_wait=512, wmerge_tmo=20000` 时：队列 <512 或队头年龄 <20000 周期都会 hold；只有队列 ≥512 **且**队头年龄 ≥20000 周期、又没有 partner 时才放行单笔。断言：`!(wait && size<wmw) && !(tmo && age<tmo)` 才不被 hold。
11. g02 相位：`rd_rot=4, rd_sh=15`（unit=32768B）：`addr=0` → phase 0；`0x8000` → 1；`0x10000` → 2；`0x18000` → 3。coreId=0、rdRotSeq=0 时优先 phase 0；发射一次后 rdRotSeq=1，优先 phase 1。`warmSchedOn=false` 时不旋转、按 FIFO。
12. balance tie：`balance=64, link` 相同时 tie=(link+8-coreId%8)%8，coreId=3 时 link3 tie=0 优先。
13. 锁水位：容量 384，占用 192 → pct=50 → 默认门限下 level=1；288 → 75 → level=2；346 → 90 → level=3；384 → 100 → level=3。
14. noAlloc 合并：leader noAlloc=1 与成员 1 → 1；任一成员 0 → 0；leader 0 → 0。
15. 不变量：所有上述操作后 `invariant_ok()` 为真；构造完成后 `total_residual()==0`。

### 11.2 集成不变量与关闭态

- **关闭态回归**：同配置、同输入、同随机种子，与未改动的 ESL 的事务数、完成周期、日志关键计数完全一致（不接受"接近"）。
- **打开态不变量**：每个周期（或每个边沿）检查 `rd_pool/l15_pool/wsum` 公式；仿真结束各核窗口/池清零、Txn 表为空、每条 3DIO 链路 `cnt==0`。
- **计数守恒**：monitor `on_read_req` 加总拍数 == `on_read_dat` 减总拍数（只对经过 3DIO 的读数据）；COC L1.5 命中不改变 monitor；HHA 收到的读请求 `noAlloc=1` 数与 COC 合并结果一致。
- **侧带**：跨 ring/3DIO 往返后 `dfwLevel <= 3, dfwSrc∈{0,3}, lockLevel∈{0..3}`；多 flit 拼接的 `dfwSrc` 规则正确（测试一条混合 flit）。
- **无死锁**：打开任意预设跑完所有用例；结束有进度（完成事务数 > 0），无永久阻塞。特别是 e07 的锁门控必须有 `wgate_tmo` 防饥饿，wgroup 必须能靠 block end/flush 或超时释放。

### 11.3 预设方向性与报告目标

在内部可用的对应用例/等价负载上，对每个预设检查 `makespan_on < makespan_off`（至少不显著变差，允许 1% 内波动，但报告里 17/17 全为正收益）：

| 预设 | 代表用例 | 预期主要机制 | 检查点 |
|---|---|---|---|
| A | bl00/bl01/bl04/b03/o05/m11/ll17 | merge + priv32/pool384 + wwin0 | 读带宽上升、完成时间下降；bl04（merge=512）收益应最明显 |
| B | b02 | balance=256 + priv64 | 读流完成时间改善 |
| C | d07/d08 | 写合并 512 + 等待窗 | 写带宽上升、完成时间下降 |
| D | e06 | open 读窗口 + 默认写窗口 | 小幅改善，无回归 |
| E | e07 | locksensor + wcnt/wlow/wgate | 写完成时间改善；锁等级分布有效、无饥饿 |
| F | af01/af03 | noAlloc | 读/写带宽小幅提升 |
| G | af02 | noAlloc + wgroup/home 分组 | 改善，无死锁；flush 释放正常 |
| H | g01 | balance=64 | 改善 |
| I | g02 | warmup 相位错开，测量段 FIFO | 改善；warmup 后 warmSchedOn 关闭（可从日志确认） |

验收只要求方向正确与不变量成立；**不要为了追本仓库具体百分比去改参数或加特判**。若某预设明显变慢或挂死，按 §13 排查。

---

## 12. 建议统计（便于对比与排障）

每核：`dfwFirstBusy`、`markFlips`、`l15Timeouts`、`mispredict`、`rdBorrowIssues`、`wrBorrowIssues`、`lkRdBlocks/lkWrBlocks`（锁/信用挡住的次数）、`wqMax`、`poolMismatch`（不变量失败计数）。
每链路（monitor）：`owedMax`、`level` 直方图。
COC：`lockLevel` 0..3 各等级响应次数、L1.5 标记拍数。
HHA：因 noAlloc 跳过 L2 分配的读 miss 数。

---

## 13. 常见故障对照

| 症状 | 最可能原因 | 查法 |
|---|---|---|
| 打开后挂死/不再前进 | `on_read_done` 未在最后一拍调用；Txn 没删；合并子请求重复/未完成；写门控（`wlow=0` 时）无超时；wgroup 无 flush/超时 | 打印 `total_residual()`、各 Txn left；检查 wgate_tmo 与 flush |
| 关闭态结果变了 | 钩子没有被 `enabled` 包住；原发射节拍/路径被停掉；侧带字段默认值/拷贝改变了原行为 | 关闭态回归 + 二分注释改动 |
| `rd_pool` 单调增 | 退窗口用错 `excess` 公式；完成时用了当前 mark 而非存下的 kind/beats | 每周期 `invariant_ok()` |
| L1.5 永不确认 | COC 只给第一拍写 `dfwSrc=3`，拼装时被清 0；NI 只看第一拍 | 打印每 flit `dfwSrc`；确认所有拍都是 3 |
| 等级恒 0 | Monitor 放到 bottom 侧；或在减计数之后才取 level；读数据没经过 3DIO | 打印 cnt 与每拍 level；先读后减 |
| hold 不递减 | `%hold_div == hold_div-1` 边界写错；第 0 周期误减 | 单测 `begin_cycle` 前 200 周期 |
| 私有窗口被门控误挡 | 把 `gate_open` 放进了 `n+w<=priv` 分支 | 对照 §5.3 |
| 窗口永不关闭/永不打开 | 用了 `n+w<=lwin` 而不是 `n<lwin`；`lpool=0` 判断写反 | 对照 §5.3 |
| 写永远不能借 | 在 `on_issue_write` 就加了 wq（应等 DBID）；目标库无 DBID 概念 | 对照 §5.5；无 DBID 按 §2.4 报告 |
| merge 没有发生 | 同一周期请求边产生边发射，后续请求没进队；base 对齐条件不满足；link/chan 不同 | 加 pump defer；打印合并前后 addr/size |
| wgroup 队列长期不释放 | block 结束 hook 没触发；`wgroup_tmo` 单位错（周期不是 ns）；`read_issued` 条件挡了纯写核 | 打印 queue size、queuedAt、flushWrites、read_issued |
| g02 测量段反而变慢 | 没在 warmup 结算时关闭 `warmSchedOn`；或把 DfwCore 整体重置了 | 打印 warmSchedOn 与窗口状态 |
| e07 无改善或卡住 | lockLevel 没透传到 NI；锁表容量/水位百分比算错；`wcnt/wlow/wgate` 判断顺序写错；误以为 wlow>0 会走超时 | 打印 lock_lv、wrc、wblock_since；对照 §5.5 |
| noAlloc 无效 | COC 合并后 noAlloc 被覆盖/没有按 AND；HHA 漏了某条 fill 路径 | 打印各层 noAlloc 与 HHA skip 计数 |

---

## 14. 禁止事项（汇总）

- 不要按物理链路数改组数；核侧永远 8 组，monitor 每物理链路一份。
- 不要在完成时按当前 mark 退窗口；用发射时存的 kind/beats。
- 不要让 `l15_open` 跳过计账（最终预设 l15_open=0，不使用）。
- 不要给已确认组启动定时器（`ltmode=1`）。
- 不要把等级合并进 cbusy，打开后也不要走原 cbusy 限速来替代 dfw 窗口。
- 不要在 warmup 结算时重置 DfwCore 状态（只清统计/在飞表并处理 warmonly/noalloc2）。
- 不要在合并时拆成多个小请求绕过合并语义；大请求尺寸不支持就停下报告。
- 不要修改预设参数（尤其 priv/pool/wgate 等），不要为单个用例加特判。
- 不要实现 §3 之外的实验参数。
- 不要改 L2Buffer/HHA 原有分配策略之外的行为、不改 ring/highway 调度、不改 credit/cbusy 模型、不改数据位宽。
- 关闭时，所有新增调度、侧带打标、字段拷贝都不执行，走原路径。

---

## 15. 给弱 agent 的分步提示模板（可直接作为任务单）

> 任务：按 `srcfc_dfw_auto_esl_port.md` 在内部 ESL 中移植自适应源端流控。
> 先只做 P0：在目标代码库中找到 H1–H11 挂点与 §2.4 的 6 项能力，按表输出"文件:行号 / 函数 / 验证方法 / 是否支持"，不要改代码。找不到就列出搜索过的关键词与文件。完成后等我确认再进入 P1。

之后每一步给单独任务单，例如：

> 任务：在目标 NI 中接读准入（`can_issue_read`/`on_issue_read` 与读响应钩子），保持 `dfw.enable=0` 时行为不变；只开默认参数、不开 auto/merge/balance。提交前运行关闭态回归和秒级读用例，报告：打开前后完成时间、monitor cnt 结束值、`invariant_ok` 失败次数、Txn 残留数。不要修改写路径或其他模块。

每一步都要求 agent 报告：

1. 改了哪些模块（目标库自己的文件名/函数名）；
2. 关闭态回归是否逐项一致；
3. 打开态的 invariants 与统计；
4. 遇到的不支持项/疑问（不要自行绕过）。

验收以行为不变量与方向性结果为准，不要求逐周期复现本仓库的百分比。
