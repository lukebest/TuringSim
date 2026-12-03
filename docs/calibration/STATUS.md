# 对齐状态矩阵

只记录**跑过的**结论。没有数据的格子留 `—`，不要预填。

## Phase 0 · 观测契约

| 项 | 状态 | 证据 |
| --- | --- | --- |
| 能力侦察问卷（A/B/C 三组） | 待内部回填 | `PHASE0_CAPABILITY_QUESTIONS.md` |
| canonical 事件格式 v1 | 已定稿 | `EVENT_SCHEMA.md` |
| ESL 侧归一化 shim | 已交付模板，待填映射 | `noc-simulator/tools/esl_shim.py` |
| MoonSim 侧归一化 | 已交付，27 项单测通过 | `noc-simulator/tools/flit_to_canonical.py` |
| 差分器 + 脱敏审计 | 已交付，演示可跑 | `noc-simulator/tools/event_diff.py` |
| 交接包生成 | 已交付 | `scripts/calibration/make_bundle.py` |
| 首次真实双跑（单包 case） | 未开始（需内部执行） | — |

## Phase 1 · 静态参数

| 编号 | 参数 | 现状 | 验证手段 | 状态 |
| --- | --- | --- | --- | --- |
| 一.1 | L2Buffer 物理 bank 数 8 vs 16 | 外部按 16 实现 | stride 扫描拐点 | OPEN |
| 一.2 | `bank_frequency_ratio=3` 语义 | 外部按 3 拍 busy | 单 bank 背靠背读延迟 | OPEN |
| 一.3 | 单 DMC 带宽 38.4 vs 307.2 GB/s | 外部按 38.4 | 全 miss 峰值带宽 | OPEN |
| 一.4 | HHA 频率 1.8 vs 2.2 GHz | 外部按 1.8 | 跨频边界单包延迟 | OPEN |
| 一.5 | 拓扑规模 60/96 vs 120/188 HA | 外部 12top/188 HA 表 + 96 HA 配置 | **必须先定死** | OPEN |
| 一.6 | HHA pipe 公式 / COC·3DIO 选路 | 两套公式并存 | 地址位翻转 → 端口映射 | OPEN |
| 一.7 | COC 同 line 跨 sector 写合并 | 外部只做子集合并 | 相邻 sector 写延迟 | OPEN |
| 二.1–二.7 | 分模块参数 | — | 见 `open_questions.md` | OPEN |

## Phase 2 · Tier 1 探针（0 拍）

| 探针 | 内容 | 轮次 | 结果 | 负向测试 |
| --- | --- | --- | --- | --- |
| NOC-01 | 零负载跳数扫描 | — | — | 未写 |
| NOC-02 | 包长阶梯 / flit 位宽 | — | — | 未写 |
| NOC-03 | 单流背靠背 / credit 环路 | — | — | 未写 |
| MEM-01 | 指针追逐容量阶梯 | — | — | 未写 |
| MEM-03 | 地址步长与映射扫描 | — | — | 未写 |
| MEM-04 | 同 Bank 行状态三元组 | — | — | 未写 |
| MEM-08 | 并发上限（MSHR / 读队列） | — | — | 未写 |

## 阻塞项

- **B1**：能力侦察问卷未回填 → Phase 2 的探针形态无法定。
- **B2**：拓扑规模（一.5）未定 → 之后所有探针的数字都可能作废。
- **B3**：ESL 侧能否按拍导出事件未确认 → 若不能，0 拍目标退化为分布级对齐。
