# 同机差分诊断报告：calibration_n2one

- 验收状态：FAIL (16 处事件偏差)
- 事件规模：内部 0 条 / 外部 16 条
- 偏差特征：第 0 拍之前已有 0 条事务完全对齐；首条偏差在第 0 拍的事务 0x25c/REQ（事件 ARRIVE）：外部第 0 拍多出 ARRIVE（第 1 次），内部未触发。

## 一、故障摘要（可直接粘贴给内部弱 agent）

```text
探针编号：calibration_n2one
偏差现象：第 0 拍之前已有 0 条事务完全对齐；首条偏差在第 0 拍的事务 0x25c/REQ（事件 ARRIVE）：外部第 0 拍多出 ARRIVE（第 1 次），内部未触发。
首条偏差事务：0x25c/REQ / 事件 ARRIVE
涉及节点：内部 NONE / 外部 d1_r-1_bManyRing_0_0_1_1x1bridge_0x10000
```

## 二、最早的 10 条事件级偏差

| 序号 | 周期(内/外) | 事务 | 事件 | 节点(内/外) | 类型 | eject(内/外) |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | - / 0 | 0x25c/REQ | ARRIVE | NONE / d1_r-1_bManyRing_0_0_1_1x1bridge_0x10000 | EXTRA_IN_EXT | - / 0 |
| 2 | - / 0 | 0x25c/REQ | ARRIVE | NONE / d1_r-1_bManyRing_0_0_1_1x1bridge_0x10002 | EXTRA_IN_EXT | - / 0 |
| 3 | - / 0 | 0x25c/REQ | ARRIVE | NONE / d1_r-1_bManyRing_0_0_1_1x1bridge_0x10004 | EXTRA_IN_EXT | - / 0 |
| 4 | - / 0 | 0x25c/REQ | ARRIVE | NONE / d1_r-1_bManyRing_0_0_1_1x1bridge_0x10006 | EXTRA_IN_EXT | - / 0 |
| 5 | - / 0 | 0x25c/REQ | ARRIVE | NONE / d1_r-1_bManyRing_0_0_1_1x1bridge_0x10008 | EXTRA_IN_EXT | - / 0 |
| 6 | - / 0 | 0x25c/REQ | ARRIVE | NONE / d1_r-1_bManyRing_0_0_1_1x1bridge_0x1000a | EXTRA_IN_EXT | - / 0 |
| 7 | - / 0 | 0x25c/REQ | ARRIVE | NONE / d1_r-1_bManyRing_0_0_1_1x1bridge_0x1000c | EXTRA_IN_EXT | - / 0 |
| 8 | - / 0 | 0x25c/REQ | ARRIVE | NONE / d1_r-1_bManyRing_0_0_1_1x1bridge_0x1000e | EXTRA_IN_EXT | - / 0 |
| 9 | - / 15 | 0x25c/REQ | ARRIVE | NONE / d0_r-1_bManyRing_0_0_0_1x2bridge_0x108 | EXTRA_IN_EXT | - / 0 |
| 10 | - / 22 | 0x25c/REQ | ARRIVE | NONE / d0_r-1_bManyRing_0_0_0_1x2bridge_0x108 | EXTRA_IN_EXT | - / 0 |

### 首条偏差事务 0x25c/REQ 的里程碑对比

| 事件 | 内部周期 | 外部周期 | 差(外-内) |
| --- | --- | --- | --- |

## 三、分通道宏观指标对比

| 通道 | 指标 | 内部 | 外部 | 差(外-内) |
| --- | --- | --- | --- | --- |
| ALL | 事务数 | 0.0 | 16.0 | +16.0 |
| ALL | 完成数 | 0.0 | 0.0 | +0.0 |
| ALL | 平均延迟 | 0.0 | 0.0 | +0.0 |
| ALL | P99 延迟 | 0.0 | 0.0 | +0.0 |
| ALL | 最大 eject 次数 | 0.0 | 0.0 | +0.0 |
| REQ | 事务数 | 0.0 | 16.0 | +16.0 |
| REQ | 完成数 | 0.0 | 0.0 | +0.0 |
| REQ | 平均延迟 | 0.0 | 0.0 | +0.0 |
| REQ | P99 延迟 | 0.0 | 0.0 | +0.0 |
| REQ | 最大 eject 次数 | 0.0 | 0.0 | +0.0 |


## 四、脱敏审计

- 未发现代码语法、路径或内部符号。
