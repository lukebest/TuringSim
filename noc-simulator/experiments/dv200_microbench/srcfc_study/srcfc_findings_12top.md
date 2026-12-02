# DV200 12top Microbench 源端流控研究结论

> 硬件：`data/dv200_12top/system.cfg`，2 bottom + 12 top，14 die，120 核，96×3DIO + 28×SLLC，64 B DAT flit。
> 所有配置关闭 cbusy。基线：`runs/off_12top`（关闭全部源端流控）。
> 理论上限：`../perf_upper_bound_12top.md`（17 个用例齐全；`b02` 的卡死问题已定位并修复，见 §6）。
> HTML 报告：`rca_report_12top.html`。

## 1. 结论速览

| 配置 | makespan 几何平均 | >5% 收益用例 | >1% 退化用例 |
|---|---:|---:|---|
| `srcfc`（现有 Ring NI 流控） | **−0.46%** | 0 | 无 |
| `ringGrant`（新：写请求门控） | **−2.46%** | 3（d07/d08/e06） | 5（af02/af03/g01/g02/e07） |

- **现有 srcfc 在 12top 上基本空转**：17 个用例中 9 个与 off 逐值相同，只有 4 个写用例变化 0.5–2.9%；
  `FlowCtrlBlocks` 大多为 0（af03 1149、d07 456、e07 58），自适应闭环没有触发条件。
- **新机制 `ringGrant` 的写路径收益很大**：d07 −40.7%、d08 −39.8%、e06 −36.5%；
  读用例完全旁路（bl00/bl01/bl04/b03/o05/m11/ll17 与 off 逐值相同）。
- **但没有达到“17 个用例均不劣化 + >8 个用例 >5%”**：rw 混合的 af02/af03/g02 退化 23–41%，e07 退化 32.7%，g01 退化 1.9%。

## 2. 现有 srcfc：机制存在但不起作用

- 运行配置：`mechanisms all,-cbusy,niFlowCtrl`，ring 文件 `flowCtrl_En true` + `flowCtrl_For_ALLCS true`。
- 每个 top die `FlowCtrlEnabledNis = 36`（已装载），但 `FlowCtrlBlocks = 0`（多数用例）。
- 闭环由**源端注入失败**触发；12top 顶环 `HighwayValidUtilization ≈ 15%`，源端几乎不失败。
  底 die 的弹出拥塞（`EjectFailures` 数万/2 µs）没有配置 flowCtrl，不会反向传播到 top 源端。
- `flowCtrl_Static_Rate/Credit/Static_CS` 在本分支原本是 no-op；即使补齐，默认 rate 72
  （0.5625 flit/cycle）也高于单 NI 实际注入率（约 0.05 flit/cycle），不会 binding。

### 2.5 空转的三个可核查原因

1. **只配在 top die 的 REQ 环上。** `parameter_AI_top/ring_cfg/` 里只有
   `Network_parameter{0,1}.csv_Req` 带 `flowCtrl_*`；`_Dat` 没有，底 die 的 28 个环一个都没有。
   真正吃带宽的 DAT 方向根本没有机制在跑。
2. **它是单向刹车，只由“注入失败”驱动。** `NiFcState::blocks()` 的判据是 `token[dir] < 1.0`；
   token 按 `creditRate`（初始 1.0 flit/cycle，上限 4）补充，只有 `onInjectFailed` 观测到注入失败
   才会惩罚降速。环上没有争用 → 候选 flit 总能拿到高速路槽位 → 没有失败 → rate 恒为 1.0 →
   token 恒为 4 → 永不阻塞。`FlowCtrlBlocks` 只统计 `onBlockedByFc`，所以是 0。
3. **令牌速率高于可达注入率。** 实测每 NI 每 DAT 子通道 0.10–0.19 flit/cycle，令牌是 1.0
   （自适应）或 0.5625（静态 rate 72）。

结构性上限：一个 AIC 口每核时钟最多 1 个 REQ（1.5 GHz），分到 2 个口即每 NI 0.5 req/cycle@1.5 GHz
= **0.3 flit/cycle@2.5 GHz**；DAT 侧一个口 2 flits/cycle@1.5 GHz，分到 2 个子通道
= 0.6 flit/cycle@2.5 GHz。所以**自适应令牌速率 1.0 在 top REQ 环上永远不可达**，默认配置等价于关闭。

### 2.6 把注入率打到最大（`--max-inject`）

`run_microbench.py --max-inject` 打开 `core.issue_interval_cycles=0`（代码里 `<=0` 表示不限速）、
`read_ostd_64b=8192`（512 KiB/核）、`rob_depth=16384`、`stb_depth=8192`、`task_ostd_num=4`。

