# 同机差分诊断报告：calibration_n2one

- 验收状态：FAIL (135 处事件偏差)
- 事件规模：内部 24 条 / 外部 136 条
- 偏差特征：第 0 拍之前已有 0 条事务完全对齐；首条偏差在第 0 拍的事务 0x25c/REQ（事件 ARRIVE）：ARRIVE（第 2 次）周期偏移：内部 11 / 外部 0（外部快 11 拍）；eject 内部 0 / 外部 0。

## 一、故障摘要（可直接粘贴给内部弱 agent）

```text
探针编号：calibration_n2one
偏差现象：第 0 拍之前已有 0 条事务完全对齐；首条偏差在第 0 拍的事务 0x25c/REQ（事件 ARRIVE）：ARRIVE（第 2 次）周期偏移：内部 11 / 外部 0（外部快 11 拍）；eject 内部 0 / 外部 0。
首条偏差事务：0x25c/REQ / 事件 ARRIVE
涉及节点：内部 ManyRing_0_0_0_8Req_sub0CS0_highWay / 外部 d1_r-1_bManyRing_0_0_1_1x1bridge_0x10002
```

## 二、最早的 10 条事件级偏差

| 序号 | 周期(内/外) | 事务 | 事件 | 节点(内/外) | 类型 | eject(内/外) |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | 11 / 0 | 0x25c/REQ | ARRIVE | ManyRing_0_0_0_8Req_sub0CS0_highWay / d1_r-1_bManyRing_0_0_1_1x1bridge_0x10002 | CYCLE_SHIFT | 0 / 0 |
| 2 | 14 / 0 | 0x25c/REQ | ARRIVE | ManyRing_0_0_0_8Req_sub0CS1_highWay / d1_r-1_bManyRing_0_0_1_1x1bridge_0x10004 | CYCLE_SHIFT | 0 / 0 |
| 3 | 15 / 0 | 0x25c/REQ | ARRIVE | ManyRing_0_0_0_8Req_sub0CS2_highWay / d1_r-1_bManyRing_0_0_1_1x1bridge_0x10006 | CYCLE_SHIFT | 0 / 0 |
| 4 | 17 / 0 | 0x25c/REQ | ARRIVE | ManyRing_0_0_0_8Req_sub0CS3_highWay / d1_r-1_bManyRing_0_0_1_1x1bridge_0x10008 | CYCLE_SHIFT | 0 / 0 |
| 5 | 20 / 0 | 0x25c/REQ | ARRIVE | ManyRing_0_0_0_8Req_sub0CS4_highWay / d1_r-1_bManyRing_0_0_1_1x1bridge_0x1000a | CYCLE_SHIFT | 0 / 0 |
| 6 | 21 / 0 | 0x25c/REQ | ARRIVE | ManyRing_0_0_0_8Req_sub0CS5_highWay / d1_r-1_bManyRing_0_0_1_1x1bridge_0x1000c | CYCLE_SHIFT | 0 / 0 |
| 7 | 25 / 0 | 0x25c/REQ | ARRIVE | ManyRing_0_0_0_8Req_sub0CS6_highWay / d1_r-1_bManyRing_0_0_1_1x1bridge_0x1000e | CYCLE_SHIFT | 0 / 0 |
| 8 | 27 / 1 | 0x25c/REQ | ARRIVE | ManyRing_0_0_0_8Req_sub0CS7_highWay / d1_r0 | CYCLE_SHIFT | 0 / 0 |
| 9 | 29 / 1 | 0x25c/REQ | ARRIVE | ManyRing_0_0_0_8Req_sub0CS8_highWay / d1_r0 | CYCLE_SHIFT | 0 / 0 |
| 10 | 31 / 1 | 0x25c/REQ | ARRIVE | ManyRing_0_0_0_8Req_sub0CS9_highWay / d1_r0 | CYCLE_SHIFT | 0 / 0 |

### 首条偏差事务 0x25c/REQ 的里程碑对比

| 事件 | 内部周期 | 外部周期 | 差(外-内) |
| --- | --- | --- | --- |

## 三、分通道宏观指标对比

| 通道 | 指标 | 内部 | 外部 | 差(外-内) |
| --- | --- | --- | --- | --- |
| ALL | 事务数 | 1.0 | 24.0 | +23.0 |
| ALL | 完成数 | 0.0 | 0.0 | +0.0 |
| ALL | 平均延迟 | 0.0 | 0.0 | +0.0 |
| ALL | P99 延迟 | 0.0 | 0.0 | +0.0 |
| ALL | 最大 eject 次数 | 0.0 | 0.0 | +0.0 |
| REQ | 事务数 | 1.0 | 16.0 | +15.0 |
| REQ | 完成数 | 0.0 | 0.0 | +0.0 |
| REQ | 平均延迟 | 0.0 | 0.0 | +0.0 |
| REQ | P99 延迟 | 0.0 | 0.0 | +0.0 |
| REQ | 最大 eject 次数 | 0.0 | 0.0 | +0.0 |
| RSP | 事务数 | 0.0 | 8.0 | +8.0 |
| RSP | 完成数 | 0.0 | 0.0 | +0.0 |
| RSP | 平均延迟 | 0.0 | 0.0 | +0.0 |
| RSP | P99 延迟 | 0.0 | 0.0 | +0.0 |
| RSP | 最大 eject 次数 | 0.0 | 0.0 | +0.0 |


## 四、脱敏审计

- 未发现代码语法、路径或内部符号。
