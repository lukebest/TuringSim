# Canonical 事件格式（v1）

两侧唯一共享的观测契约。ESL 侧由 `esl_shim.py` 归一化，MoonSim 侧由 `flit_to_canonical.py` 归一化，`event_diff.py` 只认这个格式。

## 字段（8 个，不多不少）

| 字段 | 类型 | 含义 | 缺失时 |
| --- | --- | --- | --- |
| `cycle` | 非负整数 | 事件发生的目标域周期数 | **不可缺** |
| `tx_id` | 字符串 | 事务全局唯一 ID | **不可缺** |
| `event` | 枚举 | 见下表 | **不可缺** |
| `node_role` | 字符串 | 通用节点名，如 `SRC0`、`RING0_b5` | 填 `NA` |
| `channel` | 字符串 | `REQ`/`RSP`/`SNP`/`DAT`/`MEM`/`NA` | 填 `NA` |
| `addr` | 字符串 | 物理地址，十六进制带 `0x` | 填 `0` |
| `bytes` | 非负整数 | 本次事件携带的字节数 | 填 `0` |
| `eject_fail` | 非负整数 | 该事务累计的弹出失败/偏转次数；无此观测时恒为 0 | 填 `0` |

列顺序固定为：`cycle,tx_id,event,node_role,channel,addr,bytes,eject_fail`。
表头必须**恰好**是这 8 列——多一列或少一列都会被拒收，这是为了尽早暴露 shim 的字段漂移。

## 事件枚举（v1 固定 7 个）

| 值 | 含义 | MoonSim flit trace 对应 |
| --- | --- | --- |
| `INJECT` | 事务进入网络/设备入口 | `DEV_IN` |
| `ARRIVE` | 到达某一跳/某个环站点 | `flit_in` |
| `EJECT` | 从网络弹出到目的设备 | `flit_ejt` |
| `COMPLETE` | 事务完成，响应回到源 | 由 `exc.csv` 或 pkg 层补充 |
| `BLOCK` | 因流控/背压被阻塞 | 暂无（Phase 0 补列） |
| `RETRY` | 重发/绕行/再桥接 | `rbrg`、`rbrg_idx` |
| `DROP` | 丢弃 | 暂无 |

新事件类型必须先进本文件再改代码；不允许在某一侧私自扩展。

## 配对与偏差判定

- 配对键：`(tx_id, event, occurrence)`，`occurrence` 是同 `(tx_id, event)` 在该日志中按 `cycle` 升序的第几次出现（从 0 开始）。
- 两侧各自按 `cycle` **稳定排序**后再编 `occurrence`，所以同拍多事件的先后顺序必须在 shim 里保持原样。
- 判定顺序：
  1. 只在一侧存在 → `MISSING_IN_EXT` / `EXTRA_IN_EXT`
  2. `|cycle_ext - cycle_ref| > tol` → `CYCLE_SHIFT`
  3. 周期相同但 `eject_fail` 不同 → `EJECT_MISMATCH`
- 报告永远只陈述**按周期排序后的第一条**偏差；后续偏差是它的级联后果，不作为独立线索。

## 时间单位

- `cycle` 必须是整数。**禁止**用浮点 ns 直接比较：两边的 ns 精度和时钟域不同，会造出假偏差。
- 换算点只有一处：shim 的 `time` 段（`unit` + `ps_per_cycle`）。MoonSim 侧固定 `--ghz`，默认 2.8。
- 每个 die 时钟不同的场景，先用目标 die 的时钟换算；跨 die 事务在 Phase 0 不追求同拍可比。

## 为什么只有 8 个字段

每多一个字段，就多一处内部弱 agent 必须正确映射的地方。先做到 8 个字段能逐条配对，再谈加 `deflections`、`fc_state`、`qos`。扩展前必须有至少一个探针证明当前 8 个字段不足以定位偏差。