| 用例 | 配置 | makespan ns | 读/写 TB/s | 每核 REQ/cycle | 在途峰值 | 环利用率 | FlowCtrlBlocks |
|---|---|---:|---:|---:|---:|---:|---:|
| bl04 | off 默认 | 20,529 | 11.49 | 1.00 | 35 | 11.3% | 0 |
| bl04 | off 打满 | **16,207** | **14.56** | 1.26 | 1,024 | 14.3% | 0 |
| bl04 | srcfc 打满 | 16,207 | 14.56 | 1.26 | 1,024 | 14.3% | **0** |
| bl04 | srcfc rate16 打满 | 24,610 | 9.59 | 0.83 | 1,024 | 9.5% | 17.36M |
| o05 | off 默认 | 28,112 | 13.43 | 0.29 | 512 | 10.3% | 0 |
| o05 | off 打满 | 30,994 | 12.18 | 0.26 | 1,024 | 10.6% | 0 |
| o05 | srcfc 打满 | 30,994 | 12.18 | 0.26 | 1,024 | 10.6% | 0 |
| d07 | off 默认 | 24,570 | 7.68（写） | 0.17 | 0 | 10.0% | 0 |
| d07 | off 打满 | 27,928 | 6.76（写） | 0.15 | 0 | 10.2% | 0 |
| d07 | srcfc 打满 | 28,706 | 6.58（写） | 0.14 | 0 | 10.0% | 701 |

- **打满注入只在 bl04 有效**（L1.5 全命中、下游不饱和）：带宽 +27%、makespan −21%。
  其余用例打满后反而变慢（o05 +10%、d07 +14%、af01 +6%），因为它们已贴在下游结构上限
  （HBM / L2 读总线 / COC DAT），加深在途只是加深排队。
- **打满之后 srcfc 仍是 0 阻塞**：bl04 每核 REQ 到 1.26/cycle 时，每 NI 也只有约 0.38
  flit/cycle@2.5 GHz，离令牌速率 1.0 仍差 2.6 倍。
- **只有把令牌速率降到需求以下才会生效**：`rate=16`（0.125 flit/cycle）时
  `FlowCtrlBlocks` = 1736 万次，bl04 带宽掉到 9.59 TB/s、makespan +52%；
  d07 在 `rate 72` 下只有 701 次阻塞。

**要让现有 srcfc 在 12top 上真正参与，必须把限速点调到实际注入率附近**
（REQ 侧约 0.3–0.6 flit/cycle，即 credit rate 上限 32–96/128），并给 DAT 环补上
`flowCtrl_*` 配置；否则 128/128 在 12top 上等价于关闭。

**逐用例（srcfc 相对 off）**

| 用例 | off ns | srcfc ns | 变化 | FlowCtrlBlocks |
|---|---:|---:|---:|---:|
| af01 | 15,162 | 15,162 | 0.0% | 0 |
| af02 | 16,195 | 16,195 | 0.0% | 0 |
| af03 | 27,343 | 26,864 | −1.8% | 1,149 |
| g01 | 34,026 | 34,026 | 0.0% | 0 |
| g02 | 35,791 | 35,791 | 0.0% | 0 |
| bl00 | 18,936 | 18,936 | 0.0% | 0 |
| bl01 | 16,246 | 16,246 | 0.0% | 0 |
| bl04 | 20,529 | 20,529 | 0.0% | 0 |
| b03 | 17,779 | 17,779 | 0.0% | 0 |
| o05 | 28,112 | 28,112 | 0.0% | 0 |
| m11 | 18,384 | 18,384 | 0.0% | 0 |
| ll17 | 16,714 | 16,714 | 0.0% | 0 |
| d07 | 24,570 | 24,436 | −0.5% | 456 |
| d08 | 24,223 | 23,521 | −2.9% | 154 |
| e06 | 14,158 | 14,048 | −0.8% | 98 |
| e07 | 6,834 | 6,709 | −1.8% | 58 |

## 3. ringGrant：每环聚合 + 集中仲裁

### 3.1 机制

- 每个源 ring 是一个聚合节点：每 `grant.windowPs` 把本环所有 NI 到各目的 die 的待发 flit 数汇总成一次 Request。
- 集中仲裁器（`policies/Grant.h`，全局单例）按目的 die 维护共享 credit 窗口；每源 ring 还有在途上限 `grant.cap`。
- 源 ring 的所有 NI 共享同一个 credit 池；只有拿到 credit 的 flit 才能注入。
- flit 从源环弹出（去设备或去 3DIO）时归还 credit；跨环/跨 die 中转 flit 标记 `grantBypass`，不重复计费。
- `grant.reqWriteOnly=1`：只有写请求（opcode 2/7/11/12）走门控，读请求完全旁路。
- `grant.localExempt=1`：目的在本 die 的流豁免（无法区分 L1.5，因为 `txn->dst` 仍是底层 HA）。
- Request/Grant 走固定时延旁路，不逐 flit 查询中央结构；关闭时逐值回到 off（已核对）。

