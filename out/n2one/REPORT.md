# 同机差分诊断报告：calibration_n2one

- 验收状态：FAIL (280 处事件偏差)
- 事件规模：内部 208 条 / 外部 112 条
- 偏差特征：第 0 拍之前已有 0 条事务完全对齐；首条偏差在第 0 拍的事务 0x25c/REQ（事件 ARRIVE）：ARRIVE（第 1 次）周期偏移：内部 3 / 外部 0（外部快 3 拍）；eject 内部 0 / 外部 0。

## 一、故障摘要（可直接粘贴给内部弱 agent）

```text
探针编号：calibration_n2one
偏差现象：第 0 拍之前已有 0 条事务完全对齐；首条偏差在第 0 拍的事务 0x25c/REQ（事件 ARRIVE）：ARRIVE（第 1 次）周期偏移：内部 3 / 外部 0（外部快 3 拍）；eject 内部 0 / 外部 0。
首条偏差事务：0x25c/REQ / 事件 ARRIVE
涉及节点：内部 ManyRing_0_0_0_2Req_sub0CS19_highWay / 外部 d0_r-1_bManyRing_0_0_0_1x2bridge_0x108
```

## 二、最早的 10 条事件级偏差

| 序号 | 周期(内/外) | 事务 | 事件 | 节点(内/外) | 类型 | eject(内/外) |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | 3 / 0 | 0x25c/REQ | ARRIVE | ManyRing_0_0_0_2Req_sub0CS19_highWay / d0_r-1_bManyRing_0_0_0_1x2bridge_0x108 | CYCLE_SHIFT | 0 / 0 |
| 2 | 0 / - | 0x25c/SNP | ARRIVE | ManyRing_0_0_0_2Snp_sub0CS19_highWay / NONE | MISSING_IN_EXT | 0 / - |
| 3 | 5 / 2 | 0x25c/REQ | ARRIVE | ManyRing_0_0_0_2Req_sub0CS18_highWay / d0_r2 | CYCLE_SHIFT | 0 / 0 |
| 4 | 2 / - | 0x25c/SNP | ARRIVE | ManyRing_0_0_0_2Snp_sub0CS18_highWay / NONE | MISSING_IN_EXT | 0 / - |
| 5 | 5 / - | 0x25c/SNP | ARRIVE | ManyRing_0_0_0_3Snp_sub0CS19_highWay / NONE | MISSING_IN_EXT | 0 / - |
| 6 | 6 / 7 | 0x25c/REQ | ARRIVE | ManyRing_0_0_0_3Req_sub0CS19_highWay / d0_r-1_bManyRing_0_0_0_1x2bridge_0x108 | CYCLE_SHIFT | 0 / 0 |
| 7 | 6 / - | 0x25c/SNP | ARRIVE | ManyRing_0_0_0_2Snp_sub0CS17_highWay / NONE | MISSING_IN_EXT | 0 / - |
| 8 | 7 / - | 0x25c/SNP | ARRIVE | ManyRing_0_0_0_2Snp_sub0CS19_highWay / NONE | MISSING_IN_EXT | 0 / - |
| 9 | 7 / - | 0x25c/SNP | ARRIVE | ManyRing_0_0_0_3Snp_sub0CS18_highWay / NONE | MISSING_IN_EXT | 0 / - |
| 10 | 8 / 9 | 0x25c/REQ | ARRIVE | ManyRing_0_0_0_2Req_sub0CS19_highWay / d0_r3 | CYCLE_SHIFT | 0 / 0 |

### 首条偏差事务 0x25c/REQ 的里程碑对比

| 事件 | 内部周期 | 外部周期 | 差(外-内) |
| --- | --- | --- | --- |

## 三、分通道宏观指标对比

| 通道 | 指标 | 内部 | 外部 | 差(外-内) |
| --- | --- | --- | --- | --- |
| ALL | 事务数 | 16.0 | 16.0 | +0.0 |
| ALL | 完成数 | 0.0 | 0.0 | +0.0 |
| ALL | 平均延迟 | 0.0 | 0.0 | +0.0 |
| ALL | P99 延迟 | 0.0 | 0.0 | +0.0 |
| ALL | 最大 eject 次数 | 0.0 | 0.0 | +0.0 |
| REQ | 事务数 | 4.0 | 8.0 | +4.0 |
| REQ | 完成数 | 0.0 | 0.0 | +0.0 |
| REQ | 平均延迟 | 0.0 | 0.0 | +0.0 |
| REQ | P99 延迟 | 0.0 | 0.0 | +0.0 |
| REQ | 最大 eject 次数 | 0.0 | 0.0 | +0.0 |
| RSP | 事务数 | 8.0 | 8.0 | +0.0 |
| RSP | 完成数 | 0.0 | 0.0 | +0.0 |
| RSP | 平均延迟 | 0.0 | 0.0 | +0.0 |
| RSP | P99 延迟 | 0.0 | 0.0 | +0.0 |
| RSP | 最大 eject 次数 | 0.0 | 0.0 | +0.0 |
| SNP | 事务数 | 4.0 | 0.0 | -4.0 |
| SNP | 完成数 | 0.0 | 0.0 | +0.0 |
| SNP | 平均延迟 | 0.0 | 0.0 | +0.0 |
| SNP | P99 延迟 | 0.0 | 0.0 | +0.0 |
| SNP | 最大 eject 次数 | 0.0 | 0.0 | +0.0 |


## 四、脱敏审计

- 未发现代码语法、路径或内部符号。
