# 同机差分诊断报告：calibration_stim_bl00

- 验收状态：FAIL (13 处事件偏差)
- 事件规模：内部 14 条 / 外部 14 条
- 偏差特征：第 0 拍之前已有 0 条事务完全对齐；首条偏差在第 0 拍的事务 0x252/REQ（事件 ARRIVE）：ARRIVE（第 2 次）周期偏移：内部 0 / 外部 1（外部慢 1 拍）；eject 内部 0 / 外部 0。

## 一、故障摘要（可直接粘贴给内部弱 agent）

```text
探针编号：calibration_stim_bl00
偏差现象：第 0 拍之前已有 0 条事务完全对齐；首条偏差在第 0 拍的事务 0x252/REQ（事件 ARRIVE）：ARRIVE（第 2 次）周期偏移：内部 0 / 外部 1（外部慢 1 拍）；eject 内部 0 / 外部 0。
首条偏差事务：0x252/REQ / 事件 ARRIVE
涉及节点：内部 ManyRing_0_0_0_24Req_sub0CS24_highWay / 外部 d0_r25_cs32
```

## 二、最早的 10 条事件级偏差

| 序号 | 周期(内/外) | 事务 | 事件 | 节点(内/外) | 类型 | eject(内/外) |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | 0 / 1 | 0x252/REQ | ARRIVE | ManyRing_0_0_0_24Req_sub0CS24_highWay / d0_r25_cs32 | CYCLE_SHIFT | 0 / 0 |
| 2 | 0 / 5 | 0x252/REQ | ARRIVE | ManyRing_0_0_0_24Req_sub0CS30_highWay / d0_r25_cs31 | CYCLE_SHIFT | 0 / 0 |
| 3 | 1 / 7 | 0x252/REQ | ARRIVE | ManyRing_0_0_0_24Req_sub0CS29_highWay / d0_r25_cs30 | CYCLE_SHIFT | 0 / 0 |
| 4 | 2 / 8 | 0x252/REQ | ARRIVE | ManyRing_0_0_0_24Req_sub0CS20_highWay / d0_r25_cs29 | CYCLE_SHIFT | 0 / 0 |
| 5 | 2 / 14 | 0x252/REQ | ARRIVE | ManyRing_0_0_0_24Req_sub0CS23_highWay / d0_r25_cs28 | CYCLE_SHIFT | 0 / 0 |
| 6 | 7 / 16 | 0x252/REQ | ARRIVE | ManyRing_0_0_0_24Req_sub0CS28_highWay / d0_r25_cs27 | CYCLE_SHIFT | 0 / 0 |
| 7 | 9 / 18 | 0x252/REQ | ARRIVE | ManyRing_0_0_0_24Req_sub0CS22_highWay / d0_r25_cs26 | CYCLE_SHIFT | 0 / 0 |
| 8 | 9 / 21 | 0x252/REQ | ARRIVE | ManyRing_0_0_0_24Req_sub0CS27_highWay / d0_r25_cs25 | CYCLE_SHIFT | 0 / 0 |
| 9 | 11 / 22 | 0x252/REQ | ARRIVE | ManyRing_0_0_0_24Req_sub0CS26_highWay / d0_r25_cs24 | CYCLE_SHIFT | 0 / 0 |
| 10 | 14 / 24 | 0x252/REQ | ARRIVE | ManyRing_0_0_0_24Req_sub0CS25_highWay / d0_r25_cs23 | CYCLE_SHIFT | 0 / 0 |

### 首条偏差事务 0x252/REQ 的里程碑对比

| 事件 | 内部周期 | 外部周期 | 差(外-内) |
| --- | --- | --- | --- |

## 三、分通道宏观指标对比

| 通道 | 指标 | 内部 | 外部 | 差(外-内) |
| --- | --- | --- | --- | --- |
| ALL | 事务数 | 3.0 | 3.0 | +0.0 |
| ALL | 完成数 | 0.0 | 0.0 | +0.0 |
| ALL | 平均延迟 | 0.0 | 0.0 | +0.0 |
| ALL | P99 延迟 | 0.0 | 0.0 | +0.0 |
| ALL | 最大 eject 次数 | 0.0 | 0.0 | +0.0 |
| REQ | 事务数 | 3.0 | 3.0 | +0.0 |
| REQ | 完成数 | 0.0 | 0.0 | +0.0 |
| REQ | 平均延迟 | 0.0 | 0.0 | +0.0 |
| REQ | P99 延迟 | 0.0 | 0.0 | +0.0 |
| REQ | 最大 eject 次数 | 0.0 | 0.0 | +0.0 |


## 四、脱敏审计

- 未发现代码语法、路径或内部符号。