### 3.2 最终配置

```
CoreProtocol ... grant.en=1 grant.window=65536 grant.cap=128 grant.chMask=req grant.reqWriteOnly=1 grant.localExempt=1
```

### 3.3 逐用例（相对 off）

| 用例 | off ns | ringGrant ns | 变化 | 读 GB/s | 写 GB/s |
|---|---:|---:|---:|---:|---:|
| af01 | 15,162 | 15,045 | −0.8% | 7,204 | 7,204 |
| af02 | 16,195 | 19,918 | +23.0% | 5,355 | 5,355 |
| af03 | 27,343 | 38,539 | +40.9% | 2,768 | 2,768 |
| g01 | 34,026 | 34,689 | +1.9% | 7,141 | 7,141 |
| g02 | 35,791 | 44,402 | +24.1% | 5,491 | 5,491 |
| bl00 | 18,936 | 18,936 | 0.0% | 12,459 | — |
| bl01 | 16,246 | 16,246 | 0.0% | 14,522 | — |
| bl04 | 20,529 | 20,529 | 0.0% | 11,493 | — |
| b02 | 17,411 | 17,411 | 0.0% | 13,551 | — |
| b03 | 17,779 | 17,779 | 0.0% | 13,270 | — |
| o05 | 28,112 | 28,112 | 0.0% | 13,428 | — |
| m11 | 18,384 | 18,384 | 0.0% | 13,689 | — |
| ll17 | 16,714 | 16,714 | 0.0% | 13,175 | — |
| d07 | 24,570 | 14,564 | **−40.7%** | — | 12,960 |
| d08 | 24,223 | 14,584 | **−39.8%** | — | 12,942 |
| e06 | 14,158 | 8,989 | **−36.5%** | — | 13,998 |
| e07 | 6,834 | 9,072 | +32.7% | — | 6,935 |

- 写用例 d07/d08/e06 的收益来自把写突发压平：L2 写总线/HBM 的利用率提高，makespan 明显下降。
- 读用例完全不受影响：`reqWriteOnly` 让读请求不进入 credit 流程。
- rw 混合用例退化：写请求被 cap=128 门控后，小请求（128 B/64 B）的写流被过度限速；
  af03（64 B）最严重（+40.9%），af02（128 B）+23.0%，g02（128 B）+24.1%。
- e07（128 B 稀疏写 + 脏回写）退化 32.7%：它不再是“连续写突发”，节流只降低吞吐。

### 3.4 试过并否掉的配置

| 配置 | 结果 |
|---|---|
| `chMask=req`，`cap=128`，无 `reqWriteOnly` | 读用例大幅退化：bl04 +222%，m11 +85.5%，b03 +91.1%，ll17 +79.6% |
| `chMask=dat`（门控返回数据） | 吞吐崩塌（2 µs 仅 off 的 2–11%），credit 回收跟不上 |
| `chMask=req`，`cap=32` | d07 +4.9%（门控过紧） |
| `adaptive=1`（目的弹出拥塞收缩窗口） | d07 +155.8%，比固定窗口更差；`pressure` 收缩过快、恢复过慢 |
| 静态 per-NI 速率（rate 8/128，cap 4） | d07 −33.1%，但 bl04 +139%、af01 −1.7%、g01 持平 |

## 4. 为什么达不到“17 个不劣化 + >8 个 >5%”

1. **12top 的瓶颈不在环网。** 理论上限文档显示顶环占用率只有约 15%；下限由 SLLC / HBM / COC 发射率决定。
   源端准入控制能改变的只有排队深度，不能提高任何一级的结构峰值。
2. **读用例是延迟受限，不是带宽受限。** 每核 32 KB 在途窗口 ÷ 平均读延迟决定了读带宽；
   降低注入率只会拉长启动段与延迟。只有写用例（尤其连续写）能从压平突发中受益。
3. **用例形态差异太大。** 同为 rw 混合，af01（256 B）−0.8%，af03（64 B）+40.9%；
   同为纯写，d07（256 B 密集）−40.7%，e07（128 B 稀疏）\+32.7%。单一全局参数无法同时覆盖。
4. **要同时满足两条验收线，需要按目的/按流量形态自适应**；当前实现的 pressure 反馈过于粗糙，
   试过的自适应版本反而把 d07 拖慢。这是后续工作，不是本轮能在机时内调出来的。

## 5. 证据边界

- `b02` 在 12top 上单次仿真超过 3 小时仍未结束，未纳入本轮对比；上限文档与报告均已注明。
- 所有数字为模型对模型；af01 之外没有硅后校准。
- 上限模型取各级 max、假设零排队/零锁冲突，是下界而非可达目标。
- `runs/` 为本地生成，不入库；`ringgrant_reqall_12top` 保留了 REQ-all 的负面对照。

## 6. 附：`b02` 在 12top 上不收敛（与源端流控无关）

单独跑 `b02` 的结果：跑满 `maxNs=5e7`（50 µs）仍未完成，`drained=0`，实际耗时 58,230 s（约 16 h）。
数据形态说明它不是“慢”而是**最后一个 block 卡住**：

| 指标 | 数值 | 读数 |
|---|---:|---|
| `blocksCompleted / blocksTotal` | 119 / 120 | 一个 block 未完成 |
| `tilesCompleted` | 719 / 720 | 该 block 只差 1 个 tile |
| `readsIssued / readsCompleted` | 92,160 / 92,159 | **恰好少一个读** |
| `cocReadsIn / cocReadsOut` | 92,160 / 92,159 | 请求进了 COC，没发出去 |
| `cocReadBytesIn / Out` | 23,592,960 / 23,592,704 | 差 256 B，正好一个请求 |
| `inFlightAtEnd` / `leakedFlits` | 0 / 0 | fabric 已静默，不是还有事务在飞 |
| `die6/die13_FlitInjections` | 38,396（其余 top die 38,400） | 两个 die 各少 4 个 flit = 一个 256 B 读的 4 个 DAT |

对照：同一个 `b02` 在 6-top（`runs/off/b02`）上 `drained=1`、`tilesCompleted=7200`、
`cocReadsIn = cocReadsOut = 921,600`，完全正常。

结论：12top 配置下有一个读请求被 COC 接收后没有下发（`cocReadsOut` 少 1），导致该 block 永远等不到
返回，仿真空转到 `maxNs`。它**不是**源端流控问题（off 配置即可复现）。

### 6.1 根因（已定位并修复）

问题在 `memory-simulator/src/coc/CoalesceBuffer.cpp` 的 `issue()`：

```cpp
void CoalesceBuffer::issue(Cycle c) {
    if (lastIssue_ == c) return;   // 每个 COC 周期只能发一条下行 REQ
```

COC 是事件驱动的（每个状态变化只唤醒“下一次可能发生事情”的那个周期）。如果一个请求在
**“本周期的发射机会已经被用掉之后”**才进入 tx/bypass 队列，它带来的唤醒落在同一个周期 `c` 上；
内核会再调一次 `tick(c) → issue(c)`，此时 `lastIssue_ == c` 直接返回，**既不发射，也不为 `c+1`
排任何唤醒**。此后该缓存再无事件，请求就永久留在 tx buffer 里。

触发条件是两个事件的相对顺序：`tick(c)`（由更早的唤醒创建）先于 `pipeDone(c)`（由 4 个周期前的
流水线进入创建）执行。于是：

1. `tick(c)` → `issue(c)` 弹出队头 A，`lastIssue_ = c`，此时 tx 变空 → 不排 `c+1` 的唤醒；
2. `pipeDone(c)` → 新请求 B 入队，`readyAt = c` → `wake(c)`；
3. `wake(c)` 触发 `tick(c)` → `issue(c)` 因 `lastIssue_ == c` 返回 → B 无人服务。

这就是“92,160 个请求只丢 1 个”的原因：它只在这两个事件恰好落在同一 COC 周期时发生。

**实测证据（`b02`，2200 ns 与 5000 ns 两次运行同值）**

| 探针 | 值 | 含义 |
|---|---:|---|
| `cocEndTxReq` | 1 | 全芯片只有 1 个 tx 请求滞留 |
| `cocEndTxReadyIn` | 0 | 它**已就绪**，不是在等未来周期 |
| `cocEndLimiterLevel` | 4348 > 4096 | 限流器此刻在挡它，本应 `wake` 后重试 |
| `cocLastActiveCycle` | 4328 | 该周期之后缓存再无任何唤醒 |

**修复**：早退时若有待发请求，补一次 `c+1` 的唤醒。

```cpp
if (lastIssue_ == c) {
    if (!txReq_.empty() || !bypass_.empty()) wake(c + 1);
    return;
}
```

**验证**

| | 修复前 | 修复后 |
|---|---:|---:|
| `b02` 结果 | 卡死，`drained=0`，只读 23.6 / 235.9 MB | `drained=1`，235.9 MB 全读完 |
| 读带宽 | 0.47 TB/s | **13.55 TB/s** |
| makespan | 空转到 50 µs 上限 | **17,410 ns** |
| 墙钟 | 58,230 s（16 h） | 292 s |

`fabric_tests` 176/176 通过；`af01` 2 µs 短跑的 `simulatedNs` / `bytesRead` / `bytesWritten` /
`averageCoreReadLatencyNs` 与修复前逐值相同，说明该修改只在竞态路径上生效。


